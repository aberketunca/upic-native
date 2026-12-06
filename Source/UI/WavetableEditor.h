#pragma once
#include "HardwareLookAndFeel.h"
#include "../DSP/Wavetable.h"
#include <array>

namespace upic::ui
{
// One-cycle waveform you draw directly. Dragging writes samples under the
// cursor, interpolating across skipped columns so fast strokes leave no gaps.
class WavetableEditor : public juce::Component
{
public:
    std::function<void(const float*)> onChange;

    void setTable(const float* t) { std::copy(t, t + wtSize, table.begin()); repaint(); }

    void paint(juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour(col::page);
        g.fillRect(r);
        g.setColour(col::hairline);
        g.drawRect(r, 1.0f);
        g.fillRect(r.getX(), r.getCentreY(), r.getWidth(), 1.0f);

        const float peak = *std::max_element(table.begin(), table.end(), [](float a, float b) { return std::abs(a) < std::abs(b); });
        const float scale = std::max(1.0f, std::abs(peak));
        juce::Path p;
        for (int i = 0; i < wtSize; ++i)
        {
            const float x = r.getX() + (float) i / (wtSize - 1) * r.getWidth();
            const float y = r.getCentreY() - table[(size_t) i] / scale * (r.getHeight() * 0.5f - 3.0f);
            i == 0 ? p.startNewSubPath(x, y) : p.lineTo(x, y);
        }
        g.setColour(col::phosphor);
        g.strokePath(p, juce::PathStrokeType(1.2f));
    }

    void mouseDown(const juce::MouseEvent& e) override { lastIndex = -1; write(e); }
    void mouseDrag(const juce::MouseEvent& e) override { write(e); }
    void mouseUp(const juce::MouseEvent&) override { if (onChange) onChange(table.data()); }

private:
    void write(const juce::MouseEvent& e)
    {
        const int i = juce::jlimit(0, wtSize - 1, (int) (e.position.x / (float) getWidth() * wtSize));
        const float v = juce::jlimit(-1.0f, 1.0f, 1.0f - 2.0f * e.position.y / (float) getHeight());
        if (lastIndex < 0) { table[(size_t) i] = v; }
        else
        {
            const int a = std::min(lastIndex, i), b = std::max(lastIndex, i);
            for (int k = a; k <= b; ++k)
            {
                const float u = b == a ? 1.0f : (float) (k - lastIndex) / (float) (i - lastIndex);
                table[(size_t) k] = lastValue + (v - lastValue) * u;
            }
        }
        lastIndex = i;
        lastValue = v;
        repaint();
        if (onChange) onChange(table.data());   // live preview while drawing
    }

    std::array<float, wtSize> table {};
    int lastIndex = -1;
    float lastValue = 0.0f;
};
}
