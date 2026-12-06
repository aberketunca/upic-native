#pragma once
#include <array>
#include <cstdint>
#include <cmath>
#include <vector>

namespace upic
{
struct ArcPoint
{
    float timeNorm = 0.0f;   // 0..1 across the score duration
    float freqHz   = 440.0f;
    float pressure = 1.0f;
};

struct Arc
{
    int id = 0;
    int pageIndex = 0;
    std::vector<ArcPoint> points;
    float pan = 0.0f;
    float gain = 1.0f;
    int engineOverrideId = -1;
};

constexpr int numPages = 8;
constexpr float minFreqHz = 20.0f;
constexpr float maxFreqHz = 8000.0f;

// Canvas height <-> frequency, logarithmic. y01 = 0 is the bottom.
float freqFromY(float y01, float lo = minFreqHz, float hi = maxFreqHz);
float yFromFreq(float hz,  float lo = minFreqHz, float hi = maxFreqHz);

// Ramer-Douglas-Peucker on (timeNorm, log-frequency position). epsilon is in
// normalised canvas units.
std::vector<ArcPoint> simplify(const std::vector<ArcPoint>& in, float epsilon);

// Immutable copy of the score handed to the audio thread. Built on the UI
// thread, never modified after publication.
struct SnapshotArc
{
    int id = 0;
    int page = 0;
    float pan = 0.0f;
    float gain = 1.0f;
    std::vector<ArcPoint> points;   // time-ordered
};

struct ScoreSnapshot
{
    std::vector<SnapshotArc> arcs;
};

class ScoreDocument
{
public:
    ScoreSnapshot* makeSnapshot() const;

    int addArc(int page, std::vector<ArcPoint> points);
    bool removeArc(int arcId);
    void clearPage(int page);
    void copyPage(int page);
    void pastePage(int page);

    const std::vector<Arc>& arcs(int page) const { return pages[(size_t) page]; }
    std::vector<Arc>& arcs(int page)              { return pages[(size_t) page]; }

    // Arc whose polyline passes within maxDist (normalised units) of the point.
    int hitTest(int page, float t, float y01, float maxDist) const;

    float durationSeconds = 10.0f;

private:
    std::array<std::vector<Arc>, numPages> pages;
    std::vector<Arc> clipboard;
    int nextId = 1;
};
}
