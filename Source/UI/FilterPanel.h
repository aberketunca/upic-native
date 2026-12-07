#pragma once
#include "HardwareLookAndFeel.h"
#include "EnvelopePanel.h"
#include "../DSP/Stft.h"
#include "../DSP/SpectralFilter.h"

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

// Labelled rotary with the value always visible. Drag vertically (shift for fine),
// double-click to reset.
class ParamKnob : public juce::Component
{
public:
    ParamKnob(juce::RangedAudioParameter& p, juce::String lbl, std::function<juce::String(float)> fmt)
        : param(p), label(std::move(lbl)), format(std::move(fmt)),
          attachment(p, [this](float) { repaint(); }, nullptr)
    {
        attachment.sendInitialUpdate();
        setMouseCursor(juce::MouseCursor::UpDownResizeCursor);
    }

    void paint(juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour(col::textDim);
        g.setFont(mono(11.0f));
        g.drawText(label.toLowerCase(), r.removeFromTop(13.0f).toNearestInt(), juce::Justification::centred, false);
        auto val = r.removeFromBottom(13.0f);
        g.setColour(col::text);
        g.setFont(mono(11.0f));
        g.drawText(format(param.convertFrom0to1(param.getValue())), val.toNearestInt(), juce::Justification::centred, false);

        const float d = juce::jmin(r.getWidth(), r.getHeight()) - 4.0f;
        const auto c = r.getCentre();
        const float a0 = juce::MathConstants<float>::pi * 1.25f, a1 = juce::MathConstants<float>::pi * 2.75f;
        const float ang = a0 + (a1 - a0) * param.getValue();

        juce::Path track, fill;
        track.addCentredArc(c.x, c.y, d * 0.5f, d * 0.5f, 0.0f, a0, a1, true);
        fill.addCentredArc(c.x, c.y, d * 0.5f, d * 0.5f, 0.0f, a0, ang, true);
        g.setColour(col::hairline);
        g.strokePath(track, juce::PathStrokeType(2.0f));
        g.setColour(col::stroke);
        g.strokePath(fill, juce::PathStrokeType(2.0f));
        g.setColour(col::orange);
        // arc angles run clockwise from 12 o'clock, so the pointer uses sin for x and -cos for y
        g.drawLine(c.x + std::sin(ang) * d * 0.15f, c.y - std::cos(ang) * d * 0.15f,
                   c.x + std::sin(ang) * d * 0.4f, c.y - std::cos(ang) * d * 0.4f, 2.0f);
    }

    void mouseDown(const juce::MouseEvent&) override { attachment.beginGesture(); start = param.getValue(); }
    void mouseDrag(const juce::MouseEvent& e) override
    {
        const float scale = e.mods.isShiftDown() ? 800.0f : 160.0f;
        attachment.setValueAsPartOfGesture(param.convertFrom0to1(
            juce::jlimit(0.0f, 1.0f, start - (float) e.getDistanceFromDragStartY() / scale)));
    }
    void mouseUp(const juce::MouseEvent&) override { attachment.endGesture(); }
    void mouseDoubleClick(const juce::MouseEvent&) override
    {
        attachment.setValueAsCompleteGesture(param.convertFrom0to1(param.getDefaultValue()));
    }

private:
    juce::RangedAudioParameter& param;
    juce::String label;
    std::function<juce::String(float)> format;
    float start = 0.0f;
    juce::ParameterAttachment attachment;
};

// Frequency response of the spectral filter. In the four cutoff modes, click or drag
// to set cutoff (left-right) and Q (up-down); the scroll wheel changes Q. The handle
// sits at the filter's height at the cutoff, so for low/high-pass it rides the peak.
class FilterGraph : public juce::Component, private juce::Timer
{
public:
    explicit FilterGraph(juce::AudioProcessorValueTreeState& apvts)
        : cutParam(*apvts.getParameter("fxCutoff")), qParam(*apvts.getParameter("fxQ")),
          modeRaw(apvts.getRawParameterValue("fxMode")), amountRaw(apvts.getRawParameterValue("fxAmount")),
          cutAtt(cutParam, [this](float) { repaint(); }, nullptr),
          qAtt(qParam, [this](float) { repaint(); }, nullptr)
    {
        cutAtt.sendInitialUpdate();
        qAtt.sendInitialUpdate();
        startTimerHz(15);
    }

    void paint(juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour(col::page);
        g.fillRect(r);
        g.setColour(col::hairline);
        g.drawRect(r, 1.0f);

        auto in = r.reduced(1.0f);
        const int mode = (int) modeRaw->load();
        const bool live = SpectralFilter::hasCutoff(mode);
        const float fc = cutParam.convertFrom0to1(cutParam.getValue());
        const float q = qParam.convertFrom0to1(qParam.getValue());

        // grid: decades and 0 dB
        g.setFont(mono(10.0f));
        for (float f : { 100.0f, 1000.0f, 10000.0f })
        {
            const float x = in.getX() + freqToX(f) * in.getWidth();
            g.setColour(col::hairline.withAlpha(0.8f));
            g.fillRect(x, in.getY(), 1.0f, in.getHeight());
            g.setColour(col::textDim);
            g.drawText(f >= 1000.0f ? juce::String((int) (f / 1000.0f)) + "k" : juce::String((int) f),
                       juce::Rectangle<float>(x + 3.0f, in.getBottom() - 14.0f, 30.0f, 12.0f).toNearestInt(),
                       juce::Justification::left, false);
        }
        g.setColour(col::hairline.brighter(0.15f));
        g.fillRect(in.getX(), dbToY(0.0f, in), in.getWidth(), 1.0f);

        juce::Path curve, area;
        const int steps = juce::jmax(2, (int) in.getWidth() / 2);
        for (int i = 0; i <= steps; ++i)
        {
            const float x01 = (float) i / (float) steps;
            const float db = responseDb(mode, xToFreq(x01), fc, q);
            const float px = in.getX() + x01 * in.getWidth(), py = dbToY(db, in);
            if (i == 0) { curve.startNewSubPath(px, py); area.startNewSubPath(px, dbToY(0.0f, in)); area.lineTo(px, py); }
            else { curve.lineTo(px, py); area.lineTo(px, py); }
        }
        area.lineTo(in.getRight(), dbToY(0.0f, in));
        area.closeSubPath();
        g.setColour(col::stroke.withAlpha(live ? 0.09f : 0.04f));
        g.fillPath(area);
        g.setColour(live ? col::stroke : col::textDim);
        g.strokePath(curve, juce::PathStrokeType(1.6f));

        if (live)
        {
            const auto h = handlePos(in, fc, q);
            g.setColour(col::orange.withAlpha(0.5f));
            g.fillRect(h.x - 0.5f, in.getY(), 1.0f, in.getHeight());
            g.setColour(col::chassis);
            g.fillEllipse(h.x - 6.0f, h.y - 6.0f, 12.0f, 12.0f);
            g.setColour(col::orange);
            g.drawEllipse(h.x - 6.0f, h.y - 6.0f, 12.0f, 12.0f, 1.8f);

            g.setColour(col::text);
            g.setFont(mono(11.0f));
            const juce::String readout = (fc >= 1000.0f ? juce::String(fc / 1000.0f, 2) + " khz" : juce::String(juce::roundToInt(fc)) + " hz")
                                         + "   q " + juce::String(q, 2);
            g.drawText(readout, in.reduced(6.0f, 4.0f).removeFromTop(14.0f).toNearestInt(), juce::Justification::left, false);
        }
        else
        {
            g.setColour(col::textDim);
            g.setFont(mono(11.0f));
            g.drawText(mode == SpectralFilter::Off ? "filter off" : "no cutoff in this mode",
                       in.reduced(6.0f, 4.0f).removeFromTop(14.0f).toNearestInt(), juce::Justification::left, false);
        }
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        if (! live()) return;
        cutAtt.beginGesture(); qAtt.beginGesture();
        set(e);
    }
    void mouseDrag(const juce::MouseEvent& e) override { if (live()) set(e); }
    void mouseUp(const juce::MouseEvent&) override { if (live()) { cutAtt.endGesture(); qAtt.endGesture(); } }
    void mouseDoubleClick(const juce::MouseEvent&) override
    {
        if (! live()) return;
        cutAtt.setValueAsCompleteGesture(1000.0f);
        qAtt.setValueAsCompleteGesture(0.707f);
    }
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
    {
        if (! live()) return;
        const float q = qParam.convertFrom0to1(qParam.getValue());
        qAtt.setValueAsCompleteGesture(juce::jlimit(0.3f, 20.0f, q * std::exp(w.deltaY * 0.8f)));
    }

private:
    static constexpr float dbMin = -30.0f, dbMax = 30.0f;

    bool live() const { return SpectralFilter::hasCutoff((int) modeRaw->load()); }
    static float freqToX(float f) { return std::log(f / 20.0f) / std::log(1000.0f); }
    static float xToFreq(float x) { return 20.0f * std::pow(1000.0f, x); }
    static float dbToY(float db, juce::Rectangle<float> in)
    {
        return in.getBottom() - (juce::jlimit(dbMin, dbMax, db) - dbMin) / (dbMax - dbMin) * in.getHeight();
    }

    float responseDb(int mode, float f, float fc, float q) const
    {
        if (SpectralFilter::hasCutoff(mode))
            return 20.0f * std::log10(std::max(1.0e-4f, SpectralFilter::filterGain(mode, f, fc, q)));
        if (mode == SpectralFilter::Tilt)
            return juce::jlimit(-30.0f, 30.0f, (amountRaw->load() * 0.02f - 1.0f) * 9.0f * std::log2(f / 1000.0f));
        return 0.0f;
    }

    juce::Point<float> handlePos(juce::Rectangle<float> in, float fc, float q) const
    {
        return { in.getX() + freqToX(fc) * in.getWidth(), dbToY(20.0f * std::log10(q), in) };
    }

    void set(const juce::MouseEvent& e)
    {
        const auto in = getLocalBounds().toFloat().reduced(1.0f);
        const float x01 = juce::jlimit(0.0f, 1.0f, (e.position.x - in.getX()) / in.getWidth());
        const float y01 = juce::jlimit(0.0f, 1.0f, (in.getBottom() - e.position.y) / in.getHeight());
        const float db = dbMin + y01 * (dbMax - dbMin);
        cutAtt.setValueAsPartOfGesture(juce::jlimit(20.0f, 20000.0f, xToFreq(x01)));
        qAtt.setValueAsPartOfGesture(juce::jlimit(0.3f, 20.0f, std::pow(10.0f, db / 20.0f)));
    }

    void timerCallback() override
    {
        const int key = (int) modeRaw->load() * 1000 + (int) amountRaw->load();
        if (key != lastKey) { lastKey = key; repaint(); }
    }

    juce::RangedAudioParameter& cutParam;
    juce::RangedAudioParameter& qParam;
    std::atomic<float>* modeRaw;
    std::atomic<float>* amountRaw;
    int lastKey = -1;
    juce::ParameterAttachment cutAtt, qAtt;
};

// Small plot of the selected analysis/synthesis window and, in orange, the sum of its
// overlapped copies. A flat orange line means the overlap adds up cleanly.
class WindowPreview : public juce::Component, private juce::Timer
{
public:
    WindowPreview(std::atomic<float>* windowIdx, std::atomic<float>* overlapIdx)
        : win(windowIdx), ov(overlapIdx) { startTimerHz(10); setInterceptsMouseClicks(false, false); }

    void paint(juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour(col::chassis.withAlpha(0.9f));
        g.fillRect(r);
        g.setColour(col::hairline);
        g.drawRect(r, 1.0f);

        const int type = (int) win->load();
        const int div = 2 << juce::jlimit(0, 2, (int) ov->load());
        constexpr int N = 128;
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

        auto in = r.reduced(4.0f, 4.0f);
        auto X = [&](int i) { return in.getX() + (float) i / (N - 1) * in.getWidth(); };
        juce::Path line, ovl;
        for (int i = 0; i < N; ++i)
        {
            const float y = in.getBottom() - w[i] * in.getHeight();
            i == 0 ? line.startNewSubPath(X(i), y) : line.lineTo(X(i), y);
            const float yo = in.getBottom() - (sum[i] / maxSum) * in.getHeight() * 0.92f;
            i == 0 ? ovl.startNewSubPath(X(i), yo) : ovl.lineTo(X(i), yo);
        }
        g.setColour(col::orange.withAlpha(0.8f));
        g.strokePath(ovl, juce::PathStrokeType(1.0f));
        g.setColour(col::ink);
        g.strokePath(line, juce::PathStrokeType(1.2f));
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
          graph(apvts),
          preview(apvts.getRawParameterValue("window"), apvts.getRawParameterValue("overlap")),
          cutoff(*apvts.getParameter("fxCutoff"), "cutoff", hz),
          q(*apvts.getParameter("fxQ"), "q", [](float v) { return juce::String(v, 2); }),
          amount(*apvts.getParameter("fxAmount"), "amount", percent),
          mix(*apvts.getParameter("fxMix"), "mix", percent)
    {
        for (auto* c : std::initializer_list<juce::Component*> { &mode, &fft, &window, &overlap, &graph, &cutoff, &q, &amount, &mix })
            addAndMakeVisible(c);
        addAndMakeVisible(preview);   // on top of the graph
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

        auto knobs = r.removeFromRight(juce::jmin(132, r.getWidth() / 2));
        r.removeFromRight(8);
        graph.setBounds(r);
        preview.setBounds(r.getRight() - 70, r.getBottom() - 34, 66, 30);

        auto top = knobs.removeFromTop(knobs.getHeight() / 2);
        const int kw = knobs.getWidth() / 2;
        cutoff.setBounds(top.removeFromLeft(kw)); q.setBounds(top);
        amount.setBounds(knobs.removeFromLeft(kw)); mix.setBounds(knobs);
    }

private:
    static juce::String percent(float v) { return juce::String(juce::roundToInt(v)) + "%"; }
    static juce::String hz(float v) { return v >= 1000.0f ? juce::String(v / 1000.0f, 2) + "k" : juce::String(juce::roundToInt(v)); }

    ChoiceButton mode, fft, window, overlap;
    FilterGraph graph;
    WindowPreview preview;
    ParamKnob cutoff, q, amount, mix;
};
}
