#pragma once
#include "PluginProcessor.h"
#include "UI/DraftingCanvas.h"
#include "UI/PageSwitcherBar.h"
#include "UI/EnvelopePanel.h"

class UpicEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit UpicEditor(UpicProcessor&);

    void paint(juce::Graphics&) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress&) override;

private:
    void timerCallback() override { bar.setPlaying(proc.playing.load(std::memory_order_relaxed)); }
    void selectPage(int);

    UpicProcessor& proc;
    int activePage = 0;
    upic::ui::PageSwitcherBar bar;
    upic::ui::DraftingCanvas canvas;
    juce::Rectangle<int> consoleArea;
    juce::Rectangle<int> wellRect(int i) const;
    upic::ui::EnvelopePanel envPanel;
    upic::ui::FlatButton waveButton { "WAVE" };
    std::unique_ptr<juce::ParameterAttachment> waveAtt;
};
