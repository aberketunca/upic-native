#include "VoiceManager.h"
#include "Wavetable.h"
#include <cmath>
#include <algorithm>

namespace upic
{
static constexpr double twoPi = 6.283185307179586;

static inline float polyBlep(double t, double dt)
{
    if (t < dt)       { t /= dt;           return (float) (t + t - t * t - 1.0); }
    if (t > 1.0 - dt) { t = (t - 1.0) / dt; return (float) (t * t + t + t + 1.0); }
    return 0.0f;
}

// Partial ratios and gains for the BELL engine (inharmonic, after Risset's bell).
static constexpr float bellRatio[8] = { 0.56f, 0.92f, 1.19f, 1.71f, 2.0f, 2.74f, 3.0f, 3.76f };
static constexpr float bellGain[8]  = { 1.0f, 0.67f, 1.0f, 1.8f, 2.67f, 1.67f, 1.46f, 1.33f };

float VoiceManager::rand(Voice& v)
{
    v.rng ^= v.rng << 13; v.rng ^= v.rng >> 17; v.rng ^= v.rng << 5;
    return (float) (v.rng & 0xffffff) / 8388608.0f - 1.0f;
}

void VoiceManager::prepare(double sampleRate)
{
    sr = sampleRate;
    for (auto& v : voices) v = Voice {};
}

void VoiceManager::setSnapshot(const ScoreSnapshot* s)
{
    snap = s;
    for (auto& v : voices)
    {
        if (! v.active) continue;
        v.arc = nullptr;
        if (snap != nullptr)
            for (const auto& a : snap->arcs)
                if (a.id == v.arcId) { v.arc = &a; break; }
        if (v.arc == nullptr) v.releasing = true;
    }
}

void VoiceManager::render(bool playing, double start, double duration, const Params& P,
                          float* L, float* R, int n)
{
    const auto& env = P.env;
    auto coef = [this](float seconds, float divisor)
    {
        const double tau = std::max((double) seconds, 0.001) / divisor;
        return (float) (1.0 - std::exp(-1.0 / (tau * sr)));
    };
    const float cAtt = coef(env.attack, 1.466f);      // overshoot target 1.3 so the curve reaches 1 in `attack` s
    const float cDec = coef(env.decay, 4.6f);
    const float cRel = coef(env.release, 4.6f);
    const float sus = std::clamp(env.sustain, 0.0f, 1.0f);
    const double blockEnd = start + (double) n / sr;

    for (auto& v : voices) v.seen = false;

    if (playing && snap != nullptr)
    {
        const double t0 = start / duration, t1 = blockEnd / duration;
        for (const auto& a : snap->arcs)
        {
            double slot = 0.0, K = 1.0;
            if (a.points.size() < 2 || ! arcSlot(*snap, a, P.soloPage, slot, K)) continue;
            if (t0 * K - slot > a.points.back().timeNorm || t1 * K - slot < a.points.front().timeNorm) continue;

            Voice* mine = nullptr;
            Voice* freeV = nullptr;
            for (auto& v : voices)
            {
                if (v.active && v.arcId == a.id && ! v.releasing) { mine = &v; break; }
                if (! v.active && freeV == nullptr) freeV = &v;
            }
            if (mine == nullptr && freeV != nullptr)
            {
                *freeV = Voice {};
                freeV->active = true;
                freeV->arcId = a.id;
                freeV->arc = &a;
                freeV->rng = (0x9e3779b9u ^ ((uint32_t) a.id * 2654435761u)) | 1u;
                // each stroke gets its own place in the stereo field
                freeV->pan = 0.8f * (float) (2.0 * std::fmod((double) a.id * 0.6180339887, 1.0) - 1.0);
                for (int k = 0; k < maxPartials; ++k) freeV->partPhase[(size_t) k] = (double) (rand(*freeV) * 0.5f + 0.5f);
                for (auto& g : freeV->grains)
                {
                    g.len = 1.0f;
                    g.pos = (float) (rand(*freeV) * 0.5f + 0.5f) * (float) sr * 0.03f;   // staggered starts
                }
                mine = freeV;
            }
            if (mine != nullptr) mine->seen = true;
        }
    }

    for (auto& v : voices)
        if (v.active && ! v.seen) v.releasing = true;

    // keep each voice's page position current (the snapshot or solo setting may have changed)
    for (auto& v : voices)
        if (v.active && v.arc != nullptr && snap != nullptr)
        {
            if (! arcSlot(*snap, *v.arc, P.soloPage, v.slot, v.K)) v.releasing = true;
        }

    const float driftSemis = P.drift * 0.9f;

    for (auto& v : voices)
    {
        if (! v.active) continue;

        for (int i = 0; i < n; ++i)
        {
            float freq = v.lastFreq, press = 1.0f, gain = 1.0f;

            if (v.arc != nullptr)
            {
                const auto& pts = v.arc->points;
                const double tn = ((start + (double) i / sr) / duration) * v.K - v.slot;

                if (tn > pts.back().timeNorm) v.releasing = true;

                const size_t last = pts.size() - 2;
                v.seg = std::min(v.seg, last);
                while (v.seg < last && pts[v.seg + 1].timeNorm <= tn) ++v.seg;
                while (v.seg > 0 && pts[v.seg].timeNorm > tn) --v.seg;

                const auto& p = pts[v.seg];
                const auto& q = pts[v.seg + 1];
                const float span = q.timeNorm - p.timeNorm;
                const float u = span > 1.0e-7f ? std::clamp((float) (tn - p.timeNorm) / span, 0.0f, 1.0f) : 0.0f;
                // interpolate in log-frequency so glides sound linear in pitch
                freq = p.freqHz * std::pow(q.freqHz / p.freqHz, u);
                press = p.pressure + (q.pressure - p.pressure) * u;
                gain = v.arc->gain;
                v.lastFreq = freq;
            }

            // slow random pitch wander, per voice
            if (driftSemis > 0.0f)
            {
                if (--v.driftCounter <= 0) { v.driftTarget = rand(v); v.driftCounter = (int) (sr * 0.25); }
                v.driftValue += (v.driftTarget - v.driftValue) * (float) (1.0 / (0.4 * sr));
                freq *= std::exp2(v.driftValue * driftSemis / 12.0f);
            }

            if (v.releasing) v.stage = Voice::Stage::Release;
            switch (v.stage)
            {
                case Voice::Stage::Attack:
                    v.level += (1.3f - v.level) * cAtt;
                    if (v.level >= 1.0f) { v.level = 1.0f; v.stage = Voice::Stage::Decay; }
                    break;
                case Voice::Stage::Decay:
                    v.level += (sus - v.level) * cDec;
                    if (std::abs(v.level - sus) < 0.001f) { v.level = sus; v.stage = Voice::Stage::Sustain; }
                    break;
                case Voice::Stage::Sustain: v.level = sus; break;
                case Voice::Stage::Release:
                    v.level -= v.level * cRel;
                    if (v.level < 0.0001f) { v.active = false; }
                    break;
            }
            if (! v.active) break;

            const double dt = std::min((double) freq / sr, 0.49);
            float s = 0.0f;

            switch (P.wave)
            {
                case Saw:      s = (float) (2.0 * v.phase - 1.0) - polyBlep(v.phase, dt); break;
                case Square:   s = (v.phase < 0.5 ? 1.0f : -1.0f) + polyBlep(v.phase, dt)
                                   - polyBlep(std::fmod(v.phase + 0.5, 1.0), dt); break;
                case Pulse25:  s = (v.phase < 0.25 ? 1.0f : -1.0f) + polyBlep(v.phase, dt)
                                   - polyBlep(std::fmod(v.phase + 0.75, 1.0), dt) + 0.5f; s *= 0.66f; break;
                case Pulse12:  s = (v.phase < 0.125 ? 1.0f : -1.0f) + polyBlep(v.phase, dt)
                                   - polyBlep(std::fmod(v.phase + 0.875, 1.0), dt) + 0.75f; s *= 0.57f; break;
                case Organ:
                {
                    static constexpr int h[] = { 1, 2, 3, 4, 6, 8 };
                    static constexpr float w[] = { 1.0f, 0.7f, 0.5f, 0.35f, 0.25f, 0.15f };
                    float acc = 0.0f;
                    for (int k = 0; k < 6; ++k)
                        if ((double) h[k] * dt < 0.5)
                            acc += w[k] * (float) std::sin(twoPi * v.phase * h[k]);
                    s = acc * 0.5f;
                    break;
                }
                case Fold:     s = (float) std::sin(2.6 * std::sin(twoPi * v.phase)); break;
                case Table:
                {
                    if (P.mips == nullptr) break;
                    int l = 0;
                    while (l < wtLevels - 1 && (double) ((wtSize / 2) >> l) * dt > 0.5) ++l;
                    const float* t = P.mips + l * wtSize;
                    const double pos = v.phase * wtSize;
                    const int i0 = (int) pos;
                    const float f = (float) (pos - i0);
                    const float y0 = t[(i0 - 1) & (wtSize - 1)], y1 = t[i0 & (wtSize - 1)],
                                y2 = t[(i0 + 1) & (wtSize - 1)], y3 = t[(i0 + 2) & (wtSize - 1)];
                    const float c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3,
                                c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
                    s = ((c3 * f + c2) * f + c1) * f + y1;
                    break;
                }
                case Noise: s = v.noiseVal * 0.8f; break;

                case Spectral:
                {
                    // Stretched partials whose levels breathe independently, so the
                    // spectrum keeps moving even on a held pitch.
                    if (v.ampCounter-- <= 0)
                    {
                        v.ampCounter = 64;
                        for (int k = 0; k < maxPartials; ++k)
                        {
                            const double rate = 0.11 + 0.067 * (k + 1) * std::sqrt((double) (k + 1));
                            const float lfo = (float) std::sin(twoPi * rate * v.age + k * 1.713);
                            v.partAmp[(size_t) k] = (0.55f + 0.45f * lfo) / std::pow((float) (k + 1), 0.85f);
                        }
                    }
                    float acc = 0.0f;
                    for (int k = 0; k < maxPartials; ++k)
                    {
                        const double kk = k + 1;
                        const double ratio = kk * std::sqrt(1.0 + 0.0009 * kk * kk);
                        const double inc = freq * ratio / sr;
                        if (inc > 0.45) break;
                        auto& ph = v.partPhase[(size_t) k];
                        ph += inc; if (ph >= 1.0) ph -= 1.0;
                        acc += v.partAmp[(size_t) k] * (float) std::sin(twoPi * ph);
                    }
                    s = acc * 0.45f;
                    break;
                }
                case Bell:
                {
                    float acc = 0.0f;
                    for (int k = 0; k < 8; ++k)
                    {
                        const double inc = freq * bellRatio[k] / sr;
                        if (inc > 0.45) continue;
                        auto& ph = v.partPhase[(size_t) k];
                        ph += inc; if (ph >= 1.0) ph -= 1.0;
                        const float decay = std::exp(-(float) v.age * (0.5f + 0.9f * (float) k));   // upper partials die first
                        acc += bellGain[k] * decay * (float) std::sin(twoPi * ph);
                    }
                    s = acc * 0.2f;
                    break;
                }
                case FM:
                {
                    // inharmonic 1:1.4142 ratio, index opens on attack and settles
                    const double mInc = dt * 1.41421356;
                    v.phase2 += mInc; if (v.phase2 >= 1.0) v.phase2 -= 1.0;
                    const float index = (0.4f + 5.0f * std::exp(-(float) v.age * 1.4f)) * (0.35f + press);
                    s = (float) std::sin(twoPi * v.phase + index * std::sin(twoPi * v.phase2));
                    break;
                }
                case Ring:
                {
                    v.phase2 += dt * 1.61803399; if (v.phase2 >= 1.0) v.phase2 -= 1.0;
                    s = (float) (std::sin(twoPi * v.phase) * std::sin(twoPi * v.phase2)) * 1.4f;
                    break;
                }
                case Cloud:
                {
                    // two overlapping Hann-windowed grains, each re-rolled with random pitch and length
                    float acc = 0.0f;
                    for (auto& g : v.grains)
                    {
                        if (g.pos >= g.len)
                        {
                            g.pos = 0.0f;
                            g.len = (float) (sr * (0.008 + 0.05 * (rand(v) * 0.5 + 0.5)));
                            g.mul = std::exp2(rand(v) * 7.0f / 12.0f);        // up to +-7 semitones
                        }
                        const float w = 0.5f - 0.5f * std::cos((float) twoPi * g.pos / g.len);
                        g.phase += dt * g.mul; if (g.phase >= 1.0) g.phase -= 1.0;
                        acc += w * (float) (std::sin(twoPi * g.phase) + 0.3 * std::sin(2.0 * twoPi * g.phase));
                        g.pos += 1.0f;
                    }
                    s = acc * 0.7f;
                    break;
                }
                case Triangle: s = (float) (4.0 * std::abs(v.phase - 0.5) - 1.0); break;
                default:       s = (float) std::sin(twoPi * v.phase); break;
            }

            v.age += 1.0 / sr;
            v.phase += dt;
            if (v.phase >= 1.0)
            {
                v.phase -= 1.0;
                v.rng ^= v.rng << 13; v.rng ^= v.rng >> 17; v.rng ^= v.rng << 5;
                v.noiseVal = (float) (v.rng & 0xffffff) / 8388608.0f - 1.0f;   // sample-and-hold noise at the stroke's pitch
            }

            const float out = s * v.level * press * gain * 0.2f;
            const float pan = std::clamp(v.pan + 0.2f * (float) std::sin(twoPi * 0.07 * v.age + v.arcId), -1.0f, 1.0f);
            L[i] += out * std::sqrt(0.5f * (1.0f - pan)) * 1.4142f * 0.7071f;
            R[i] += out * std::sqrt(0.5f * (1.0f + pan)) * 1.4142f * 0.7071f;
        }
    }
}
}
