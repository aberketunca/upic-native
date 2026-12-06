#pragma once
#include <vector>
#include <array>

namespace upic
{
// Stereo chorus: two modulated delay taps per channel, left and right LFOs
// 180 degrees apart.
class Chorus
{
public:
    void prepare(double sampleRate);
    void process(float* L, float* R, int n, float mix);   // mix 0..1

private:
    std::vector<float> bufL, bufR;
    int size = 0, w = 0;
    double sr = 44100.0, p1 = 0.0, p2 = 0.0;
};

// 8-line feedback delay network with a Hadamard mixing matrix, slowly
// modulated line lengths and one-pole damping in the loop.
class FDNReverb
{
public:
    static constexpr int N = 8;
    void prepare(double sampleRate);
    void process(float* L, float* R, int n, float mix);   // mix 0..1

private:
    std::array<std::vector<float>, N> lines;
    std::array<int, N> len {};
    std::array<float, N> gain {}, damp {}, lfoPhase {};
    int size = 0, w = 0;
    double sr = 44100.0;
};
}
