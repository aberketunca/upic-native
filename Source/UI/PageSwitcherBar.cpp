#include "PageSwitcherBar.h"

namespace upic::ui
{
PageSwitcherBar::PageSwitcherBar(UpicProcessor& p)
    : proc(p),
      outKnob(*p.apvts.getParameter("outGain"), [](float v) { return juce::String(v, 0); }),
      bpmBox(*p.apvts.getParameter("bpm"), "BPM", "", 0),
      durationBox(*p.apvts.getParameter("bars"), "BARS", "", 0),
      loopAtt(*p.apvts.getParameter("loop"), loopButton),
      hostAtt(*p.apvts.getParameter("hostSync"), hostSyncButton),
      allPagesAtt(*p.apvts.getParameter("allPages"), allPagesButton)
{
    for (auto* c : std::initializer_list<juce::Component*> { &playButton, &stopButton, &loopButton, &hostSyncButton,
                                                              &allPagesButton, &ghostButton, &copyButton, &pasteButton,
                                                              &clearButton, &bpmBox, &durationBox, &outKnob })
        addAndMakeVisible(c);

    playButton.onClick = [this] { proc.commands.push({ Command::Type::Play, 0.0f }); };
    stopButton.onClick = [this] { proc.commands.push({ Command::Type::Stop, 0.0f }); };
    ghostButton.onClick = [this] { if (onGhostChanged) onGhostChanged(); };
    copyButton.onClick  = [this] { if (onCopy) onCopy(); };
    pasteButton.onClick = [this] { if (onPaste) onPaste(); };
    clearButton.onClick = [this] { if (onClear) onClear(); };
    ghostButton.setToggleState(true, juce::dontSendNotification);
    allPagesButton.onStateChange = [this]
    {
        allPagesButton.setButtonText(allPagesButton.getToggleState() ? "ALL PAGES" : "SOLO PAGE");
    };
    allPagesButton.onStateChange();

    for (int i = 0; i < 8; ++i)
    {
        tabs[(size_t) i] = std::make_unique<FlatButton>(juce::String(i + 1), true);
        tabs[(size_t) i]->setRadioGroupId(1);
        tabs[(size_t) i]->onClick = [this, i] { if (onPageSelected) onPageSelected(i); };
        addAndMakeVisible(*tabs[(size_t) i]);
    }
    tabs[0]->setToggleState(true, juce::dontSendNotification);
}

void PageSwitcherBar::setActivePage(int page)
{
    tabs[(size_t) page]->setToggleState(true, juce::dontSendNotification);
}

void PageSwitcherBar::paint(juce::Graphics& g)
{
    g.fillAll(col::chassis);
    g.setColour(col::hairline);
    g.fillRect(0, getHeight() - 1, getWidth(), 1);
}

void PageSwitcherBar::resized()
{
    auto r = getLocalBounds().reduced(8, 7);
    auto place = [&r](juce::Component& c, int w) { c.setBounds(r.removeFromLeft(w)); r.removeFromLeft(4); };

    place(outKnob, 34);
    r.removeFromLeft(4);
    place(playButton, 46);
    place(stopButton, 46);
    place(loopButton, 46);
    r.removeFromLeft(4);
    place(bpmBox, 92);
    place(durationBox, 92);
    place(hostSyncButton, 78);
    r.removeFromLeft(10);

    for (auto& t : tabs) place(*t, 26);
    r.removeFromLeft(6);
    place(allPagesButton, 82);
    place(ghostButton, 54);

    // utilities pinned to the right edge
    for (auto* b : { &clearButton, &pasteButton, &copyButton })
    {
        b->setBounds(r.removeFromRight(52));
        r.removeFromRight(4);
    }
}
}
