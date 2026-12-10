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
    void rebuildTabs();                       // after the page count changes
    void setPlayingPage(int page, bool playing);
    size_t tabCount() const { return tabs.size(); }
    bool ghostEnabled() const { return ghostButton.getToggleState(); }
    void setPlaying(bool p) { playButton.setToggleState(p, juce::dontSendNotification); }

    std::function<void(int)> onPageSelected;
    std::function<void()> onGhostChanged, onCopy, onPaste, onClear, onAddPage;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    UpicProcessor& proc;
    FlatButton playButton { "PLAY" }, stopButton { "STOP" }, loopButton { "LOOP", true },
               hostSyncButton { "HOST SYNC", true }, allPagesButton { "SONG", true }, addPageButton { "+" },
               ghostButton { "GHOST", true }, copyButton { "COPY" }, pasteButton { "PASTE" },
               clearButton { "CLEAR" };
    std::vector<std::unique_ptr<FlatButton>> tabs;
    int activeIndex = 0;
    Knob outKnob;
    DragBox bpmBox, durationBox;
    juce::ButtonParameterAttachment loopAtt, hostAtt, allPagesAtt;

};
}
