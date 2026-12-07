#include "SpectralFilter.h"
#include <cmath>
#include <algorithm>

namespace upic
{
static constexpr float twoPi = 6.283185307179586f;

void SpectralFilter::prepare(double sampleRate)
{
    sr = sampleRate;
    configure(cfg.N, cfg.N / cfg.H, cfg.windowType);
}

void SpectralFilter::configure(int size, int hopDivisor, int window)
{
    cfg.configure(size, hopDivisor, window);
    for (auto& c : ch)
    {
        c.in.fill(0.0f); c.acc.fill(0.0f);
        c.smear.fill(0.0f); c.frozenMag.fill(0.0f); c.frozenPhase.fill(0.0f);
        c.frozen = false;
    }
    g = 0;
}

float SpectralFilter::filterGain(int mode, float f, float fc, float q)
{
    const float r = f / std::max(1.0f, fc);
    const float r2 = r * r;
    const float a = 1.0f - r2;
    const float d = std::sqrt(a * a + (r / q) * (r / q)) + 1.0e-9f;
    float g = 1.0f;
    switch (mode)
    {
        case Lowpass:  g = 1.0f / d; break;
        case Highpass: g = r2 / d; break;
        case Bandpass: g = (r / q) / d; break;
        case Notch:    g = std::abs(a) / d; break;
        default: break;
    }
    return std::min(g, 31.6f);   // cap resonance at +30 dB
}

float SpectralFilter::rnd()
{
    rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
    return (float) (rng & 0xffffff) / 16777216.0f;
}

void SpectralFilter::processFrame(Channel& c, uint64_t end, int mode, float amount)
{
    const int N = cfg.N, K = N / 2;
    const uint64_t start = end - (uint64_t) N;
    for (int i = 0; i < N; ++i)
    {
        re[(size_t) i] = c.in[(size_t) ((start + (uint64_t) i) & ringMask)] * cfg.window[i];
        im[(size_t) i] = 0.0f;
    }
    cfg.transform(re.data(), im.data(), false);

    const float binHz = (float) (sr / N);
    auto gainAll = [&](auto fn)
    {
        for (int k = 0; k <= K; ++k)
        {
            const float gk = fn(k);
            re[(size_t) k] *= gk; im[(size_t) k] *= gk;
        }
    };

    switch (mode)
    {
        case SpectralFilter::Lowpass:
        case SpectralFilter::Highpass:
        case SpectralFilter::Bandpass:
        case SpectralFilter::Notch:
            gainAll([&](int k) { return filterGain(mode, std::max(1.0f, (float) k * binHz), curCutoff, curQ); });
            break;
        case SpectralFilter::Gate:
        {
            float peak = 0.0f;
            for (int k = 0; k <= K; ++k) peak = std::max(peak, std::hypot(re[(size_t) k], im[(size_t) k]));
            const float thr = amount * 0.35f * peak;
            gainAll([&](int k)
            {
                const float m = std::hypot(re[(size_t) k], im[(size_t) k]);
                return std::clamp((m - thr * 0.7f) / (thr * 0.6f + 1.0e-9f), 0.0f, 1.0f);
            });
            break;
        }
        case SpectralFilter::Tilt:
        {
            const float slope = (amount * 2.0f - 1.0f) * 9.0f;           // dB per octave around 1 kHz
            gainAll([&](int k)
            {
                const float f = std::max(20.0f, (float) k * binHz);
                const float db = std::clamp(slope * std::log2(f / 1000.0f), -30.0f, 30.0f);
                return std::pow(10.0f, db / 20.0f);
            });
            break;
        }
        case SpectralFilter::Smear:
        {
            const float decay = std::pow(0.3f + 0.69f * amount, (float) cfg.H / 512.0f);
            for (int k = 0; k <= K; ++k)
            {
                const float m = std::hypot(re[(size_t) k], im[(size_t) k]);
                float& s = c.smear[(size_t) k];
                s = std::max(m, s * decay);
                const float gk = m > 1.0e-9f ? std::min(40.0f, s / m) : 0.0f;
                re[(size_t) k] *= gk; im[(size_t) k] *= gk;
            }
            break;
        }
        case SpectralFilter::Freeze:
        {
            const bool want = amount >= 0.5f;
            if (want && ! c.frozen)
                for (int k = 0; k <= K; ++k)
                {
                    c.frozenMag[(size_t) k] = std::hypot(re[(size_t) k], im[(size_t) k]);
                    c.frozenPhase[(size_t) k] = std::atan2(im[(size_t) k], re[(size_t) k]);
                }
            c.frozen = want;
            if (c.frozen)
            {
                const float adv = twoPi * (float) cfg.H / (float) N;       // bin-centre phase advance per hop
                for (int k = 0; k <= K; ++k)
                {
                    float& ph = c.frozenPhase[(size_t) k];
                    ph += adv * (float) k + (rnd() - 0.5f) * 0.35f;
                    ph = std::remainder(ph, twoPi);
                    re[(size_t) k] = c.frozenMag[(size_t) k] * std::cos(ph);
                    im[(size_t) k] = c.frozenMag[(size_t) k] * std::sin(ph);
                }
            }
            break;
        }
        case SpectralFilter::Shift:
        {
            const int s = (int) std::lround((amount * 2.0f - 1.0f) * (float) (N / 16));
            for (int k = 0; k <= K; ++k)
            {
                const int src = k - s;
                tr[(size_t) k] = (src >= 1 && src <= K) ? re[(size_t) src] : 0.0f;
                ti[(size_t) k] = (src >= 1 && src <= K) ? im[(size_t) src] : 0.0f;
            }
            for (int k = 0; k <= K; ++k) { re[(size_t) k] = tr[(size_t) k]; im[(size_t) k] = ti[(size_t) k]; }
            break;
        }
        case SpectralFilter::Comb:
        {
            const float p = 3.0f + (1.0f - amount) * (1.0f - amount) * 120.0f;   // spacing in bins
            gainAll([&](int k) { return 0.5f + 0.5f * std::cos(twoPi * (float) k / p); });
            break;
        }
        default: break;
    }

    // rebuild the negative-frequency half so the result stays real
    im[0] = 0.0f; im[(size_t) K] = 0.0f;
    for (int k = 1; k < K; ++k) { re[(size_t) (N - k)] = re[(size_t) k]; im[(size_t) (N - k)] = -im[(size_t) k]; }

    cfg.transform(re.data(), im.data(), true);
    const float norm = 1.0f / cfg.sumWinSq;
    for (int i = 0; i < N; ++i)
        c.acc[(size_t) ((start + (uint64_t) i) & ringMask)] += re[(size_t) i] * cfg.window[i] * norm;
}

void SpectralFilter::process(float* L, float* R, int n, int mode, float amount, float mix, float cutoff, float q)
{
    curCutoff = cutoff;
    curQ = q;
    float* data[2] = { L, R };
    const int N = cfg.N, H = cfg.H;
    const bool active = mode != Off;

    for (int i = 0; i < n; ++i)
    {
        for (int c = 0; c < 2; ++c)
        {
            auto& chn = ch[c];
            const float x = data[c][i];
            chn.in[(size_t) (g & ringMask)] = x;

            if (active && (g + 1) % (uint64_t) H == 0 && g + 1 >= (uint64_t) N)
                processFrame(chn, g + 1, mode, amount);

            if (active)
            {
                float wet = 0.0f, dry = 0.0f;
                if (g >= (uint64_t) N)
                {
                    const auto idx = (size_t) ((g - (uint64_t) N) & ringMask);
                    wet = chn.acc[idx];
                    dry = chn.in[idx];
                    chn.acc[idx] = 0.0f;
                }
                data[c][i] = dry * (1.0f - mix) + wet * mix;
            }
            else
                chn.acc[(size_t) (g & ringMask)] = 0.0f;
        }
        ++g;
    }
}
}
