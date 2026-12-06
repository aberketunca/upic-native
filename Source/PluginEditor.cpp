#include "PluginEditor.h"

using namespace upic::ui;

UpicEditor::UpicEditor(UpicProcessor& p)
    : AudioProcessorEditor(&p), proc(p), bar(p), canvas(p)
{
    addAndMakeVisible(bar);
    addAndMakeVisible(canvas);

    bar.onPageSelected = [this](int i) { selectPage(i); };
    bar.onGhostChanged = [this] { canvas.setShowGhost(bar.ghostEnabled()); };
    bar.onCopy  = [this] { proc.score.copyPage(activePage); };
    bar.onPaste = [this] { proc.score.pastePage(activePage); proc.publishScore(); canvas.repaint(); };
    bar.onClear = [this] { proc.score.clearPage(activePage); proc.publishScore(); canvas.repaint(); };

    addAndMakeVisible(waveButton);
    waveAtt = std::make_unique<juce::ParameterAttachment>(*proc.apvts.getParameter("wave"),
        [this](float v) { waveButton.setButtonText("WAVE  " + proc.apvts.getParameter("wave")->getText(
                                                                   proc.apvts.getParameter("wave")->convertTo0to1(v), 8)); });
    waveButton.onClick = [this]
    {
        auto* prm = proc.apvts.getParameter("wave");
        const int next = (juce::roundToInt(prm->convertFrom0to1(prm->getValue())) + 1) % 4;
        waveAtt->setValueAsCompleteGesture(prm->convertTo0to1((float) next));
    };
    waveAtt->sendInitialUpdate();

    setWantsKeyboardFocus(true);
    setResizable(true, true);
    setResizeLimits(1100, 680, 2720, 1680);
    getConstrainer()->setFixedAspectRatio(1360.0 / 840.0);
    setSize(1360, 840);
    startTimerHz(15);
}

void UpicEditor::selectPage(int i)
{
    activePage = i;
    bar.setActivePage(i);
    canvas.setPage(i);
}

bool UpicEditor::keyPressed(const juce::KeyPress& k)
{
    const auto c = k.getTextCharacter();
    if (c >= '1' && c <= '8')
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
    waveButton.setBounds(consoleArea.reduced(6).getX() + 10, consoleArea.reduced(6).getY() + 34, 110, 26);
}

void UpicEditor::paint(juce::Graphics& g)
{
    g.fillAll(col::chassis);

    // Console wells. Controls arrive with the synth engines in milestone 3.
    static const char* titles[] = { "OSCILLATOR", "FILTER", "ENVELOPES", "MODULATION", "FX / MASTER" };
    auto area = consoleArea.reduced(6, 6);
    const int gap = 6;
    const int w = (area.getWidth() - gap * 4) / 5;
    for (int i = 0; i < 5; ++i)
    {
        auto well = area.removeFromLeft(w);
        area.removeFromLeft(gap);
        g.setColour(col::well);
        g.fillRect(well);
        g.setColour(col::hairline);
        g.drawRect(well, 1);
        g.setColour(col::textDim);
        g.setFont(mono(10.0f));
        g.drawText(titles[i], well.removeFromTop(24).reduced(10, 0), juce::Justification::centredLeft, false);
    }

}
