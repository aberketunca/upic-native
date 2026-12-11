#include "PluginEditor.h"
#if JUCE_MAC
 #include "MacWindowStyle.h"
#endif

using namespace upic::ui;

#if JucePlugin_Build_Standalone
 #include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>
#endif

// Standalone only: a native macOS menu with the audio-device dialog the stock window hides behind its own bar.
struct UpicEditor::StandaloneMenu : public juce::MenuBarModel
{
    StandaloneMenu()
    {
       #if JUCE_MAC
        extra.addItem(1, "audio settings...");
        juce::MenuBarModel::setMacMainMenu(this, &extra);
       #endif
    }
    ~StandaloneMenu() override
    {
       #if JUCE_MAC
        juce::MenuBarModel::setMacMainMenu(nullptr);
       #endif
    }
    juce::StringArray getMenuBarNames() override { return {}; }
    juce::PopupMenu getMenuForIndex(int, const juce::String&) override { return {}; }
    void menuItemSelected(int id, int) override
    {
       #if JucePlugin_Build_Standalone
        if (id == 1)
            if (auto* holder = juce::StandalonePluginHolder::getInstance())
                holder->showAudioSettingsDialog();
       #else
        juce::ignoreUnused(id);
       #endif
    }
    juce::PopupMenu extra;
};

UpicEditor::~UpicEditor()
{
    standaloneMenu.reset();
    setLookAndFeel(nullptr);
}

void UpicEditor::timerCallback()
{
    bar.setPlaying(proc.playing.load(std::memory_order_relaxed));
    bar.setPlayingPage(proc.playPage.load(std::memory_order_relaxed), proc.playing.load(std::memory_order_relaxed));
    if (proc.pageCount.load() != (int) bar.tabCount()) bar.rebuildTabs();
    const int rev = proc.scoreRevision.load();
    if (rev != seenScoreRevision)
    {
        seenScoreRevision = rev;
        canvas.repaint();
    }
}

// In the standalone app the stock window paints its own petrol-blue title bar.
// Switch to the system title bar and match the window colour to the UI.
// Space and the number keys only work while the editor holds keyboard focus. Nothing
// gives it focus when the window first opens, so take it once the window is showing.
void UpicEditor::takeKeyboardFocus()
{
    juce::Component::SafePointer<UpicEditor> self(this);
    juce::Timer::callAfterDelay(150, [self]
    {
        if (self != nullptr && self->isShowing() && ! self->hasKeyboardFocus(true))
            self->grabKeyboardFocus();
    });
}

void UpicEditor::visibilityChanged()
{
    if (isVisible()) takeKeyboardFocus();
}

void UpicEditor::parentHierarchyChanged()
{
    takeKeyboardFocus();
    if (windowStyled || ! juce::JUCEApplicationBase::isStandaloneApp()) return;
    if (auto* w = dynamic_cast<juce::DocumentWindow*>(getTopLevelComponent()))
    {
        windowStyled = true;
        w->setBackgroundColour(col::chassis);
       #if JUCE_MAC
        w->setUsingNativeTitleBar(true);
        upicStyleMacWindow(w->getWindowHandle(), col::chassis.getFloatRed(), col::chassis.getFloatGreen(), col::chassis.getFloatBlue());
       #endif
        standaloneMenu = std::make_unique<StandaloneMenu>();
    }
}

UpicEditor::UpicEditor(UpicProcessor& p)
    : AudioProcessorEditor(&p), proc(p), bar(p), canvas(p), recorderPill(p), envPanel(p.apvts), filterPanel(p.apvts)
{
    addAndMakeVisible(bar);
    addAndMakeVisible(canvas);
    addAndMakeVisible(recorderPill);
    addAndMakeVisible(envPanel);
    addAndMakeVisible(filterPanel);

    bar.onPageSelected = [this](int i) { selectPage(i); };
    bar.onGhostChanged = [this] { canvas.setShowGhost(bar.ghostEnabled()); };
    bar.onAddPage = [this]
    {
        const int n = proc.pageCount.load();
        if (n >= upic::numPages) return;
        proc.pageCount.store(n + 1);
        bar.rebuildTabs();
        selectPage(n);
    };
    bar.onCopy  = [this] { proc.score.copyPage(activePage); };
    bar.onPaste = [this] { proc.score.pushUndo(); proc.score.pastePage(activePage); proc.publishScore(); canvas.repaint(); };
    bar.onClear = [this] { proc.score.pushUndo(); proc.score.clearPage(activePage); proc.publishScore(); canvas.repaint(); };

    setLookAndFeel(&laf);
    auto percent = [](float v) { return juce::String(juce::roundToInt(v)) + "%"; };
    auto make = [&](std::unique_ptr<Fader>& f, const char* id, const char* label, std::function<juce::String(float)> fmt)
    {
        f = std::make_unique<Fader>(*proc.apvts.getParameter(id), label, fmt, [] {});
        addAndMakeVisible(*f);
    };
    make(chorusFader, "chorus", "CHORUS", percent);
    make(reverbFader, "reverb", "REVERB", percent);
    make(chopFader,   "chop",   "CHOP", percent);
    make(driftFader,  "drift",  "DRIFT", percent);
    auto box = [&](std::unique_ptr<DragBox>& b, const char* id, const char* label, const char* unit, int dp)
    {
        b = std::make_unique<DragBox>(*proc.apvts.getParameter(id), label, unit, dp);
        addAndMakeVisible(*b);
    };
    box(harmBox,  "harm",  "HARM",  "",  0);
    box(rollBox,  "roll",  "ROLL",  "",  1);
    box(phaseBox, "phase", "PHASE", "%", 0);

    for (auto* c : std::initializer_list<juce::Component*> { &presetButton, &tableEditor })
        addAndMakeVisible(c);
    tableEditor.setTable(proc.wavetableRaw().data());
    tableEditor.onChange = [this](const float* t) { proc.setWavetable(t); };
    presetButton.onClick = [this]
    {
        presetIndex = (presetIndex + 1) % upic::numPresets();
        std::array<float, upic::wtSize> t;
        upic::fillPreset(presetIndex, t.data());
        const float peak = *std::max_element(t.begin(), t.end(), [](float a, float b) { return std::abs(a) < std::abs(b); });
        for (auto& v : t) v /= std::max(1.0e-6f, std::abs(peak));
        tableEditor.setTable(t.data());
        proc.setWavetable(t.data());
        presetButton.setButtonText(upic::presetName(presetIndex));
    };
    presetButton.setButtonText(upic::presetName(0));
    addAndMakeVisible(waveButton);
    waveAtt = std::make_unique<juce::ParameterAttachment>(*proc.apvts.getParameter("wave"),
        [this](float v) { waveButton.setButtonText("WAVE: " + proc.apvts.getParameter("wave")->getText(
                                                                   proc.apvts.getParameter("wave")->convertTo0to1(v), 12) + "  v"); });
    waveButton.onClick = [this] { showWaveMenu(); };
    waveAtt->sendInitialUpdate();

    setWantsKeyboardFocus(true);
    setResizable(true, true);
    setResizeLimits(1100, 680, 2720, 1680);
    getConstrainer()->setFixedAspectRatio(1360.0 / 840.0);
    setSize(1360, 840);
    startTimerHz(15);
}

void UpicEditor::showWaveMenu()
{
    using V = upic::VoiceManager;
    auto* prm = proc.apvts.getParameter("wave");
    const int current = juce::roundToInt(prm->convertFrom0to1(prm->getValue()));

    struct Group { const char* title; std::initializer_list<int> items; };
    const Group groups[] = {
        { "SKETCH  (IFFT)", { V::numWaves + 0, V::numWaves + 1, V::numWaves + 2, V::numWaves + 3, V::numWaves + 4, V::numWaves + 5,
                              V::numWaves + 6, V::numWaves + 7, V::numWaves + 8, V::numWaves + 9, V::numWaves + 10, V::numWaves + 11,
                              V::numWaves + 12, V::numWaves + 13, V::numWaves + 14, V::numWaves + 15 } },
        { "BASIC",        { V::Sine, V::Triangle, V::Saw, V::Square, V::Pulse25, V::Pulse12 } },
        { "COMPLEX",      { V::Organ, V::Fold } },
        { "SPECTRAL",     { V::Spectral, V::Bell, V::FM, V::Ring } },
        { "CONCRETE",     { V::Table, V::Cloud, V::Noise } },
    };

    juce::PopupMenu menu;
    for (const auto& grp : groups)
    {
        menu.addSectionHeader(juce::String(grp.title).toLowerCase());
        for (int w : grp.items)
            menu.addItem(w + 1, prm->getText(prm->convertTo0to1((float) w), 16).toLowerCase(), true, w == current);
    }

    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&waveButton).withMinimumWidth(waveButton.getWidth()),
                       [this](int result)
                       {
                           if (result > 0 && waveAtt != nullptr)
                               waveAtt->setValueAsCompleteGesture((float) (result - 1));
                       });
}

void UpicEditor::afterScoreChange()
{
    canvas.clearSelection();
    proc.publishScore();
    canvas.repaint();
}

void UpicEditor::selectPage(int i)
{
    activePage = i;
    bar.setActivePage(i);
    canvas.setPage(i);
}

bool UpicEditor::keyPressed(const juce::KeyPress& k)
{
    const auto mods = k.getModifiers();
    const int code = k.getKeyCode();
    if (mods.isCommandDown() || mods.isCtrlDown())
    {
        const bool shift = mods.isShiftDown();
        if (code == 'Z' || code == 'z')
        {
            if (shift ? proc.score.redo() : proc.score.undo()) afterScoreChange();
            return true;
        }
        if (code == 'Y' || code == 'y')
        {
            if (proc.score.redo()) afterScoreChange();
            return true;
        }
        if (code == 'C' || code == 'c') { proc.score.copyPage(activePage); return true; }
        if (code == 'V' || code == 'v')
        {
            proc.score.pushUndo();
            proc.score.pastePage(activePage);
            afterScoreChange();
            return true;
        }
        return false;
    }

    const auto c = k.getTextCharacter();
    if (c >= '1' && c <= '9' && c - '1' < proc.pageCount.load())
    {
        selectPage(c - '1');
        return true;
    }
    if (k == juce::KeyPress::spaceKey)
    {
        proc.commands.push({ proc.playing.load() ? upic::Command::Type::Stop : upic::Command::Type::Play, 0.0f });
        return true;
    }
    if (k == juce::KeyPress::deleteKey || k == juce::KeyPress::backspaceKey)
    {
        canvas.deleteSelected();
        return true;
    }
    return false;
}

void UpicEditor::resized()
{
    auto r = getLocalBounds();
    bar.setBounds(r.removeFromTop(44));
    consoleArea = r.removeFromBottom(juce::roundToInt((float) r.getHeight() * 0.35f));
    canvas.setBounds(r);
    recorderPill.setBounds(r.getRight() - 14 - 300, r.getY() + 14, 300, 32);
    auto w0 = wellRect(0);
    waveButton.setBounds(w0.getX() + 10, w0.getY() + 30, juce::jmax(120, w0.getWidth() - 20 - 88), 26);
    presetButton.setBounds(waveButton.getRight() + 4, w0.getY() + 30, 84, 26);
    {
        auto row = juce::Rectangle<int>(w0.getX() + 10, w0.getY() + 62, w0.getWidth() - 20, 26);
        const int bw = (row.getWidth() - 8) / 3;
        harmBox->setBounds(row.removeFromLeft(bw)); row.removeFromLeft(4);
        rollBox->setBounds(row.removeFromLeft(bw)); row.removeFromLeft(4);
        phaseBox->setBounds(row);
    }
    tableEditor.setBounds(w0.getX() + 10, w0.getY() + 96, w0.getWidth() - 20, juce::jmax(36, w0.getHeight() - 108));
    filterPanel.setBounds(wellRect(1).withTrimmedTop(28).reduced(10, 6));
    envPanel.setBounds(wellRect(2).withTrimmedTop(26).reduced(10, 6));
    auto w3 = wellRect(3).withTrimmedTop(28).reduced(10, 6);
    const int fw = w3.getWidth() / 4;
    for (auto* f : { chorusFader.get(), reverbFader.get(), chopFader.get(), driftFader.get() })
        f->setBounds(w3.removeFromLeft(fw));
}


void UpicEditor::paint(juce::Graphics& g)
{
    g.fillAll(col::chassis);

    // Console wells. Controls arrive with the synth engines in milestone 3.
    static const char* titles[] = { "OSCILLATOR", "SPECTRAL FILTER", "ENVELOPES", "MODULATION" };
    for (int i = 0; i < 4; ++i)
    {
        auto well = wellRect(i);
        g.setColour(col::well);
        g.fillRect(well);
        g.setColour(col::hairline);
        g.drawRect(well, 1);
        g.setColour(col::textDim);
        g.setFont(mono(11.5f));
        g.drawText(juce::String(titles[i]).toLowerCase(), well.removeFromTop(24).reduced(10, 0), juce::Justification::centredLeft, false);
    }
}

juce::Rectangle<int> UpicEditor::wellRect(int i) const
{
    auto area = consoleArea.reduced(6, 6);
    const int gap = 6;
    const int w = (area.getWidth() - gap * 3) / 4;
    return { area.getX() + i * (w + gap), area.getY(), w, area.getHeight() };
}
