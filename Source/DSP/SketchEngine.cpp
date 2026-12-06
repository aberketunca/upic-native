#include "SketchEngine.h"
#include <cmath>
#include <algorithm>

namespace upic
{
static constexpr double twoPi = 6.283185307179586;

void SketchEngine::prepare(double sampleRate)
{
    sr = sampleRate;
    for (int i = 0; i < fftSize; ++i)
    {
        window[(size_t) i] = 0.5f * (1.0f - std::cos((float) twoPi * (float) i / (float) (fftSize - 1)));
        trig[(size_t) i] = (float) std::cos(twoPi * i / fftSize);
    }
    // bit-reversal permutation
    int bits = 0; while ((1 << bits) < fftSize) ++bits;
    for (int i = 0; i < fftSize; ++i)
    {
        int r = 0;
        for (int b = 0; b < bits; ++b) if (i & (1 << b)) r |= 1 << (bits - 1 - b);
        rev[(size_t) i] = (uint16_t) r;
    }
    const double binW = sr / fftSize;
    for (int k = 0; k < fftSize / 2; ++k)
    {
        const double f = k * binW;
        tilt[(size_t) k] = f > 300.0 ? (float) std::pow(300.0 / f, 0.3) : 1.0f;   // gentle high-frequency roll-off
    }
    states.fill(State {});
    accL.fill(0.0f); accR.fill(0.0f);
    writeIdx = readIdx = 0;
}

float SketchEngine::rnd01()
{
    rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
    return (float) (rng & 0xffffff) / 16777216.0f;
}

int SketchEngine::harmonics(const Params& p, Harm* h)
{
    int n = 0;
    const int e = p.harmonics;
    const float r = p.rolloff;
    auto add = [&](float m, float a) { if (n < maxHarmonics) h[n++] = { m, a }; };

    switch (p.timbre)
    {
        case Sine:
            add(1, 1);
            for (int t = 2; t <= e + 1; ++t) add((float) t, 1.0f / std::pow((float) t, r));
            break;
        case Square:
            add(1, 1);
            for (int t = 1; t <= e; ++t) { const int m = 2 * t + 1; add((float) m, 1.0f / std::pow((float) m, r)); }
            break;
        case Saw:
            add(1, 1);
            for (int t = 2; t <= e + 1; ++t) add((float) t, 1.0f / std::pow((float) t, r));
            break;
        case Noise:
        {
            const int count = std::max(10, 3 * e);
            for (int k = 1; k <= count; ++k)
            {
                const float jitter = 1.5f * (rnd01() - 0.5f);
                add(std::max(0.5f, (float) k + jitter), rnd01() * (r > 0.0f ? 1.0f / std::pow((float) k, r) : 1.0f));
            }
            break;
        }
        case Pulse:
            add(1, 1);
            for (int t = 2; t <= e + 1; ++t) add((float) t, std::sin((float) t * 3.14159265f * 0.25f) / std::pow((float) t, r));
            break;
        case Triangle:
            add(1, 1);
            for (int t = 1; t <= e; ++t) { const int m = 2 * t + 1; add((float) m, (t % 2 ? 1.0f : -1.0f) / std::pow((float) m, r)); }
            break;
        case Moog:
        {
            static constexpr float a[] = { 0, 0.9f, 0.75f, 0.55f, 0.35f, 0.22f, 0.14f, 0.09f, 0.06f, 0.04f, 0.025f };
            add(1, 1);
            for (int k = 2; k <= 10; ++k) add((float) k, a[k]);
            add(3.97f, 0.18f);
            break;
        }
        case Juno:
            add(0.5f, 0.4f); add(1, 1);
            for (int t = 2; t <= 16; ++t) add((float) t, t <= 3 ? 0.9f / (float) t : 0.8f / std::pow((float) t, 1.1f));
            add(2.01f, 0.15f); add(3.99f, 0.1f);
            break;
        case DX7:
        {
            static constexpr float m[] = { 1, 2, 3, 4, 1.98f, 4.02f, 6, 5.95f };
            static constexpr float a[] = { 0.9f, 0.6f, 0.35f, 0.18f, 0.25f, 0.12f, 0.08f, 0.05f };
            for (int k = 0; k < 8; ++k) add(m[k], a[k]);
            break;
        }
        case Vox:
        {
            static constexpr float m[] = { 0.5f, 1, 1.5f, 2, 2.5f, 3, 4, 5, 6 };
            static constexpr float a[] = { 0.5f, 1, 0.7f, 0.8f, 0.5f, 0.6f, 0.4f, 0.3f, 0.25f };
            for (int k = 0; k < 9; ++k) add(m[k], a[k]);
            add(7, 0.08f);
            break;
        }
        case EPiano:
        {
            static constexpr float m[] = { 1, 2, 3.02f, 4, 5.04f, 7.1f, 9.3f };
            static constexpr float a[] = { 1, 0.55f, 0.2f, 0.15f, 0.07f, 0.04f, 0.02f };
            for (int k = 0; k < 7; ++k) add(m[k], a[k]);
            add(6, 0.05f);
            break;
        }
        case Pad:
            add(1, 1);
            for (int t = 2; t <= 20; ++t) add((float) t, t % 2 ? 0.85f / std::pow((float) t, 0.9f) : 0.7f / std::pow((float) t, 1.05f));
            add(2.012f, 0.18f); add(3.988f, 0.14f); add(5.007f, 0.09f);
            break;
        case SuperSaw:
        {
            static constexpr float d[] = { 0.99248f, 0.99512f, 0.99789f, 1, 1.00211f, 1.00488f, 1.00752f };
            static constexpr float w[] = { 0.6f, 0.72f, 0.84f, 1, 0.84f, 0.72f, 0.6f };
            for (int s = 0; s < 7; ++s)
                for (int k = 1; k <= 12; ++k) add((float) k * d[s], 0.3f * w[s] / (float) k);
            break;
        }
        case TB303:
            add(0.5f, 0.35f); add(1, 1);
            for (int t = 2; t <= 16; ++t) add((float) t, 0.85f / (float) t);
            add(3.7f, 0.4f); add(4.05f, 0.55f); add(4.4f, 0.38f);
            break;
        case Choir:
        {
            static constexpr float m[] = { 0.5f, 1, 2, 3, 3.5f, 4, 5, 5.5f, 6, 9, 10, 2.98f, 3.02f, 4.97f, 5.04f };
            static constexpr float a[] = { 0.28f, 0.75f, 0.6f, 0.8f, 0.55f, 0.44f, 0.65f, 0.48f, 0.32f, 0.22f, 0.16f, 0.24f, 0.24f, 0.2f, 0.2f };
            for (int k = 0; k < 15; ++k) add(m[k], a[k]);
            break;
        }
        case Clav:
        {
            static constexpr float m[] = { 1, 2, 3, 4, 5.02f, 6, 7.06f, 8, 9.1f, 11, 13, 15 };
            static constexpr float a[] = { 0.75f, 0.9f, 0.52f, 0.38f, 0.26f, 0.18f, 0.12f, 0.08f, 0.05f, 0.03f, 0.02f, 0.01f };
            for (int k = 0; k < 12; ++k) add(m[k], a[k]);
            break;
        }
        default: add(1, 1);
    }

    // Timbres outside the first six also get the global rolloff on top of their own shape.
    if (p.timbre > Triangle && r > 0.0f)
        for (int k = 0; k < n; ++k) h[k].amplitude *= 1.0f / std::pow(std::max(1.0f, h[k].multiple), r);
    return n;
}

void SketchEngine::ifft(float* re, float* im)
{
    for (int i = 0; i < fftSize; ++i)
    {
        const int j = rev[(size_t) i];
        if (i < j) { std::swap(re[i], re[j]); std::swap(im[i], im[j]); }
    }
    for (int len = 1; len < fftSize; len <<= 1)
    {
        const int step = fftSize / (2 * len);
        for (int a = 0; a < fftSize; a += 2 * len)
            for (int k = 0; k < len; ++k)
            {
                const int tw = k * step;
                const float c = trig[(size_t) tw];
                const float s = trig[(size_t) ((tw + fftSize * 3 / 4) % fftSize)];   // sin(x) = cos(x - pi/2)
                const int i0 = a + k, i1 = i0 + len;
                const float tr = re[i1] * c - im[i1] * s, ti = re[i1] * s + im[i1] * c;
                re[i1] = re[i0] - tr; im[i1] = im[i0] - ti;
                re[i0] += tr;         im[i0] += ti;
            }
    }
    const float g = 1.0f / (float) fftSize;
    for (int i = 0; i < fftSize; ++i) { re[i] *= g; im[i] *= g; }
}

void SketchEngine::generateFrame(bool playing, double tCenter, double duration, const Params& P)
{
    const double dtFrame = (double) hop / sr;
    const double tn = tCenter / duration;
    for (auto& s : states) s.seen = false;

    // claim a state for every stroke the playhead is inside
    if (playing && snap != nullptr)
        for (const auto& a : snap->arcs)
        {
            if (a.points.size() < 2 || (! P.allPages && a.page != P.activePage)) continue;
            if (tn < a.points.front().timeNorm || tn > a.points.back().timeNorm) continue;

            State* mine = nullptr; State* freeS = nullptr;
            for (auto& s : states)
            {
                if (s.used && s.id == a.id) { mine = &s; break; }
                if (! s.used && freeS == nullptr) freeS = &s;
            }
            if (mine == nullptr && freeS != nullptr)
            {
                *freeS = State {};
                freeS->used = true;
                freeS->id = a.id;
                freeS->pan = 0.8f * (float) (2.0 * std::fmod((double) a.id * 0.6180339887, 1.0) - 1.0);
                mine = freeS;
            }
            if (mine != nullptr)
            {
                mine->seen = true;
                if (mine->stage == State::Stage::Release) { mine->stage = State::Stage::Attack; }
            }
        }

    const auto coef = [&](float seconds, float div)
    {
        return (float) (1.0 - std::exp(-dtFrame / (std::max((double) seconds, 0.001) / div)));
    };
    const float cAtt = coef(P.env.attack, 1.466f), cDec = coef(P.env.decay, 4.6f), cRel = coef(P.env.release, 4.6f);
    const float sus = std::clamp(P.env.sustain, 0.0f, 1.0f);

    Harm harm[maxHarmonics];
    const double binW = sr / fftSize;
    const double nyq = sr * 0.5 * 0.95;
    bool any = false;
    std::fill(reL.begin(), reL.end(), 0.0f); std::fill(imL.begin(), imL.end(), 0.0f);
    std::fill(reR.begin(), reR.end(), 0.0f); std::fill(imR.begin(), imR.end(), 0.0f);

    for (auto& s : states)
    {
        if (! s.used) continue;

        // pitch and pressure from the stroke
        const SnapshotArc* arc = nullptr;
        if (snap != nullptr)
            for (const auto& a : snap->arcs) if (a.id == s.id) { arc = &a; break; }

        if (arc != nullptr && s.seen)
        {
            const auto& pts = arc->points;
            size_t seg = 0;
            while (seg + 2 < pts.size() && pts[seg + 1].timeNorm <= tn) ++seg;
            const auto& p = pts[seg]; const auto& q = pts[seg + 1];
            const float span = q.timeNorm - p.timeNorm;
            const float u = span > 1.0e-7f ? std::clamp((float) (tn - p.timeNorm) / span, 0.0f, 1.0f) : 0.0f;
            s.lastFreq = p.freqHz * std::pow(q.freqHz / p.freqHz, u);
            s.lastAmp = (p.pressure + (q.pressure - p.pressure) * u) * arc->gain;
        }
        else
            s.stage = State::Stage::Release;

        switch (s.stage)
        {
            case State::Stage::Attack:  s.level += (1.3f - s.level) * cAtt; if (s.level >= 1.0f) { s.level = 1.0f; s.stage = State::Stage::Decay; } break;
            case State::Stage::Decay:   s.level += (sus - s.level) * cDec; if (std::abs(s.level - sus) < 0.001f) { s.level = sus; s.stage = State::Stage::Sustain; } break;
            case State::Stage::Sustain: s.level = sus; break;
            case State::Stage::Release: s.level -= s.level * cRel; if (s.level < 0.0002f) { s.used = false; } break;
        }
        if (! s.used) continue;

        if (P.drift > 0.0f)
        {
            if (rnd01() < 0.12f) s.driftTarget = rnd01() * 2.0f - 1.0f;
            s.drift += (s.driftTarget - s.drift) * 0.08f;
        }
        s.age += dtFrame;

        const float f0 = s.lastFreq * std::exp2(s.drift * P.drift * 0.9f / 12.0f);
        const float amp = s.level * s.lastAmp;
        const float pan = std::clamp(s.pan + 0.2f * (float) std::sin(twoPi * 0.07 * s.age + s.id), -1.0f, 1.0f);
        const float gl = std::sqrt(0.5f * (1.0f - pan)), gr = std::sqrt(0.5f * (1.0f + pan));

        const int nh = harmonics(P, harm);
        float total = 0.0f, valid = 0.0f;
        for (int k = 0; k < nh; ++k)
        {
            total += std::abs(harm[k].amplitude);
            if (f0 * harm[k].multiple < nyq) valid += std::abs(harm[k].amplitude);
        }
        const float comp = valid > 0.0f ? std::min(3.0f, total / valid) : 1.0f;   // make up for partials lost above Nyquist

        for (int k = 0; k < nh; ++k)
        {
            const double f = (double) f0 * harm[k].multiple;
            if (f >= nyq) continue;
            const int bin = (int) (f / binW);
            if (bin <= 0 || bin >= fftSize / 2) continue;

            const float a = amp * harm[k].amplitude * comp * (float) (fftSize / 4) * 0.5f;
            const float phase = (float) (twoPi * rnd01() * P.phaseRandom);
            const float er = a * std::cos(phase), ei = a * std::sin(phase);
            const int m = fftSize - bin;
            reL[(size_t) bin] += er * gl; imL[(size_t) bin] += ei * gl;
            reL[(size_t) m]   += er * gl; imL[(size_t) m]   -= ei * gl;
            reR[(size_t) bin] += er * gr; imR[(size_t) bin] += ei * gr;
            reR[(size_t) m]   += er * gr; imR[(size_t) m]   -= ei * gr;
            any = true;
        }
    }

    if (any)
    {
        for (int k = 1; k < fftSize / 2; ++k)
        {
            const float t = tilt[(size_t) k];
            reL[(size_t) k] *= t; imL[(size_t) k] *= t; reL[(size_t) (fftSize - k)] *= t; imL[(size_t) (fftSize - k)] *= t;
            reR[(size_t) k] *= t; imR[(size_t) k] *= t; reR[(size_t) (fftSize - k)] *= t; imR[(size_t) (fftSize - k)] *= t;
        }
        ifft(reL.data(), imL.data());
        ifft(reR.data(), imR.data());
        for (int i = 0; i < fftSize; ++i)
        {
            const int idx = (writeIdx + i) % ringSize;
            accL[(size_t) idx] += reL[(size_t) i] * window[(size_t) i];
            accR[(size_t) idx] += reR[(size_t) i] * window[(size_t) i];
        }
    }
    writeIdx = (writeIdx + hop) % ringSize;
}

void SketchEngine::process(bool playing, double start, double duration, const Params& P,
                           float* L, float* R, int n)
{
    int done = 0;
    while (done < n)
    {
        int readable = (writeIdx - readIdx + ringSize) % ringSize;
        if (readable < hop)
        {
            // the frame lands `readable` samples ahead of now; its centre is half a window further on
            generateFrame(playing, start + (double) (done + readable + fftSize / 2) / sr, duration, P);
            continue;
        }
        const int take = std::min(n - done, readable);
        for (int i = 0; i < take; ++i)
        {
            L[done + i] += accL[(size_t) readIdx];
            R[done + i] += accR[(size_t) readIdx];
            accL[(size_t) readIdx] = 0.0f;
            accR[(size_t) readIdx] = 0.0f;
            readIdx = (readIdx + 1) % ringSize;
        }
        done += take;
    }
}
}
