#pragma once
#include "Stft.h"
#include <array>

namespace upic
{
// Short-time Fourier transform filter on the stereo master. Frames are windowed,
// transformed, edited bin by bin, inverse-transformed, windowed again and
// overlap-added. When active it delays the signal by one transform length.
class SpectralFilter
{
public:
    enum Mode { Off, Lowpass, Highpass, Gate, Tilt, Smear, Freeze, Shift, Comb, numModes };

    void prepare(double sampleRate);
    void configure(int size, int hopDivisor, int window);

    // amount, mix: 0..1
    void process(float* L, float* R, int n, int mode, float amount, float mix);

private:
    static constexpr int ringSize = 2 * Stft::maxN;
    static constexpr int ringMask = ringSize - 1;

    struct Channel
    {
        std::array<float, ringSize> in {}, acc {};
        std::array<float, Stft::maxN / 2 + 1> smear {}, frozenMag {}, frozenPhase {};
        bool frozen = false;
    };

    void processFrame(Channel& c, uint64_t endIndex, int mode, float amount);
    float rnd();

    Stft cfg;
    double sr = 44100.0;
    uint64_t g = 0;
    uint32_t rng = 88172645u;
    Channel ch[2];
    std::array<float, Stft::maxN> re {}, im {}, tr {}, ti {};
};
}
