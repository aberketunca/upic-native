#pragma once
#include "HardwareLookAndFeel.h"

namespace upic::ui
{
// Vertical fader bound to a parameter. Thin track, square cap, mono readout.
class Fader : public juce::Component
{
public:
    Fader(juce::RangedAudioParameter& p, juce::String lbl, std::function<juce::String(float)> fmt,
          std::function<void()> changed)
        : param(p), label(std::move(lbl)), format(std::move(fmt)), onChange(std::move(changed)),
          attachment(p, [this](float) { if (onChange) onChange(); repaint(); }, nullptr)
    {
        attachment.sendInitialUpdate();
    }

    void paint(juce::Graphics& g) override
    {
        auto r = getLocalBounds();
        g.setFont(mono(10.5f));
        g.setColour(col::text);
        g.drawText(format(param.convertFrom0to1(param.getValue())), r.removeFromTop(14), juce::Justification::centred, false);
        g.setColour(col::textDim);
        g.drawText(label.toLowerCase(), r.removeFromBottom(14), juce::Justification::centred, false);

        const auto tr = trackBounds();
        g.setColour(col::hairline);
        g.fillRect(tr.getCentreX() - 0.5f, tr.getY(), 1.0f, tr.getHeight());
        for (int i = 0; i <= 4; ++i)
            g.fillRect(tr.getCentreX() - 6.0f, tr.getY() + tr.getHeight() * (float) i / 4.0f - 0.5f, 5.0f, 1.0f);

        const float y = tr.getBottom() - param.getValue() * tr.getHeight();
        g.setColour(col::ink);
        g.fillRect(tr.getCentreX() - 0.5f, y, 1.0f, tr.getBottom() - y);
        const juce::Rectangle<float> cap(tr.getCentreX() - 9.0f, y - 5.0f, 18.0f, 10.0f);
        g.setColour(col::chassis);
        g.fillRect(cap);
        g.setColour(col::ink);
        g.drawRect(cap, 1.0f);
        g.setColour(col::orange);
        g.fillRect(cap.getX() + 3.0f, cap.getCentreY() - 0.5f, cap.getWidth() - 6.0f, 1.0f);
    }

    void mouseDown(const juce::MouseEvent& e) override { attachment.beginGesture(); set(e); }
    void mouseDrag(const juce::MouseEvent& e) override { set(e); }
    void mouseUp(const juce::MouseEvent&) override { attachment.endGesture(); }
    void mouseDoubleClick(const juce::MouseEvent&) override { attachment.setValueAsCompleteGesture(param.convertFrom0to1(param.getDefaultValue())); }

private:
    juce::Rectangle<float> trackBounds() const
    {
        return getLocalBounds().toFloat().withTrimmedTop(20.0f).withTrimmedBottom(20.0f);
    }

    void set(const juce::MouseEvent& e)
    {
        const auto tr = trackBounds();
        attachment.setValueAsPartOfGesture(param.convertFrom0to1(juce::jlimit(0.0f, 1.0f, (tr.getBottom() - e.position.y) / tr.getHeight())));
    }

    juce::RangedAudioParameter& param;
    juce::String label;
    std::function<juce::String(float)> format;
    std::function<void()> onChange;
    juce::ParameterAttachment attachment;
};

class EnvelopePanel : public juce::Component
{
public:
    explicit EnvelopePanel(juce::AudioProcessorValueTreeState& apvts)
        : attack(*apvts.getParameter("attack"),   "A", time, [this] { repaint(); }),
          decay(*apvts.getParameter("decay"),     "D", time, [this] { repaint(); }),
          sustain(*apvts.getParameter("sustain"), "S", [](float v) { return juce::String(v, 2); }, [this] { repaint(); }),
          release(*apvts.getParameter("release"), "R", time, [this] { repaint(); }),
          aP(apvts.getRawParameterValue("attack")), dP(apvts.getRawParameterValue("decay")),
          sP(apvts.getRawParameterValue("sustain")), rP(apvts.getRawParameterValue("release"))
    {
        for (auto* f : { &attack, &decay, &sustain, &release })
            addAndMakeVisible(f);
    }

    void resized() override
    {
        auto r = getLocalBounds();
        preview = r.removeFromTop(juce::jmin(60, r.getHeight() / 4)).reduced(0, 2).toFloat();
        r.removeFromTop(4);
        const int w = r.getWidth() / 4;
        for (auto* f : { &attack, &decay, &sustain, &release })
            f->setBounds(r.removeFromLeft(w));
    }

    void paint(juce::Graphics& g) override
    {
        g.setColour(col::page);
        g.fillRect(preview);
        g.setColour(col::hairline);
        g.drawRect(preview, 1.0f);

        // Segment widths follow the times on a shared scale, with a fixed hold for sustain.
        const float a = aP->load(), d = dP->load(), r = rP->load(), s = sP->load();
        const float hold = juce::jmax(0.25f, (a + d + r) * 0.3f);
        const float total = a + d + hold + r;
        auto in = preview.reduced(4.0f);
        auto X = [&](float t) { return in.getX() + t / total * in.getWidth(); };
        auto Y = [&](float v) { return in.getBottom() - v * in.getHeight(); };

        juce::Path p;
        p.startNewSubPath(X(0), Y(0));
        p.lineTo(X(a), Y(1));
        p.lineTo(X(a + d), Y(s));
        p.lineTo(X(a + d + hold), Y(s));
        p.lineTo(X(total), Y(0));
        g.setColour(col::ink);
        g.strokePath(p, juce::PathStrokeType(1.2f));
    }

private:
    static juce::String time(float v)
    {
        return v < 1.0f ? juce::String(juce::roundToInt(v * 1000.0f)) + "ms" : juce::String(v, 2) + "s";
    }

    Fader attack, decay, sustain, release;
    std::atomic<float>*aP, *dP, *sP, *rP;
    juce::Rectangle<float> preview;
};
}
