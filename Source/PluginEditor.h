#pragma once
#include "PluginProcessor.h"
#include "UI/DraftingCanvas.h"
#include "UI/PageSwitcherBar.h"
#include "UI/EnvelopePanel.h"
#include "UI/WavetableEditor.h"
#include "UI/FilterPanel.h"
#include "UI/RecorderPill.h"

class UpicEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit UpicEditor(UpicProcessor&);
    ~UpicEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress&) override;

private:
    void timerCallback() override;
    void parentHierarchyChanged() override;
    void visibilityChanged() override;
    void takeKeyboardFocus();
    void selectPage(int);
    void afterScoreChange();

    upic::ui::HardwareLookAndFeel laf;   // declared first so it outlives every child
    UpicProcessor& proc;
    int activePage = 0;
    upic::ui::PageSwitcherBar bar;
    upic::ui::DraftingCanvas canvas;
    upic::ui::RecorderPill recorderPill;
    int seenScoreRevision = 0;
    struct StandaloneMenu;
    std::unique_ptr<StandaloneMenu> standaloneMenu;
    bool windowStyled = false;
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
