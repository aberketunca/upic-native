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
    fadeStep = (float) (1.0 / (0.005 * sr));   // 5 ms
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

void VoiceManager::render(bool playing, double start, double duration, int wave, bool allPages,
                          int activePage, float* L, float* R, int n)
{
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

            v.fade += (v.releasing ? -fadeStep : fadeStep);
            v.fade = std::clamp(v.fade, 0.0f, 1.0f);
            if (v.releasing && v.fade <= 0.0f) { v.active = false; break; }

            const double dt = std::min((double) freq / sr, 0.49);
            float s;
            switch (wave)
            {
                case Triangle: s = (float) (4.0 * std::abs(v.phase - 0.5) - 1.0); break;
                case Saw:      s = (float) (2.0 * v.phase - 1.0) - polyBlep(v.phase, dt); break;
                case Square:   s = (v.phase < 0.5 ? 1.0f : -1.0f) + polyBlep(v.phase, dt)
                                   - polyBlep(std::fmod(v.phase + 0.5, 1.0), dt); break;
                default:       s = (float) std::sin(6.283185307179586 * v.phase); break;
            }
            v.phase += dt;
            if (v.phase >= 1.0) v.phase -= 1.0;

            const float env = 0.5f - 0.5f * std::cos(3.14159265f * v.fade);
            const float out = s * env * press * gain * 0.2f * 0.7071f;
            L[i] += out;
            R[i] += out;
        }
    }
}
}
