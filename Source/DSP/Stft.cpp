#include "Stft.h"
#include <cmath>
#include <utility>

namespace upic
{
static constexpr double twoPi = 6.283185307179586;

static const char* names[] = { "HANN", "HAMMING", "BLACKMAN", "SINE", "TRIANGLE", "GAUSS", "RECT" };
const char* windowName(int t) { return names[t % (int) WindowType::count]; }

float windowValue(int type, int n, int N)
{
    const double x = (double) n / N;
    switch ((WindowType) type)
    {
        case WindowType::Hann:     return (float) (0.5 - 0.5 * std::cos(twoPi * x));
        case WindowType::Hamming:  return (float) (0.54 - 0.46 * std::cos(twoPi * x));
        case WindowType::Blackman: return (float) (0.42 - 0.5 * std::cos(twoPi * x) + 0.08 * std::cos(2.0 * twoPi * x));
        case WindowType::Sine:     return (float) std::sin(twoPi * 0.5 * x);
        case WindowType::Triangle: return (float) (1.0 - std::abs(2.0 * x - 1.0));
        case WindowType::Gauss:    { const double d = (x - 0.5) / 0.17; return (float) std::exp(-0.5 * d * d); }
        case WindowType::Rect:
        case WindowType::count:    break;
    }
    return 1.0f;
}

void Stft::configure(int size, int hopDivisor, int type)
{
    N = size;
    H = size / hopDivisor;
    windowType = type;

    for (int i = 0; i < N; ++i)
    {
        window[i] = windowValue(type, i, N);
        cosTable[i] = (float) std::cos(twoPi * i / N);
    }
    int bits = 0; while ((1 << bits) < N) ++bits;
    for (int i = 0; i < N; ++i)
    {
        int r = 0;
        for (int b = 0; b < bits; ++b) if (i & (1 << b)) r |= 1 << (bits - 1 - b);
        rev[i] = (uint16_t) r;
    }

    // average of the summed overlapping windows over one hop
    double s1 = 0.0, s2 = 0.0;
    for (int n = 0; n < H; ++n)
        for (int k = n; k < N; k += H) { s1 += window[k]; s2 += (double) window[k] * window[k]; }
    sumWin = (float) (s1 / H);
    sumWinSq = (float) (s2 / H);
    if (sumWin < 1.0e-3f) sumWin = 1.0f;
    if (sumWinSq < 1.0e-3f) sumWinSq = 1.0f;
}

void Stft::transform(float* re, float* im, bool inverse) const
{
    for (int i = 0; i < N; ++i)
    {
        const int j = rev[i];
        if (i < j) { std::swap(re[i], re[j]); std::swap(im[i], im[j]); }
    }
    const float sign = inverse ? 1.0f : -1.0f;
    for (int len = 1; len < N; len <<= 1)
    {
        const int step = N / (2 * len);
        for (int a = 0; a < N; a += 2 * len)
            for (int k = 0; k < len; ++k)
            {
                const int tw = k * step;
                const float c = cosTable[tw];
                const float s = sign * cosTable[(tw + N * 3 / 4) % N];   // sin(x) = cos(x - pi/2)
                const int i0 = a + k, i1 = i0 + len;
                const float tr = re[i1] * c - im[i1] * s, ti = re[i1] * s + im[i1] * c;
                re[i1] = re[i0] - tr; im[i1] = im[i0] - ti;
                re[i0] += tr;         im[i0] += ti;
            }
    }
    if (inverse)
    {
        const float g = 1.0f / (float) N;
        for (int i = 0; i < N; ++i) { re[i] *= g; im[i] *= g; }
    }
}
}
