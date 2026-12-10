#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>

namespace upic::ui
{
namespace col
{
    inline const juce::Colour chassis   { 0xff060708 };
    inline const juce::Colour page      { 0xff0a0b0d };
    inline const juce::Colour well      { 0xff0d0f11 };
    inline const juce::Colour hairline  { 0xff23262c };
    inline const juce::Colour ink       { 0xfff2f4f8 };
    inline const juce::Colour stroke    { 0xfff3e2a2 };   // drawn arcs: pale warm yellow;
    inline const juce::Colour orange    { 0xffff5500 };
    inline const juce::Colour ghost     { 0xff2c323d };
    inline const juce::Colour phosphor  { 0xff00d285 };
    inline const juce::Colour text      { 0xfff4f5f8 };
    inline const juce::Colour textDim   { 0xffa6aebb };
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

// Dark flat styling for popup menus and text fields; the custom controls draw themselves.
class HardwareLookAndFeel : public juce::LookAndFeel_V4
{
public:
    HardwareLookAndFeel()
    {
        setColour(juce::PopupMenu::backgroundColourId, col::chassis);
        setColour(juce::PopupMenu::textColourId, col::text);
        setColour(juce::PopupMenu::headerTextColourId, col::textDim);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, col::hairline);
        setColour(juce::PopupMenu::highlightedTextColourId, col::ink);
    }

    juce::Font getPopupMenuFont() override { return mono(13.0f); }

    void drawPopupMenuBackground(juce::Graphics& g, int w, int h) override
    {
        g.fillAll(col::chassis);
        g.setColour(col::hairline);
        g.drawRect(0, 0, w, h, 1);
    }
};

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

    // small orange dot in the corner, used to show which page is playing
    void setMarked(bool m) { if (m != marked) { marked = m; repaint(); } }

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

        if (marked)
        {
            g.setColour(col::orange);
            g.fillEllipse(r.getRight() - 7.0f, r.getY() + 3.0f, 4.0f, 4.0f);
        }

        g.setColour(on ? col::ink : col::textDim);
        g.setFont(mono(12.0f, on));
        g.drawText(getButtonText().toLowerCase(), getLocalBounds(), juce::Justification::centred, false);
    }

private:
    bool marked = false;
};

// Small flat rotary: thin ring, one pointer, 270 degree sweep. Drag vertically,
// double-click to reset. The value shows inside the ring while it is in use.
class Knob : public juce::Component
{
public:
    Knob(juce::RangedAudioParameter& p, std::function<juce::String(float)> fmt)
        : param(p), format(std::move(fmt)), attachment(p, [this](float) { repaint(); }, nullptr)
    {
        attachment.sendInitialUpdate();
        setMouseCursor(juce::MouseCursor::UpDownResizeCursor);
    }

    void paint(juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced(3.0f);
        const float d = juce::jmin(r.getWidth(), r.getHeight());
        r = r.withSizeKeepingCentre(d, d);
        const float a0 = juce::MathConstants<float>::pi * 1.25f, a1 = juce::MathConstants<float>::pi * 2.75f;
        const float v = param.getValue();
        const float ang = a0 + (a1 - a0) * v;

        juce::Path track, fill;
        track.addCentredArc(r.getCentreX(), r.getCentreY(), d * 0.5f, d * 0.5f, 0.0f, a0, a1, true);
        fill.addCentredArc(r.getCentreX(), r.getCentreY(), d * 0.5f, d * 0.5f, 0.0f, a0, ang, true);
        g.setColour(col::hairline);
        g.strokePath(track, juce::PathStrokeType(2.0f));
        g.setColour(col::ink);
        g.strokePath(fill, juce::PathStrokeType(2.0f));

        const bool showValue = isMouseOverOrDragging();
        if (showValue)
        {
            g.setColour(col::text);
            g.setFont(mono(9.5f));
            g.drawText(format(param.convertFrom0to1(v)), r.toNearestInt(), juce::Justification::centred, false);
        }
        else
        {
            const auto c = r.getCentre();
            // addCentredArc measures angles clockwise from 12 o'clock, so the pointer must too
            const float s = std::sin(ang), co = std::cos(ang);
            g.setColour(col::orange);
            g.drawLine(c.x + s * d * 0.14f, c.y - co * d * 0.14f, c.x + s * d * 0.4f, c.y - co * d * 0.4f, 2.0f);
        }
    }

    void mouseEnter(const juce::MouseEvent&) override { repaint(); }
    void mouseExit(const juce::MouseEvent&) override { repaint(); }
    void mouseDown(const juce::MouseEvent&) override { attachment.beginGesture(); start = param.getValue(); }
    void mouseDrag(const juce::MouseEvent& e) override
    {
        const float scale = e.mods.isShiftDown() ? 800.0f : 160.0f;
        attachment.setValueAsPartOfGesture(param.convertFrom0to1(
            juce::jlimit(0.0f, 1.0f, start - (float) e.getDistanceFromDragStartY() / scale)));
    }
    void mouseUp(const juce::MouseEvent&) override { attachment.endGesture(); repaint(); }
    void mouseDoubleClick(const juce::MouseEvent&) override
    {
        attachment.setValueAsCompleteGesture(param.convertFrom0to1(param.getDefaultValue()));
    }

private:
    juce::RangedAudioParameter& param;
    std::function<juce::String(float)> format;
    float start = 0.0f;
    juce::ParameterAttachment attachment;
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
        g.setFont(mono(11.0f));
        g.drawText(label.toLowerCase(), inner, juce::Justification::centredLeft, false);
        if (! editor.isVisible())
        {
            g.setColour(col::text);
            g.setFont(mono(13.0f));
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
