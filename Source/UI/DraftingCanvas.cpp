#include "DraftingCanvas.h"

namespace upic::ui
{
DraftingCanvas::Strip::Strip(DraftingCanvas& o) : owner(o)
{
    for (auto* b : { &pencil, &line, &select })
    {
        b->setRadioGroupId(7);
        addAndMakeVisible(b);
    }
    addAndMakeVisible(snapBtn);
    addAndMakeVisible(gridBtn);
    gridBtn.setToggleState(true, juce::dontSendNotification);
    gridBtn.onClick = [this] { owner.showGrid = gridBtn.getToggleState(); owner.repaint(); };
    pencil.setToggleState(true, juce::dontSendNotification);
    pencil.onClick = [this] { owner.tool = Tool::Pencil; };
    line.onClick   = [this] { owner.tool = Tool::Line; };
    select.onClick = [this] { owner.tool = Tool::Select; };
    snapBtn.onClick = [this]
    {
        owner.snap = owner.snap == Snap::Off ? Snap::TwelveTet : owner.snap == Snap::TwelveTet ? Snap::Harmonic : Snap::Off;
        snapBtn.setButtonText(owner.snap == Snap::Off ? "SNAP OFF" : owner.snap == Snap::TwelveTet ? "12-TET" : "HARMONIC");
    };
}

void DraftingCanvas::Strip::resized()
{
    auto r = getLocalBounds().reduced(10, 4);
    for (auto* b : { &pencil, &line, &select })
    {
        b->setBounds(r.removeFromLeft(62));
        r.removeFromLeft(3);
    }
    r.removeFromLeft(8);
    snapBtn.setBounds(r.removeFromLeft(82));
    r.removeFromLeft(3);
    gridBtn.setBounds(r.removeFromLeft(52));
}

DraftingCanvas::DraftingCanvas(UpicProcessor& p) : proc(p)
{
    addAndMakeVisible(strip);
    setMouseCursor(juce::MouseCursor::NoCursor);
    startTimerHz(30);
}

void DraftingCanvas::setPage(int p)
{
    page = p;
    proc.activePage.store(p);
    selectedArc = -1;
    stroke.clear();
    repaint();
}

void DraftingCanvas::resized()
{
    strip.setBounds(14, 14, 10 + 3 * 65 + 8 + 82 + 3 + 52 + 10 - 3, 32);
}

juce::Point<float> DraftingCanvas::toNorm(juce::Point<float> px) const
{
    const auto w = (float) getWidth(), h = (float) getHeight();
    return { juce::jlimit(0.0f, 1.0f, px.x / w), juce::jlimit(0.0f, 1.0f, 1.0f - px.y / h) };
}

juce::Point<float> DraftingCanvas::toPixel(float t, float y01) const
{
    return { t * (float) getWidth(), (1.0f - y01) * (float) getHeight() };
}

float DraftingCanvas::snapFreq(float hz) const
{
    switch (snap)
    {
        case Snap::Off: return hz;
        case Snap::TwelveTet:
            return 440.0f * std::pow(2.0f, std::round(12.0f * std::log2(hz / 440.0f)) / 12.0f);
        case Snap::Harmonic:
        {
            const float base = 55.0f;
            return base * std::max(1.0f, std::round(hz / base));
        }
    }
    return hz;
}

ArcPoint DraftingCanvas::makePoint(const juce::MouseEvent& e) const
{
    const auto n = toNorm(e.position);
    ArcPoint p;
    p.timeNorm = n.x;
    p.freqHz = snapFreq(freqFromY(n.y));
    p.pressure = e.isPressureValid() ? e.pressure : 1.0f;
    return p;
}

void DraftingCanvas::mouseDown(const juce::MouseEvent& e)
{
    // keys (space, delete, undo) are handled by the editor, so it must hold keyboard focus
    if (auto* ed = findParentComponentOfClass<juce::AudioProcessorEditor>()) ed->grabKeyboardFocus();
    movePushedUndo = false;
    lastMoveMs = juce::Time::getMillisecondCounter();
    cursorPos = e.position;

    if (tool == Tool::Select)
    {
        const auto n = toNorm(e.position);
        selectedArc = proc.score.hitTest(page, n.x, n.y, 0.025f);
        lastNorm = n;
        repaint();
        return;
    }

    lineMode = tool == Tool::Line || e.mods.isShiftDown();
    stroke.clear();
    stroke.push_back(makePoint(e));
}

void DraftingCanvas::mouseDrag(const juce::MouseEvent& e)
{
    cursorPos = e.position;
    lastMoveMs = juce::Time::getMillisecondCounter();

    if (tool == Tool::Select)
    {
        if (selectedArc >= 0)
        {
            const auto n = toNorm(e.position);
            const float dt = n.x - lastNorm.x;
            const float ratio = freqFromY(n.y) / freqFromY(lastNorm.y);
            if (! movePushedUndo) { proc.score.pushUndo(); movePushedUndo = true; }   // one undo step per drag
            const int group = proc.score.groupOf(selectedArc);
            for (auto& arc : proc.score.arcs(page))
                if (arc.id == selectedArc || (group != 0 && arc.group == group))
                    for (auto& pt : arc.points)
                    {
                        pt.timeNorm = juce::jlimit(0.0f, 1.0f, pt.timeNorm + dt);
                        pt.freqHz = juce::jlimit(minFreqHz, maxFreqHz, pt.freqHz * ratio);
                    }
            lastNorm = n;
        }
        repaint();
        return;
    }

    if (stroke.empty())
        return;

    auto p = makePoint(e);
    if (lineMode)
    {
        stroke.resize(1);
        stroke.push_back(p);
    }
    else
    {
        stroke.push_back(p);
    }
    repaint();
}

void DraftingCanvas::mouseUp(const juce::MouseEvent&)
{
    if (tool == Tool::Select)
        proc.publishScore();
    else
        commitStroke();
}

void DraftingCanvas::commitStroke()
{
    if (stroke.size() >= 2)
    {
        auto pts = lineMode ? stroke : simplify(stroke, 0.0025f);
        auto pieces = splitMonotonic(pts);
        if (! pieces.empty()) proc.score.pushUndo();
        // pieces of one stroke share a group so they select, move and delete together
        const int group = pieces.size() > 1 ? proc.score.newGroup() : 0;
        selectedArc = -1;
        for (auto& piece : pieces)
        {
            const int id = proc.score.addArc(page, std::move(piece), group);
            if (selectedArc < 0) selectedArc = id;
        }
        proc.publishScore();
    }
    stroke.clear();
    repaint();
}

void DraftingCanvas::mouseMove(const juce::MouseEvent& e)
{
    cursorPos = e.position;
    cursorInside = true;
    lastMoveMs = juce::Time::getMillisecondCounter();
    repaint();
}

void DraftingCanvas::mouseExit(const juce::MouseEvent&)
{
    cursorInside = false;
    repaint();
}

void DraftingCanvas::deleteSelected()
{
    if (selectedArc >= 0)
    {
        proc.score.pushUndo();
        proc.score.removeArc(selectedArc);
        proc.publishScore();
    }
    selectedArc = -1;
    repaint();
}

void DraftingCanvas::timerCallback()
{
    const float ph = proc.playPage.load(std::memory_order_relaxed) == page ? proc.playLocal.load(std::memory_order_relaxed) : -1.0f;
    const bool idleFade = cursorInside && juce::Time::getMillisecondCounter() - lastMoveMs < 1400;
    const float bpm = proc.bpmForUI(), dur = proc.barsForUI();
    const bool gridChanged = ! juce::approximatelyEqual(bpm, lastBpm) || ! juce::approximatelyEqual(dur, lastDur);
    lastBpm = bpm; lastDur = dur;
    if (gridChanged || ! juce::approximatelyEqual(ph, lastPlayhead) || idleFade)
    {
        lastPlayhead = ph;
        repaint();
    }
}

void DraftingCanvas::drawArc(juce::Graphics& g, const Arc& a, juce::Colour c, float thickness) const
{
    if (a.points.size() < 2)
        return;
    juce::Path path;
    for (size_t i = 0; i < a.points.size(); ++i)
    {
        const auto pt = toPixel(a.points[i].timeNorm, yFromFreq(a.points[i].freqHz));
        i == 0 ? path.startNewSubPath(pt) : path.lineTo(pt);
    }
    g.setColour(c);
    g.strokePath(path, juce::PathStrokeType(thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void DraftingCanvas::paint(juce::Graphics& g)
{
    g.fillAll(col::page);
    if (showGrid)
        drawGrid(g);

    if (showGhost)
        for (int p = 0; p < proc.pageCount.load(); ++p)
            if (p != page)
                for (const auto& a : proc.score.arcs(p))
                    drawArc(g, a, col::ghost, 1.0f);

    const int selGroup = selectedArc >= 0 ? proc.score.groupOf(selectedArc) : 0;
    for (const auto& a : proc.score.arcs(page))
        drawArc(g, a, (a.id == selectedArc || (selGroup != 0 && a.group == selGroup)) ? col::orange : col::stroke, 1.5f);

    if (stroke.size() >= 2)
    {
        Arc tmp;
        tmp.points = stroke;
        drawArc(g, tmp, col::stroke.withAlpha(0.7f), 1.5f);
    }

    const bool onThisPage = proc.playPage.load(std::memory_order_relaxed) == page;
    const float px = proc.playLocal.load(std::memory_order_relaxed) * (float) getWidth();
    if (onThisPage && (proc.playing.load(std::memory_order_relaxed) || px > 0.0f))
    {
        g.setColour(col::orange);
        g.fillRect(px - 0.5f, 0.0f, 1.0f, (float) getHeight());
    }

    drawCursor(g);
}

void DraftingCanvas::drawGrid(juce::Graphics& g) const
{
    const float w = (float) getWidth();
    // vertical time lines: one per beat, stronger per bar of four
    const int beats = juce::roundToInt(proc.barsForUI()) * 4;
    const float beatPx = w / (float) beats;
    if (beatPx * 4.0f >= 14.0f)
        for (int i = 1; i < beats; ++i)
        {
            const bool bar = (i % 4) == 0;
            if (! bar && beatPx < 14.0f) continue;
            g.setColour(col::hairline.withAlpha(bar ? 0.8f : 0.3f));
            g.fillRect((float) i * beatPx, 0.0f, 1.0f, (float) getHeight());
        }

    // horizontal pitch lines on every C; A4 gets a slightly stronger line
    g.setFont(mono(10.5f));
    for (int oct = 0; oct <= 8; ++oct)
    {
        const float c = 16.3516f * std::pow(2.0f, (float) oct);
        if (c < minFreqHz || c > maxFreqHz) continue;
        const float y = toPixel(0.0f, yFromFreq(c)).y;
        g.setColour(col::hairline.withAlpha(0.7f));
        g.fillRect(0.0f, y, w, 1.0f);
        g.setColour(col::textDim.withAlpha(0.6f));
        g.drawText("c" + juce::String(oct), 6, (int) y - 13, 30, 12, juce::Justification::left, false);
    }
    const float ya = toPixel(0.0f, yFromFreq(440.0f)).y;
    g.setColour(col::hairline.brighter(0.25f));
    g.fillRect(0.0f, ya, w, 1.0f);
    g.setColour(col::textDim);
    g.drawText("a4", 6, (int) ya - 13, 30, 12, juce::Justification::left, false);
}

void DraftingCanvas::drawCursor(juce::Graphics& g) const
{
    if (!cursorInside)
        return;

    const auto c = cursorPos;
    g.setColour(col::stroke);
    const float gap = 4.0f, arm = 11.0f;
    g.fillRect(c.x - gap - arm, c.y - 0.5f, arm, 1.0f);
    g.fillRect(c.x + gap,       c.y - 0.5f, arm, 1.0f);
    g.fillRect(c.x - 0.5f, c.y - gap - arm, 1.0f, arm);
    g.fillRect(c.x - 0.5f, c.y + gap,       1.0f, arm);

    const auto age = juce::Time::getMillisecondCounter() - lastMoveMs;
    const float alpha = age < 900 ? 1.0f : juce::jmax(0.0f, 1.0f - (float) (age - 900) / 500.0f);
    if (alpha <= 0.0f)
        return;

    const auto n = toNorm(c);
    const auto text = juce::String(freqFromY(n.y), 1) + " hz | "
                    + juce::String(n.x * proc.durationSecondsForUI(), 2).paddedLeft('0', 5) + "s | p"
                    + juce::String(page + 1);
    g.setFont(mono(12.0f));
    juce::GlyphArrangement ga;
    ga.addLineOfText(g.getCurrentFont(), text, 0.0f, 0.0f);
    const int w = (int) std::ceil(ga.getBoundingBox(0, -1, true).getWidth()) + 12;
    juce::Rectangle<float> tag(c.x + 16.0f, c.y + 14.0f, (float) w, 18.0f);
    tag = tag.constrainedWithin(getLocalBounds().toFloat().reduced(2.0f));
    g.setColour(col::chassis.withAlpha(alpha));
    g.fillRect(tag);
    g.setColour(col::hairline.withAlpha(alpha));
    g.drawRect(tag, 1.0f);
    g.setColour(col::text.withAlpha(alpha));
    g.drawText(text, tag, juce::Justification::centred, false);
}
}
