#pragma once
#include "HardwareLookAndFeel.h"
#include "../PluginProcessor.h"

namespace upic::ui
{
// Floating recorder: rec/stop, wav or mp3, elapsed time. Files go to ~/Music/UPIC Recordings.
class RecorderPill : public juce::Component, private juce::Timer
{
public:
    explicit RecorderPill(UpicProcessor& p)
        : proc(p), formatParam(*p.apvts.getParameter("recFormat")),
          formatAtt(formatParam, [this](float v) { formatButton.setButtonText(v > 0.5f ? "mp3" : "wav"); }, nullptr)
    {
        addAndMakeVisible(recButton);
        addAndMakeVisible(formatButton);
        formatAtt.sendInitialUpdate();

        recButton.onClick = [this] { recButton.getToggleState() ? begin() : end(); };
        formatButton.onClick = [this]
        {
            if (proc.recorder.isRecording()) return;   // the format is fixed once a take starts
            formatAtt.setValueAsCompleteGesture(formatParam.convertFrom0to1(formatParam.getValue()) > 0.5f ? 0.0f : 1.0f);
        };
        startTimerHz(10);
    }

    void paint(juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour(col::chassis);
        g.fillRoundedRectangle(r, 16.0f);
        g.setColour(col::hairline);
        g.drawRoundedRectangle(r.reduced(0.5f), 16.0f, 1.0f);

        g.setFont(mono(12.0f));
        const auto area = labelArea();
        if (proc.recorder.isRecording())
        {
            g.setColour(col::orange);
            g.fillEllipse((float) area.getX(), (float) area.getCentreY() - 3.5f, 7.0f, 7.0f);
            g.setColour(col::text);
            g.drawText(clock(proc.recorder.seconds()), area.withTrimmedLeft(14), juce::Justification::centredLeft, false);
        }
        else
        {
            g.setColour(message.startsWith("saved") ? col::text : col::textDim);
            g.drawText(message.isEmpty() ? juce::String("ready") : message, area, juce::Justification::centredLeft, true);
        }
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced(8, 4);
        recButton.setBounds(r.removeFromLeft(54));
        r.removeFromLeft(3);
        formatButton.setBounds(r.removeFromLeft(48));
        r.removeFromLeft(10);
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        if (labelArea().contains(e.getPosition()) && message.startsWith("saved") && proc.recorder.lastFile().exists())
            proc.recorder.lastFile().revealToUser();
    }

    ~RecorderPill() override { if (proc.recorder.isRecording()) end(); }

private:
    juce::Rectangle<int> labelArea() const { return getLocalBounds().withTrimmedLeft(8 + 54 + 3 + 48 + 10).withTrimmedRight(10); }

    static juce::String clock(double s)
    {
        const int t = (int) s;
        return juce::String(t / 60).paddedLeft('0', 2) + ":" + juce::String(t % 60).paddedLeft('0', 2);
    }

    void begin()
    {
        juce::String error;
        const auto fmt = formatParam.getValue() > 0.5f ? Recorder::Format::Mp3 : Recorder::Format::Wav;
        const auto file = proc.recorder.start(proc.currentSampleRate(), fmt, error);
        if (file == juce::File())
        {
            recButton.setToggleState(false, juce::dontSendNotification);
            message = error;
        }
        else
        {
            message = error;   // a non-fatal note (e.g. fell back to wav), shown after the take ends
            note = error;
            recButton.setButtonText("stop");
        }
        repaint();
    }

    void end()
    {
        const auto file = proc.recorder.stop();
        recButton.setButtonText("rec");
        recButton.setToggleState(false, juce::dontSendNotification);
        message = "saved " + file.getFileName();
        if (note.isNotEmpty()) message = "saved " + file.getFileName();
        note = {};
        repaint();
    }

    void timerCallback() override { if (proc.recorder.isRecording()) repaint(); }

    UpicProcessor& proc;
    juce::RangedAudioParameter& formatParam;
    juce::ParameterAttachment formatAtt;
    FlatButton recButton { "rec", true }, formatButton { "wav" };
    juce::String message, note;
};
}
