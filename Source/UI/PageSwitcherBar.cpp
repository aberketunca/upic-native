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
                                                              &clearButton, &bpmBox, &durationBox, &outKnob, &addPageButton })
        addAndMakeVisible(c);

    playButton.onClick = [this] { proc.commands.push({ Command::Type::Play, 0.0f }); };
    stopButton.onClick = [this] { proc.commands.push({ Command::Type::Stop, 0.0f }); };
    ghostButton.onClick = [this] { if (onGhostChanged) onGhostChanged(); };
    copyButton.onClick  = [this] { if (onCopy) onCopy(); };
    pasteButton.onClick = [this] { if (onPaste) onPaste(); };
    clearButton.onClick = [this] { if (onClear) onClear(); };
    ghostButton.setToggleState(true, juce::dontSendNotification);
    // song: pages play one after another (empty pages are skipped). page: audition the page you are on.
    allPagesButton.onStateChange = [this]
    {
        allPagesButton.setButtonText(allPagesButton.getToggleState() ? "SONG" : "PAGE");
    };
    allPagesButton.onStateChange();
    addPageButton.onClick = [this] { if (onAddPage) onAddPage(); };
    rebuildTabs();
}

void PageSwitcherBar::rebuildTabs()
{
    tabs.clear();
    const int n = proc.pageCount.load();
    for (int i = 0; i < n; ++i)
    {
        auto t = std::make_unique<FlatButton>(juce::String(i + 1), true);
        t->setRadioGroupId(1);
        t->onClick = [this, i] { activeIndex = i; if (onPageSelected) onPageSelected(i); };
        addAndMakeVisible(*t);
        tabs.push_back(std::move(t));
    }
    addPageButton.setEnabled(n < upic::numPages);
    activeIndex = juce::jmin(activeIndex, n - 1);
    tabs[(size_t) activeIndex]->setToggleState(true, juce::dontSendNotification);
    resized();
}

void PageSwitcherBar::setActivePage(int page)
{
    activeIndex = juce::jlimit(0, (int) tabs.size() - 1, page);
    tabs[(size_t) activeIndex]->setToggleState(true, juce::dontSendNotification);
}

void PageSwitcherBar::setPlayingPage(int page, bool playing)
{
    for (size_t i = 0; i < tabs.size(); ++i)
        tabs[i]->setMarked(playing && (int) i == page);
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

    // tabs share whatever room is left between the left controls and the right-hand buttons
    const int rightFixed = 3 * 56 + 58 + 58 + 6;
    const int slots = (int) tabs.size() + 1;
    const int tabW = juce::jlimit(18, 28, (r.getWidth() - rightFixed) / juce::jmax(1, slots) - 4);
    for (auto& t : tabs) place(*t, tabW);
    place(addPageButton, tabW);
    r.removeFromLeft(6);
    place(allPagesButton, 54);
    place(ghostButton, 54);

    // utilities pinned to the right edge
    for (auto* b : { &clearButton, &pasteButton, &copyButton })
    {
        b->setBounds(r.removeFromRight(52));
        r.removeFromRight(4);
    }
}
}
