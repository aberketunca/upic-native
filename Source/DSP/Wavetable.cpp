#include "Wavetable.h"
#include <cmath>
#include <algorithm>
#include <cstdint>

namespace upic
{
static const double twoPi = 6.283185307179586;

void buildMips(const float* raw, float* mips)
{
    float base[wtSize];
    double mean = 0.0;
    for (int i = 0; i < wtSize; ++i) mean += raw[i];
    mean /= wtSize;

    float peak = 0.0f;
    for (int i = 0; i < wtSize; ++i)
    {
        base[i] = (float) (raw[i] - mean);
        peak = std::max(peak, std::abs(base[i]));
    }
    const float g = peak > 1.0e-6f ? 1.0f / peak : 0.0f;
    for (int i = 0; i < wtSize; ++i) base[i] *= g;

    std::copy(base, base + wtSize, mips);

    double a[wtSize / 2] = {}, b[wtSize / 2] = {};
    for (int h = 1; h < wtSize / 2; ++h)
        for (int n = 0; n < wtSize; ++n)
        {
            const double ph = twoPi * h * n / wtSize;
            a[h] += base[n] * std::cos(ph);
            b[h] += base[n] * std::sin(ph);
        }

    for (int l = 1; l < wtLevels; ++l)
    {
        const int maxH = (wtSize / 2) >> l;
        float* out = mips + l * wtSize;
        for (int n = 0; n < wtSize; ++n)
        {
            double acc = 0.0;
            for (int h = 1; h <= maxH; ++h)
            {
                const double ph = twoPi * h * n / wtSize;
                acc += a[h] * std::cos(ph) + b[h] * std::sin(ph);
            }
            out[n] = (float) (acc * 2.0 / wtSize);
        }
    }
}

namespace
{
struct Rng
{
    uint32_t s;
    float next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float) (s & 0xffffff) / 8388608.0f - 1.0f; }
};

float ph(int n, int h) { return (float) std::sin(twoPi * h * n / wtSize); }
}

static const char* names[] = { "SOFT", "REED", "GLASS", "WALK", "STEPS", "COMB", "FORMANT", "GRAIN" };
int numPresets() { return 8; }
const char* presetName(int i) { return names[i % 8]; }

void fillPreset(int index, float* t)
{
    Rng r { 0x9e3779b9u + (uint32_t) index * 7919u };
    switch (index % 8)
    {
        case 0: for (int n = 0; n < wtSize; ++n) t[n] = ph(n, 1) + 0.35f * ph(n, 3) + 0.1f * ph(n, 5); break;
        case 1: for (int n = 0; n < wtSize; ++n)
                {
                    float v = 0.0f;
                    for (int h = 1; h <= 24; ++h) v += ph(n, h) * (h % 2 ? 1.0f : 0.45f) / std::pow((float) h, 0.8f);
                    t[n] = v;
                }
                break;
        case 2: for (int n = 0; n < wtSize; ++n)
                {
                    float v = 0.0f;
                    for (int h : { 1, 5, 7, 11, 13, 17, 19 }) v += ph(n, h) / (float) std::sqrt((float) h);
                    t[n] = v;
                }
                break;
        case 3: { float v = 0.0f; for (int n = 0; n < wtSize; ++n) { v += r.next() * 0.25f; v *= 0.97f; t[n] = v; } break; }
        case 4: { float v = 0.0f; for (int n = 0; n < wtSize; ++n)
                  { if (n % 16 == 0) v = std::round(r.next() * 4.0f) / 4.0f; t[n] = v; } break; }
        case 5: for (int n = 0; n < wtSize; ++n)
                {
                    const int m = n % 64;
                    t[n] = m < 3 ? 1.0f : (m < 6 ? -0.6f : 0.0f);
                }
                break;
        case 6: for (int n = 0; n < wtSize; ++n)
                {
                    float v = 0.0f;
                    for (int h = 1; h <= 30; ++h)
                    {
                        const float d = (float) (h - 8) / 3.0f;
                        v += ph(n, h) * (std::exp(-d * d) + 0.12f / (float) h);
                    }
                    t[n] = v;
                }
                break;
        default: for (int n = 0; n < wtSize; ++n) t[n] = r.next(); break;
    }
}
}
