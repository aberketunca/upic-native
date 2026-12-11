#include "ScoreDocument.h"
#include <cmath>
#include <algorithm>

namespace upic
{
float yFromFreq(float hz, float lo, float hi)
{
    hz = std::clamp(hz, lo, hi);
    return std::log(hz / lo) / std::log(hi / lo);
}

float freqFromY(float y01, float lo, float hi)
{
    return lo * std::pow(hi / lo, std::clamp(y01, 0.0f, 1.0f));
}

static float distToSegment(float px, float py, float ax, float ay, float bx, float by)
{
    const float dx = bx - ax, dy = by - ay;
    const float len2 = dx * dx + dy * dy;
    float u = len2 > 0.0f ? ((px - ax) * dx + (py - ay) * dy) / len2 : 0.0f;
    u = std::clamp(u, 0.0f, 1.0f);
    return std::hypot(px - (ax + u * dx), py - (ay + u * dy));
}

static void rdp(const std::vector<ArcPoint>& p, size_t first, size_t last, float eps,
                std::vector<bool>& keep)
{
    if (last <= first + 1)
        return;

    float worst = 0.0f;
    size_t idx = first;
    const float ax = p[first].timeNorm, ay = yFromFreq(p[first].freqHz);
    const float bx = p[last].timeNorm,  by = yFromFreq(p[last].freqHz);

    for (size_t i = first + 1; i < last; ++i)
    {
        const float d = distToSegment(p[i].timeNorm, yFromFreq(p[i].freqHz), ax, ay, bx, by);
        if (d > worst) { worst = d; idx = i; }
    }

    if (worst > eps)
    {
        keep[idx] = true;
        rdp(p, first, idx, eps, keep);
        rdp(p, idx, last, eps, keep);
    }
}

std::vector<ArcPoint> simplify(const std::vector<ArcPoint>& in, float epsilon)
{
    if (in.size() < 3)
        return in;

    std::vector<bool> keep(in.size(), false);
    keep.front() = keep.back() = true;
    rdp(in, 0, in.size() - 1, epsilon, keep);

    std::vector<ArcPoint> out;
    for (size_t i = 0; i < in.size(); ++i)
        if (keep[i])
            out.push_back(in[i]);
    return out;
}

std::vector<std::vector<ArcPoint>> splitMonotonic(const std::vector<ArcPoint>& in, float tol)
{
    std::vector<std::vector<ArcPoint>> runs;
    if (in.size() < 2)
        return runs;

    std::vector<ArcPoint> cur { in.front() };
    int dir = 0;   // +1 forward in time, -1 backward, 0 not yet known
    for (size_t i = 1; i < in.size(); ++i)
    {
        const float dt = in[i].timeNorm - in[i - 1].timeNorm;
        const int d = dt > tol ? 1 : (dt < -tol ? -1 : 0);

        if (d != 0 && dir != 0 && d != dir)
        {
            runs.push_back(cur);
            cur = { in[i - 1] };           // the turning point belongs to both pieces
            dir = d;
        }
        else if (d != 0 && dir == 0)
            dir = d;
        cur.push_back(in[i]);
    }
    runs.push_back(cur);

    // backwards pieces: reverse; then make every piece time-ordered
    std::vector<std::vector<ArcPoint>> out;
    for (auto& r : runs)
    {
        if (r.size() < 2) continue;
        if (r.front().timeNorm > r.back().timeNorm) std::reverse(r.begin(), r.end());
        std::stable_sort(r.begin(), r.end(), [](const ArcPoint& a, const ArcPoint& b) { return a.timeNorm < b.timeNorm; });
        out.push_back(std::move(r));
    }
    return out;
}

ScoreSnapshot* ScoreDocument::makeSnapshot() const
{
    auto* snap = new ScoreSnapshot();
    snap->slotOfPage.fill(-1);
    snap->pageOfSlot.fill(0);
    int slot = 0;
    for (int p = 0; p < numPages; ++p)
    {
        const bool hasStroke = std::any_of(pages[(size_t) p].begin(), pages[(size_t) p].end(),
                                           [](const Arc& a) { return a.points.size() >= 2; });
        if (hasStroke) { snap->slotOfPage[(size_t) p] = slot; snap->pageOfSlot[(size_t) slot] = p; ++slot; }
    }
    snap->slots = std::max(1, slot);
    for (const auto& page : pages)
        for (const auto& a : page)
        {
            SnapshotArc s;
            s.id = a.id; s.page = a.pageIndex; s.pan = a.pan; s.gain = a.gain;
            s.points = a.points;
            std::stable_sort(s.points.begin(), s.points.end(),
                             [](const ArcPoint& x, const ArcPoint& y) { return x.timeNorm < y.timeNorm; });
            snap->arcs.push_back(std::move(s));
        }
    return snap;
}

int ScoreDocument::addArc(int page, std::vector<ArcPoint> points, int group)
{
    if (points.size() < 2)
        return -1;

    Arc a;
    a.id = nextId++;
    a.pageIndex = page;
    a.group = group;
    a.points = std::move(points);
    pages[(size_t) page].push_back(std::move(a));
    return pages[(size_t) page].back().id;
}

int ScoreDocument::groupOf(int arcId) const
{
    for (const auto& page : pages)
        for (const auto& a : page)
            if (a.id == arcId) return a.group;
    return 0;
}

bool ScoreDocument::removeArc(int arcId)
{
    const int g = groupOf(arcId);
    bool removed = false;
    for (auto& page : pages)
    {
        const auto before = page.size();
        page.erase(std::remove_if(page.begin(), page.end(),
                                  [=](const Arc& a) { return a.id == arcId || (g != 0 && a.group == g); }),
                   page.end());
        removed |= page.size() != before;
    }
    return removed;
}

void ScoreDocument::pushUndo()
{
    undoStack.push_back(pages);
    if (undoStack.size() > 200) undoStack.erase(undoStack.begin());
    redoStack.clear();
}

bool ScoreDocument::undo()
{
    if (undoStack.empty()) return false;
    redoStack.push_back(pages);
    pages = std::move(undoStack.back());
    undoStack.pop_back();
    return true;
}

bool ScoreDocument::redo()
{
    if (redoStack.empty()) return false;
    undoStack.push_back(pages);
    pages = std::move(redoStack.back());
    redoStack.pop_back();
    return true;
}

void ScoreDocument::clearPage(int page) { pages[(size_t) page].clear(); }
void ScoreDocument::copyPage(int page)  { clipboard = pages[(size_t) page]; }

void ScoreDocument::pastePage(int page)
{
    std::vector<std::pair<int, int>> remap;   // old group -> new group
    for (auto a : clipboard)
    {
        if (a.group != 0)
        {
            auto it = std::find_if(remap.begin(), remap.end(), [&](auto& m) { return m.first == a.group; });
            if (it == remap.end()) { remap.push_back({ a.group, nextGroup++ }); it = remap.end() - 1; }
            a.group = it->second;
        }
        a.id = nextId++;
        a.pageIndex = page;
        pages[(size_t) page].push_back(std::move(a));
    }
}

int ScoreDocument::hitTest(int page, float t, float y01, float maxDist) const
{
    int best = -1;
    float bestD = maxDist;
    for (const auto& a : pages[(size_t) page])
        for (size_t i = 1; i < a.points.size(); ++i)
        {
            const auto& p = a.points[i - 1];
            const auto& q = a.points[i];
            const float d = distToSegment(t, y01, p.timeNorm, yFromFreq(p.freqHz),
                                          q.timeNorm, yFromFreq(q.freqHz));
            if (d < bestD) { bestD = d; best = a.id; }
        }
    return best;
}
}
