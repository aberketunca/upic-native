#pragma once
#include "PluginProcessor.h"
#include "UI/DraftingCanvas.h"
#include "UI/PageSwitcherBar.h"
#include "UI/EnvelopePanel.h"
#include "UI/WavetableEditor.h"
#include "UI/FilterPanel.h"

class UpicEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit UpicEditor(UpicProcessor&);
    ~UpicEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress&) override;

private:
    void timerCallback() override { bar.setPlaying(proc.playing.load(std::memory_order_relaxed)); }
    void selectPage(int);

    upic::ui::HardwareLookAndFeel laf;   // declared first so it outlives every child
    UpicProcessor& proc;
    int activePage = 0;
    upic::ui::PageSwitcherBar bar;
    upic::ui::DraftingCanvas canvas;
    juce::Rectangle<int> consoleArea;
    juce::Rectangle<int> wellRect(int i) const;
    upic::ui::EnvelopePanel envPanel;
    upic::ui::FilterPanel filterPanel;
    upic::ui::FlatButton waveButton { "WAVE" }, presetButton { "PRESET" };
    upic::ui::WavetableEditor tableEditor;
    std::unique_ptr<upic::ui::Fader> chorusFader, reverbFader, chopFader, driftFader;
    std::unique_ptr<upic::ui::DragBox> harmBox, rollBox, phaseBox;
    void showWaveMenu();
    int presetIndex = 0;
    std::unique_ptr<juce::ParameterAttachment> waveAtt;
};
