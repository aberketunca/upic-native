#pragma once
#include "../Model/ScoreDocument.h"
#include "VoiceManager.h"
#include "Stft.h"
#include <array>

namespace upic
{
// Inverse-FFT overlap-add synthesis, modelled on the way the SonicSketch web
// app builds its sound. Every active stroke becomes a set of spectral lines
// (its timbre's harmonics) written straight into FFT bins, with a random phase
// per frame, and a 2048-point IFFT per 512-sample hop is overlapped back into
// the output. The bin-quantised pitch and the frame-to-frame phase scatter are
// where the gritty, granular character comes from.
class SketchEngine
{
public:
    static constexpr int ringSize = 16384;
    static constexpr int maxStates = 64;
    static constexpr int maxHarmonics = 128;

    enum Timbre { Sine, Square, Pulse, Saw, Noise, Triangle, Moog, Juno, DX7, Vox, EPiano, Pad,
                  SuperSaw, TB303, Choir, Clav, numTimbres };

    struct Params
    {
        int timbre = Sine;
        VoiceManager::Envelope env;
        int harmonics = 0;          // 0..32, used by the first six timbres
        float rolloff = 1.0f;       // 0..4
        float phaseRandom = 0.3f;   // 0..1
        float drift = 0.0f;         // 0..1
        int soloPage = -1;          // -1 plays the whole song, otherwise only this page
    };

    void prepare(double sampleRate);
    // Transform size (512..4096), hop divisor (2/4/8) and window type.
    void configure(int size, int hopDivisor, int window);
    void setSnapshot(const ScoreSnapshot* s) { snap = s; }

    // Adds into L/R.
    void process(bool playing, double startSeconds, double durationSeconds, const Params& p,
                 float* L, float* R, int n);

private:
    struct Harm { float multiple, amplitude; };
    struct State
    {
        bool used = false, seen = false;
        int id = 0;
        enum class Stage : uint8_t { Attack, Decay, Sustain, Release } stage = Stage::Attack;
        float level = 0.0f, lastFreq = 440.0f, lastAmp = 1.0f, pan = 0.0f;
        float drift = 0.0f, driftTarget = 0.0f;
        double age = 0.0;
        std::array<float, maxHarmonics> ph {};   // per-partial phase, advanced at the bin-centre rate
    };

    void generateFrame(bool playing, double tCenter, double duration, const Params& p);
    int harmonics(const Params& p, Harm* out);
    float rnd01();

    const ScoreSnapshot* snap = nullptr;
    double sr = 44100.0;
    uint32_t rng = 2463534242u;

    std::array<State, maxStates> states {};
    Stft cfg;
    std::array<float, Stft::maxN> reL {}, imL {}, reR {}, imR {};
    std::array<float, Stft::maxN / 2> tilt {};
    std::array<float, ringSize> accL {}, accR {};
    int writeIdx = 0, readIdx = 0;
};
}
