#pragma once
#include "HardwareLookAndFeel.h"
#include "../PluginProcessor.h"

namespace upic::ui
{
class PageSwitcherBar : public juce::Component
{
public:
    explicit PageSwitcherBar(UpicProcessor&);

    void setActivePage(int page);
    bool ghostEnabled() const { return ghostButton.getToggleState(); }
    void setPlaying(bool p) { playButton.setToggleState(p, juce::dontSendNotification); }

    std::function<void(int)> onPageSelected;
    std::function<void()> onGhostChanged, onCopy, onPaste, onClear;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    UpicProcessor& proc;
    FlatButton playButton { "PLAY" }, stopButton { "STOP" }, loopButton { "LOOP", true },
               hostSyncButton { "HOST SYNC", true }, allPagesButton { "ALL PAGES", true },
               ghostButton { "GHOST", true }, copyButton { "COPY" }, pasteButton { "PASTE" },
               clearButton { "CLEAR" };
    std::array<std::unique_ptr<FlatButton>, 8> tabs;
    Knob outKnob;
    DragBox bpmBox, durationBox;
    juce::ButtonParameterAttachment loopAtt, hostAtt, allPagesAtt;

};
}
