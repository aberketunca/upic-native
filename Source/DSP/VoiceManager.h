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
    enum Wave { Sine, Triangle, Saw, Square, Pulse25, Pulse12, Organ, Fold, numWaves };

    struct Envelope { float attack = 0.01f, decay = 0.2f, sustain = 0.8f, release = 0.15f; };

    void prepare(double sampleRate);
    void setSnapshot(const ScoreSnapshot* s);

    // Adds into L/R. startSeconds is the playhead at the first sample.
    void render(bool playing, double startSeconds, double durationSeconds, int wave, const Envelope& env,
                bool allPages, int activePage, float* L, float* R, int numSamples);

private:
    struct Voice
    {
        bool active = false, releasing = false, seen = false;
        int arcId = -1;
        const SnapshotArc* arc = nullptr;
        size_t seg = 0;
        double phase = 0.0;
        enum class Stage : uint8_t { Attack, Decay, Sustain, Release } stage = Stage::Attack;
        float level = 0.0f;
        float lastFreq = 440.0f, lastAmp = 0.0f;
    };

    std::array<Voice, maxVoices> voices {};
    const ScoreSnapshot* snap = nullptr;
    double sr = 44100.0;
};
}
