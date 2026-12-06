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
    enum Wave { Sine, Triangle, Saw, Square };

    void prepare(double sampleRate);
    void setSnapshot(const ScoreSnapshot* s);

    // Adds into L/R. startSeconds is the playhead at the first sample.
    void render(bool playing, double startSeconds, double durationSeconds, int wave,
                bool allPages, int activePage, float* L, float* R, int numSamples);

private:
    struct Voice
    {
        bool active = false, releasing = false, seen = false;
        int arcId = -1;
        const SnapshotArc* arc = nullptr;
        size_t seg = 0;
        double phase = 0.0;
        float fade = 0.0f;
        float lastFreq = 440.0f, lastAmp = 0.0f;
    };

    std::array<Voice, maxVoices> voices {};
    const ScoreSnapshot* snap = nullptr;
    double sr = 44100.0;
    float fadeStep = 0.001f;
};
}
