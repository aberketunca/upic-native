#include "VoiceManager.h"
#include <cmath>
#include <algorithm>

namespace upic
{
static inline float polyBlep(double t, double dt)
{
    if (t < dt)       { t /= dt;           return (float) (t + t - t * t - 1.0); }
    if (t > 1.0 - dt) { t = (t - 1.0) / dt; return (float) (t * t + t + t + 1.0); }
    return 0.0f;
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

void VoiceManager::render(bool playing, double start, double duration, int wave, const Envelope& env, bool allPages,
                          int activePage, float* L, float* R, int n)
{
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
            if (a.points.size() < 2 || (! allPages && a.page != activePage)) continue;
            if (t0 > a.points.back().timeNorm || t1 < a.points.front().timeNorm) continue;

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
                mine = freeV;
            }
            if (mine != nullptr) mine->seen = true;
        }
    }

    for (auto& v : voices)
        if (v.active && ! v.seen) v.releasing = true;

    for (auto& v : voices)
    {
        if (! v.active) continue;

        for (int i = 0; i < n; ++i)
        {
            float freq = v.lastFreq, press = 1.0f, gain = 1.0f;

            if (v.arc != nullptr)
            {
                const auto& pts = v.arc->points;
                const double tn = (start + (double) i / sr) / duration;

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
            float s;
            switch (wave)
            {
                case Pulse25:  s = (v.phase < 0.25 ? 1.0f : -1.0f) + polyBlep(v.phase, dt)
                                   - polyBlep(std::fmod(v.phase + 0.75, 1.0), dt) + 0.5f; s *= 0.66f; break;
                case Pulse12:  s = (v.phase < 0.125 ? 1.0f : -1.0f) + polyBlep(v.phase, dt)
                                   - polyBlep(std::fmod(v.phase + 0.875, 1.0), dt) + 0.75f; s *= 0.57f; break;
                case Organ:
                {
                    // drawbar-style sum of harmonics 1,2,3,4,6,8, cut off below Nyquist
                    static constexpr int h[] = { 1, 2, 3, 4, 6, 8 };
                    static constexpr float w[] = { 1.0f, 0.7f, 0.5f, 0.35f, 0.25f, 0.15f };
                    float acc = 0.0f;
                    for (int k = 0; k < 6; ++k)
                        if ((double) h[k] * dt < 0.5)
                            acc += w[k] * (float) std::sin(6.283185307179586 * v.phase * h[k]);
                    s = acc * 0.5f;
                    break;
                }
                case Fold:     s = (float) std::sin(2.6 * std::sin(6.283185307179586 * v.phase)); break;
                case Triangle: s = (float) (4.0 * std::abs(v.phase - 0.5) - 1.0); break;
                case Saw:      s = (float) (2.0 * v.phase - 1.0) - polyBlep(v.phase, dt); break;
                case Square:   s = (v.phase < 0.5 ? 1.0f : -1.0f) + polyBlep(v.phase, dt)
                                   - polyBlep(std::fmod(v.phase + 0.5, 1.0), dt); break;
                default:       s = (float) std::sin(6.283185307179586 * v.phase); break;
            }
            v.phase += dt;
            if (v.phase >= 1.0) v.phase -= 1.0;

            const float out = s * v.level * press * gain * 0.2f * 0.7071f;
            L[i] += out;
            R[i] += out;
        }
    }
}
}
