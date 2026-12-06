#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>

namespace upic::ui
{
namespace col
{
    inline const juce::Colour chassis   { 0xff0d0e10 };
    inline const juce::Colour page      { 0xff121417 };
    inline const juce::Colour well      { 0xff16181c };
    inline const juce::Colour hairline  { 0xff262930 };
    inline const juce::Colour ink       { 0xfff2f4f8 };
    inline const juce::Colour orange    { 0xffff5500 };
    inline const juce::Colour ghost     { 0xff2e3440 };
    inline const juce::Colour phosphor  { 0xff00d285 };
    inline const juce::Colour text      { 0xffe6e8ec };
    inline const juce::Colour textDim   { 0xff7d8491 };
}

inline juce::Font mono(float height, bool bold = false)
{
    static const juce::String name = []
    {
        const auto all = juce::Font::findAllTypefaceNames();
        for (auto* n : { "JetBrains Mono", "SF Mono", "Menlo", "Consolas", "Courier New" })
            if (all.contains(n)) return juce::String(n);
        return juce::Font::getDefaultMonospacedFontName();
    }();
    return juce::Font(juce::FontOptions(name, height, bold ? juce::Font::bold : juce::Font::plain));
}

// Flat rectangular key. Active state is marked by a 2px orange bar and brighter
// ink rather than a fill, closer to a printed panel legend than a web button.
class FlatButton : public juce::Button
{
public:
    explicit FlatButton(const juce::String& label, bool toggles = false) : juce::Button(label)
    {
        setClickingTogglesState(toggles);
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
        setWantsKeyboardFocus(false);
    }

    void paintButton(juce::Graphics& g, bool over, bool down) override
    {
        auto r = getLocalBounds().toFloat();
        const bool on = getToggleState();

        g.setColour(down ? col::hairline : (over ? col::well.brighter(0.06f) : col::well));
        g.fillRect(r);
        g.setColour(col::hairline);
        g.drawRect(r, 1.0f);

        if (on)
        {
            g.setColour(col::orange);
            g.fillRect(r.removeFromBottom(2.0f).reduced(1.0f, 0.0f));
        }

        g.setColour(on ? col::ink : col::textDim);
        g.setFont(mono(11.0f, on));
        g.drawText(getButtonText(), getLocalBounds(), juce::Justification::centred, false);
    }
};

// Labelled numeric field. Drag vertically to change it, or click and type a
// value. Enter or focus loss commits, Escape cancels.
class DragBox : public juce::Component
{
public:
    DragBox(juce::RangedAudioParameter& p, juce::String lbl, juce::String unitSuffix, int decimals)
        : param(p), label(std::move(lbl)), unit(std::move(unitSuffix)), dp(decimals),
          attachment(p, [this](float) { repaint(); }, nullptr)
    {
        attachment.sendInitialUpdate();
        setMouseCursor(juce::MouseCursor::UpDownResizeCursor);

        editor.setJustification(juce::Justification::centredRight);
        editor.setFont(mono(12.0f));
        editor.setInputRestrictions(6, "0123456789.");
        editor.setColour(juce::TextEditor::backgroundColourId, col::page);
        editor.setColour(juce::TextEditor::textColourId, col::ink);
        editor.setColour(juce::TextEditor::highlightColourId, col::orange.withAlpha(0.5f));
        editor.setColour(juce::TextEditor::outlineColourId, col::orange);
        editor.setColour(juce::TextEditor::focusedOutlineColourId, col::orange);
        editor.setColour(juce::CaretComponent::caretColourId, col::orange);
        editor.setIndents(6, 0);
        editor.onReturnKey = [this] { commit(); };
        editor.onEscapeKey = [this] { cancel(); };
        editor.onFocusLost = [this] { commit(); };
        addChildComponent(editor);
    }

    void paint(juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour(col::well);
        g.fillRect(r);
        g.setColour(col::hairline);
        g.drawRect(r, 1.0f);

        auto inner = getLocalBounds().reduced(8, 0);
        g.setColour(col::textDim);
        g.setFont(mono(10.0f));
        g.drawText(label, inner, juce::Justification::centredLeft, false);
        if (! editor.isVisible())
        {
            g.setColour(col::text);
            g.setFont(mono(12.0f));
            g.drawText(juce::String(param.convertFrom0to1(param.getValue()), dp) + unit, inner,
                       juce::Justification::centredRight, false);
        }
    }

    void resized() override { editor.setBounds(getLocalBounds().reduced(1)); }

    void mouseDown(const juce::MouseEvent&) override
    {
        attachment.beginGesture();
        startValue = param.getValue();
        dragged = false;
    }

    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (e.getDistanceFromDragStart() < 3 && ! dragged)
            return;
        dragged = true;
        const float scale = e.mods.isShiftDown() ? 1200.0f : 240.0f;
        attachment.setValueAsPartOfGesture(param.convertFrom0to1(
            juce::jlimit(0.0f, 1.0f, startValue - (float) e.getDistanceFromDragStartY() / scale)));
    }

    void mouseUp(const juce::MouseEvent&) override
    {
        attachment.endGesture();
        if (! dragged)
            startEditing();
    }

    void mouseDoubleClick(const juce::MouseEvent& e) override
    {
        if (e.mods.isAltDown())
            attachment.setValueAsCompleteGesture(param.convertFrom0to1(param.getDefaultValue()));
    }

private:
    void startEditing()
    {
        editor.setText(juce::String(param.convertFrom0to1(param.getValue()), dp), false);
        editor.setVisible(true);
        editor.grabKeyboardFocus();
        editor.selectAll();
        repaint();
    }

    void commit()
    {
        if (! editor.isVisible()) return;
        const auto text = editor.getText();
        finish();
        if (text.isNotEmpty())
        {
            const auto range = param.getNormalisableRange();
            attachment.setValueAsCompleteGesture(range.snapToLegalValue(range.convertFrom0to1(
                range.convertTo0to1(text.getFloatValue()))));
        }
    }

    void cancel() { finish(); }

    void finish()
    {
        editor.setVisible(false);
        if (auto* top = getTopLevelComponent()) top->grabKeyboardFocus();
        repaint();
    }

    juce::RangedAudioParameter& param;
    juce::String label, unit;
    int dp;
    float startValue = 0.0f;
    bool dragged = false;
    juce::TextEditor editor;
    juce::ParameterAttachment attachment;
};
}
