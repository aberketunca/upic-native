#pragma once
#include <array>
#include <cstdint>

namespace upic
{
// Random stutter that loops the last few milliseconds of the signal. No allocation; all state is in the object.
class GlitchFX
{
public:
    void prepare(double sampleRate);
    // chop 0..1; 0 leaves the signal untouched.
    void process(float* L, float* R, int n, float chop);

private:
    float rnd();   // 0..1
    void newSegment(float chop);

    static constexpr int bufSize = 8192;
    std::array<float, bufSize> bufL {}, bufR {};
    int writePos = 0;

    double sr = 44100.0;
    uint32_t rng = 0x2545F491u;

    // stutter
    bool stuttering = false;
    int segLeft = 0, loopLen = 0, loopStart = 0, loopPos = 0;
};
}
