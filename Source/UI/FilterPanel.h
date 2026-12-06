#pragma once
#include "HardwareLookAndFeel.h"
#include "EnvelopePanel.h"
#include "../DSP/Stft.h"

namespace upic::ui
{
// Button that opens a popup of a choice parameter's values.
class ChoiceButton : public FlatButton
{
public:
    ChoiceButton(juce::RangedAudioParameter& p, juce::String lbl)
        : FlatButton(lbl), param(p), label(std::move(lbl)),
          attachment(p, [this](float v) { setButtonText(label + ": " + param.getText(param.convertTo0to1(v), 16)); }, nullptr)
    {
        attachment.sendInitialUpdate();
        onClick = [this]
        {
            juce::PopupMenu menu;
            const auto names = param.getAllValueStrings();
            const int current = juce::roundToInt(param.convertFrom0to1(param.getValue()));
            for (int i = 0; i < names.size(); ++i)
                menu.addItem(i + 1, names[i].toLowerCase(), true, i == current);
            menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withMinimumWidth(getWidth()),
                               [this](int r) { if (r > 0) attachment.setValueAsCompleteGesture((float) (r - 1)); });
        };
    }

private:
    juce::RangedAudioParameter& param;
    juce::String label;
    juce::ParameterAttachment attachment;
};

// Plots the selected analysis/synthesis window and, in orange, the sum of its
// overlapped copies. A flat orange line means the overlap adds up cleanly.
class WindowPreview : public juce::Component, private juce::Timer
{
public:
    WindowPreview(std::atomic<float>* windowIdx, std::atomic<float>* overlapIdx)
        : win(windowIdx), ov(overlapIdx) { startTimerHz(10); }

    void paint(juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour(col::page);
        g.fillRect(r);
        g.setColour(col::hairline);
        g.drawRect(r, 1.0f);

        const int type = (int) win->load();
        const int div = 2 << juce::jlimit(0, 2, (int) ov->load());
        constexpr int N = 256;
        const int H = N / div;
        float w[N], sum[N];
        for (int i = 0; i < N; ++i) w[i] = upic::windowValue(type, i, N);
        float maxSum = 1.0e-6f;
        for (int i = 0; i < N; ++i)
        {
            float s = 0.0f;
            for (int k = i % H; k < N; k += H) s += w[k];
            sum[i] = s;
            maxSum = std::max(maxSum, s);
        }

        auto in = r.reduced(6.0f, 8.0f);
        auto X = [&](int i) { return in.getX() + (float) i / (N - 1) * in.getWidth(); };

        juce::Path fill, line, ovl;
        fill.startNewSubPath(X(0), in.getBottom());
        for (int i = 0; i < N; ++i)
        {
            const float y = in.getBottom() - w[i] * in.getHeight();
            fill.lineTo(X(i), y);
            i == 0 ? line.startNewSubPath(X(i), y) : line.lineTo(X(i), y);
            const float yo = in.getBottom() - (sum[i] / maxSum) * in.getHeight() * 0.92f;
            i == 0 ? ovl.startNewSubPath(X(i), yo) : ovl.lineTo(X(i), yo);
        }
        fill.lineTo(X(N - 1), in.getBottom());
        fill.closeSubPath();
        g.setColour(col::ink.withAlpha(0.08f));
        g.fillPath(fill);
        g.setColour(col::orange.withAlpha(0.8f));
        g.strokePath(ovl, juce::PathStrokeType(1.0f));
        g.setColour(col::ink);
        g.strokePath(line, juce::PathStrokeType(1.3f));
    }

private:
    void timerCallback() override
    {
        const int key = (int) win->load() * 8 + (int) ov->load();
        if (key != last) { last = key; repaint(); }
    }

    std::atomic<float>* win;
    std::atomic<float>* ov;
    int last = -1;
};

class FilterPanel : public juce::Component
{
public:
    explicit FilterPanel(juce::AudioProcessorValueTreeState& apvts)
        : mode(*apvts.getParameter("fxMode"), "FILTER"),
          fft(*apvts.getParameter("fftSize"), "FFT"),
          window(*apvts.getParameter("window"), "WIN"),
          overlap(*apvts.getParameter("overlap"), "OVER"),
          preview(apvts.getRawParameterValue("window"), apvts.getRawParameterValue("overlap")),
          amount(*apvts.getParameter("fxAmount"), "AMOUNT", percent, [] {}),
          mix(*apvts.getParameter("fxMix"), "MIX", percent, [] {})
    {
        for (auto* c : std::initializer_list<juce::Component*> { &mode, &fft, &window, &overlap, &preview, &amount, &mix })
            addAndMakeVisible(c);
    }

    void resized() override
    {
        auto r = getLocalBounds();
        mode.setBounds(r.removeFromTop(26));
        r.removeFromTop(4);
        auto row = r.removeFromTop(26);
        const int w = (row.getWidth() - 8) / 3;
        fft.setBounds(row.removeFromLeft(w));     row.removeFromLeft(4);
        window.setBounds(row.removeFromLeft(w));  row.removeFromLeft(4);
        overlap.setBounds(row);
        r.removeFromTop(8);
        auto faders = r.removeFromRight(juce::jmin(120, r.getWidth() / 2));
        r.removeFromRight(8);
        preview.setBounds(r.removeFromTop(juce::jmax(40, r.getHeight())));
        amount.setBounds(faders.removeFromLeft(faders.getWidth() / 2));
        mix.setBounds(faders);
    }

private:
    static juce::String percent(float v) { return juce::String(juce::roundToInt(v)) + "%"; }

    ChoiceButton mode, fft, window, overlap;
    WindowPreview preview;
    Fader amount, mix;
};
}
