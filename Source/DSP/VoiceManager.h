#pragma once
#include "../Model/ScoreDocument.h"
#include <array>

namespace upic
{
// Fixed pool of voices. Nothing in here allocates; the snapshot is read-only.
class VoiceManager
{
public:
    static constexpr int maxVoices = 32;
    static constexpr int maxPartials = 10;

    // Append new entries at the end: the index is what gets saved.
    enum Wave { Sine, Triangle, Saw, Square, Pulse25, Pulse12, Organ, Fold, Table, Noise,
                Spectral, Bell, FM, Ring, Cloud, numWaves };

    struct Envelope { float attack = 0.01f, decay = 0.2f, sustain = 0.8f, release = 0.15f; };

    struct Params
    {
        int wave = Sine;
        Envelope env;
        const float* mips = nullptr;   // wtLevels * wtSize floats, or null
        int soloPage = -1;             // -1 plays the whole song, otherwise only this page
        float drift = 0.0f;            // 0..1
    };

    void prepare(double sampleRate);
    void setSnapshot(const ScoreSnapshot* s);

    // Adds into L/R. startSeconds is the playhead at the first sample.
    void render(bool playing, double startSeconds, double durationSeconds, const Params& p,
                float* L, float* R, int numSamples);

private:
    struct Grain { float pos = 0.0f, len = 1.0f, mul = 1.0f; double phase = 0.0; };

    struct Voice
    {
        bool active = false, releasing = false, seen = false;
        int arcId = -1;
        const SnapshotArc* arc = nullptr;
        size_t seg = 0;
        double phase = 0.0, phase2 = 0.0;
        enum class Stage : uint8_t { Attack, Decay, Sustain, Release } stage = Stage::Attack;
        float level = 0.0f;
        float lastFreq = 440.0f;
        uint32_t rng = 1u;
        float noiseVal = 0.0f;
        double age = 0.0;                          // seconds since the voice started
        std::array<double, maxPartials> partPhase {};
        std::array<float, maxPartials> partAmp {};
        int ampCounter = 0;
        std::array<Grain, 2> grains {};
        float driftTarget = 0.0f, driftValue = 0.0f;
        int driftCounter = 0;
        float pan = 0.0f;
        double slot = 0.0, K = 1.0;       // position of this voice's page in the song
    };

    float rand(Voice& v);   // -1..1

    std::array<Voice, maxVoices> voices {};
    const ScoreSnapshot* snap = nullptr;
    double sr = 44100.0;
};
}
