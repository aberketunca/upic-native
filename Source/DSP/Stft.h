#pragma once
#include <cstdint>

namespace upic
{
enum class WindowType { Hann, Hamming, Blackman, Sine, Triangle, Gauss, Rect, count };

const char* windowName(int type);
// Periodic window value for sample n of N.
float windowValue(int type, int n, int N);

// Transform size, window and hop shared by the synthesis engine and the
// spectral filter. All storage is fixed so it can be reconfigured on the audio
// thread without allocating.
struct Stft
{
    static constexpr int maxN = 4096;

    int N = 2048, H = 512, windowType = 0;
    float window[maxN] {};
    float cosTable[maxN] {};
    uint16_t rev[maxN] {};
    float sumWin = 2.0f;     // mean overlap-added window gain at this hop
    float sumWinSq = 1.5f;   // same for window^2 (analysis + synthesis)

    // hopDivisor: 2, 4 or 8 (50 / 75 / 87.5 % overlap)
    void configure(int size, int hopDivisor, int window);
    void transform(float* re, float* im, bool inverse) const;   // inverse is scaled by 1/N
};
}
