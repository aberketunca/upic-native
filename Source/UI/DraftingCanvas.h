#pragma once
#include "HardwareLookAndFeel.h"
#include "../PluginProcessor.h"

namespace upic::ui
{
class DraftingCanvas : public juce::Component, private juce::Timer
{
public:
    enum class Tool { Pencil, Line, Select };
    enum class Snap { Off, TwelveTet, Harmonic };

    explicit DraftingCanvas(UpicProcessor&);

    void setPage(int page);
    void setShowGhost(bool b) { showGhost = b; repaint(); }
    void deleteSelected();
    void clearSelection() { selectedArc = -1; repaint(); }

    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override;

private:
    void timerCallback() override;
    juce::Point<float> toNorm(juce::Point<float> px) const;     // x: time 0..1, y: 0 bottom..1 top
    juce::Point<float> toPixel(float t, float y01) const;
    ArcPoint makePoint(const juce::MouseEvent&) const;
    float snapFreq(float hz) const;
    void drawArc(juce::Graphics&, const Arc&, juce::Colour, float thickness) const;
    void drawGrid(juce::Graphics&) const;
    void drawCursor(juce::Graphics&) const;
    void commitStroke();

    UpicProcessor& proc;
    int page = 0;
    bool showGhost = true;
    bool showGrid = true;
    Tool tool = Tool::Pencil;
    Snap snap = Snap::Off;

    std::vector<ArcPoint> stroke;
    bool lineMode = false;
    int selectedArc = -1;
    bool movePushedUndo = false;
    juce::Point<float> lastNorm;

    juce::Point<float> cursorPos;
    bool cursorInside = false;
    juce::uint32 lastMoveMs = 0;
    float lastPlayhead = 0.0f, lastBpm = 0.0f, lastDur = 0.0f;

    // floating tool strip
    struct Strip : public juce::Component
    {
        explicit Strip(DraftingCanvas& o);
        void paint(juce::Graphics& g) override { g.setColour(col::chassis); g.fillRoundedRectangle(getLocalBounds().toFloat(), 16.0f);
                                                 g.setColour(col::hairline); g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(0.5f), 16.0f, 1.0f); }
        void resized() override;
        DraftingCanvas& owner;
        FlatButton pencil { "PENCIL", true }, line { "LINE", true }, select { "SELECT", true }, snapBtn { "SNAP OFF" }, gridBtn { "GRID", true };
    } strip { *this };
};
}
