#include "MasterFX.h"
#include <cmath>
#include <algorithm>

namespace upic
{
static constexpr double twoPi = 6.283185307179586;

static inline float readFrac(const std::vector<float>& b, int size, double pos)
{
    while (pos < 0.0) pos += size;
    const int i0 = (int) pos;
    const float f = (float) (pos - i0);
    return b[(size_t) (i0 % size)] * (1.0f - f) + b[(size_t) ((i0 + 1) % size)] * f;
}

// ---- Chorus
void Chorus::prepare(double sampleRate)
{
    sr = sampleRate;
    size = (int) (sr * 0.05) + 8;
    bufL.assign((size_t) size, 0.0f);
    bufR.assign((size_t) size, 0.0f);
    w = 0;
}

void Chorus::process(float* L, float* R, int n, float mix)
{
    if (mix < 0.001f || size == 0) return;
    for (int i = 0; i < n; ++i)
    {
        bufL[(size_t) w] = L[i];
        bufR[(size_t) w] = R[i];

        const double a1 = std::sin(twoPi * p1), a2 = std::sin(twoPi * p2);
        const double dl1 = sr * (0.0115 + 0.0035 * a1), dl2 = sr * (0.0175 + 0.0030 * a2);
        const double dr1 = sr * (0.0115 - 0.0035 * a1), dr2 = sr * (0.0175 - 0.0030 * a2);

        const float wl = 0.5f * (readFrac(bufL, size, w - dl1) + readFrac(bufL, size, w - dl2));
        const float wr = 0.5f * (readFrac(bufR, size, w - dr1) + readFrac(bufR, size, w - dr2));

        L[i] = L[i] * (1.0f - 0.35f * mix) + wl * mix * 0.9f;
        R[i] = R[i] * (1.0f - 0.35f * mix) + wr * mix * 0.9f;

        w = (w + 1) % size;
        p1 += 0.37 / sr; if (p1 >= 1.0) p1 -= 1.0;
        p2 += 0.61 / sr; if (p2 >= 1.0) p2 -= 1.0;
    }
}

// ---- FDN reverb
void FDNReverb::prepare(double sampleRate)
{
    sr = sampleRate;
    static constexpr int base[N] = { 1423, 1747, 2087, 2447, 2819, 3251, 3697, 4157 };   // primes at 48 kHz
    const double rt60 = 5.0;
    size = (int) (4157.0 * sr / 48000.0) + 64;
    for (int i = 0; i < N; ++i)
    {
        len[(size_t) i] = (int) (base[i] * sr / 48000.0);
        lines[(size_t) i].assign((size_t) size, 0.0f);
        gain[(size_t) i] = (float) std::pow(10.0, -3.0 * len[(size_t) i] / (sr * rt60));
        damp[(size_t) i] = 0.0f;
        lfoPhase[(size_t) i] = (float) i / N;
    }
    w = 0;
}

void FDNReverb::process(float* L, float* R, int n, float mix)
{
    if (mix < 0.001f || size == 0) return;
    constexpr float norm = 0.35355339f;   // 1/sqrt(8)
    const float wet = mix * 0.6f;

    for (int i = 0; i < n; ++i)
    {
        float y[N];
        for (int k = 0; k < N; ++k)
        {
            lfoPhase[(size_t) k] += (0.07f + 0.013f * (float) k) / (float) sr;
            if (lfoPhase[(size_t) k] >= 1.0f) lfoPhase[(size_t) k] -= 1.0f;
            const double mod = 6.0 * std::sin(twoPi * lfoPhase[(size_t) k]);
            float d = readFrac(lines[(size_t) k], size, (double) w - (double) len[(size_t) k] + mod);
            damp[(size_t) k] += 0.45f * (d - damp[(size_t) k]);          // high frequencies die faster
            y[k] = damp[(size_t) k] * gain[(size_t) k];
        }

        // fast Walsh-Hadamard transform
        for (int h = 1; h < N; h <<= 1)
            for (int a = 0; a < N; a += h << 1)
                for (int b = a; b < a + h; ++b)
                {
                    const float u = y[b], v = y[b + h];
                    y[b] = u + v;
                    y[b + h] = u - v;
                }

        const float inL = L[i], inR = R[i];
        float outL = 0.0f, outR = 0.0f;
        for (int k = 0; k < N; ++k)
        {
            const float in = (k % 2 == 0 ? inL : inR) * 0.25f;
            lines[(size_t) k][(size_t) w] = in + y[k] * norm;
            (k % 2 == 0 ? outL : outR) += y[k] * norm;
        }

        L[i] += outL * wet;
        R[i] += outR * wet;
        w = (w + 1) % size;
    }
}
}
