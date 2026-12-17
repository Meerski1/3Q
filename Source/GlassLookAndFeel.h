#pragma once
// See-through "glass" styling for 3Q's controls.

#include <juce_gui_extra/juce_gui_extra.h>
#include "UiFonts.h"

namespace anim
{
// Intro timeline (seconds): "Meer!" pops, shrinks away, then the EQ fades in
constexpr float kUiStart = 1.3f;
constexpr float kUsableAt = kUiStart + 1.0f;
constexpr float kIntroLength = kUiStart + 1.6f;

inline float easeInBack (float x)
{
    const float c1 = 1.70158f, c3 = c1 + 1.0f;
    return c3 * x * x * x - c1 * x * x;
}
inline float phase (float t, float start, float duration) { return juce::jlimit (0.0f, 1.0f, (t - start) / duration); }
inline float easeOutCubic (float x)   { const float u = 1.0f - x; return 1.0f - u * u * u; }
inline float easeInCubic (float x)    { return x * x * x; }
inline float easeInOutCubic (float x) { return x < 0.5f ? 4.0f * x * x * x : 1.0f - std::pow (-2.0f * x + 2.0f, 3.0f) * 0.5f; }
inline float easeOutBack (float x)
{
    const float c1 = 1.70158f, c3 = c1 + 1.0f;
    return 1.0f + c3 * std::pow (x - 1.0f, 3.0f) + c1 * std::pow (x - 1.0f, 2.0f);
}
} // namespace anim

// Frosted-glass panel: see-through tinted fill, soft top sheen and a thin bright edge
inline void drawGlass (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour tint, float opacity, float radius = 16.0f)
{
    g.setColour (tint.withAlpha (juce::jlimit (0.0f, 1.0f, opacity)));
    g.fillRoundedRectangle (r, radius);

    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.07f), r.getX(), r.getY(),
                                             juce::Colours::white.withAlpha (0.0f), r.getX(), r.getY() + juce::jmin (90.0f, r.getHeight() * 0.5f), false));
    g.fillRoundedRectangle (r, radius);

    g.setColour (juce::Colours::white.withAlpha (0.16f));
    g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f);
}

class GlassLookAndFeel : public juce::LookAndFeel_V4
{
public:
    GlassLookAndFeel() { setAccent (juce::Colour (0xff8b7bff)); }

    juce::Colour getAccent() const { return accent; }

    void setAccent (juce::Colour a)
    {
        using namespace juce;
        accent = a;
        const auto text = Colours::white;

        setColour (ResizableWindow::backgroundColourId, Colour (0xff0b0e14));
        setColour (Label::textColourId, text);
        setColour (TextButton::buttonColourId, Colours::white.withAlpha (0.08f));
        setColour (TextButton::buttonOnColourId, a.withAlpha (0.8f));
        setColour (TextButton::textColourOffId, text);
        setColour (TextButton::textColourOnId, Colours::white);
        setColour (ComboBox::backgroundColourId, Colours::white.withAlpha (0.06f));
        setColour (ComboBox::outlineColourId, Colours::white.withAlpha (0.15f));
        setColour (ComboBox::textColourId, text);
        setColour (ComboBox::arrowColourId, a);
        setColour (ComboBox::focusedOutlineColourId, a);
        setColour (PopupMenu::backgroundColourId, Colour (0xf20c0a12));
        setColour (PopupMenu::highlightedBackgroundColourId, a.withAlpha (0.45f));
        setColour (PopupMenu::textColourId, text);
        setColour (PopupMenu::highlightedTextColourId, Colours::white);
        setColour (ToggleButton::textColourId, text);
        setColour (ToggleButton::tickColourId, a);
        setColour (ToggleButton::tickDisabledColourId, Colours::white.withAlpha (0.4f));
        setColour (Slider::thumbColourId, a);
        setColour (Slider::trackColourId, a.withAlpha (0.65f));
        setColour (Slider::backgroundColourId, Colours::white.withAlpha (0.1f));
        setColour (Slider::rotarySliderFillColourId, a);
        setColour (Slider::rotarySliderOutlineColourId, Colours::white.withAlpha (0.1f));
        setColour (Slider::textBoxTextColourId, text);
        setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
        setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
        setColour (Slider::textBoxHighlightColourId, a.withAlpha (0.4f));
        setColour (TextEditor::backgroundColourId, Colours::white.withAlpha (0.06f));
        setColour (TextEditor::textColourId, text);
        setColour (TextEditor::outlineColourId, Colours::white.withAlpha (0.15f));
        setColour (TextEditor::focusedOutlineColourId, a);
        setColour (TextEditor::highlightColourId, a.withAlpha (0.4f));
        setColour (CaretComponent::caretColourId, a);
        setColour (ColourSelector::backgroundColourId, Colours::transparentBlack);
        setColour (ColourSelector::labelTextColourId, text);
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider& s) override
    {
        using namespace juce;
        const auto bounds = Rectangle<int> (x, y, w, h).toFloat().reduced (6.0f);
        const float radius = jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const auto c = bounds.getCentre();
        const float lineW = jmax (3.0f, radius * 0.14f);
        const float arcR = radius - lineW * 0.5f;
        const auto fill = s.findColour (Slider::rotarySliderFillColourId);

        Path track;
        track.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
        g.setColour (Colours::white.withAlpha (0.12f));
        g.strokePath (track, PathStrokeType (lineW, PathStrokeType::curved, PathStrokeType::rounded));

        // Gain-style knobs fill from the centre
        float fromAngle = startAngle;
        if (s.getMinimum() < 0.0 && s.getMaximum() > 0.0)
            fromAngle = startAngle + (float) s.valueToProportionOfLength (0.0) * (endAngle - startAngle);
        const float toAngle = startAngle + pos * (endAngle - startAngle);

        if (s.isEnabled() && std::abs (toAngle - fromAngle) > 0.001f)
        {
            Path value;
            value.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, jmin (fromAngle, toAngle), jmax (fromAngle, toAngle), true);
            g.setColour (fill.withAlpha (0.28f));
            g.strokePath (value, PathStrokeType (lineW * 2.6f, PathStrokeType::curved, PathStrokeType::rounded));
            g.setColour (fill);
            g.strokePath (value, PathStrokeType (lineW, PathStrokeType::curved, PathStrokeType::rounded));
        }

        // Clean see-through cap with a bright dot
        const float kr = arcR - lineW * 1.9f;
        g.setColour (Colours::white.withAlpha (0.07f));
        g.fillEllipse (c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f);
        g.setColour (Colours::white.withAlpha (0.18f));
        g.drawEllipse (c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f, 1.0f);

        const auto dot = c.getPointOnCircumference (kr * 0.62f, toAngle);
        const float dr = jmax (2.5f, kr * 0.14f);
        g.setColour (Colours::white);
        g.fillEllipse (dot.x - dr, dot.y - dr, dr * 2.0f, dr * 2.0f);
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool highlighted, bool down) override
    {
        using namespace juce;
        const auto r = b.getLocalBounds().toFloat().reduced (0.5f);
        const float radius = r.getHeight() * 0.5f; // pill
        const bool on = b.getToggleState();
        auto base = b.findColour (on ? TextButton::buttonOnColourId : TextButton::buttonColourId);
        if (down)             base = base.brighter (0.3f).withMultipliedAlpha (1.7f);
        else if (highlighted) base = base.brighter (0.2f).withMultipliedAlpha (1.5f);

        if (on)
        {
            g.setColour (base.withAlpha (0.35f));
            g.fillRoundedRectangle (r.expanded (2.0f), radius + 2.0f);
        }
        g.setColour (base);
        g.fillRoundedRectangle (r, radius);
        g.setColour (Colours::white.withAlpha (on ? 0.45f : 0.18f));
        g.drawRoundedRectangle (r, radius, 1.0f);
    }

    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override
    {
        return ui::font (juce::jmin (15.0f, (float) buttonHeight * 0.58f), true);
    }

    void drawComboBox (juce::Graphics& g, int width, int height, bool, int, int, int, int, juce::ComboBox& box) override
    {
        using namespace juce;
        const auto r = Rectangle<int> (0, 0, width, height).toFloat().reduced (0.5f);
        const float radius = r.getHeight() * 0.5f;
        g.setColour (box.findColour (ComboBox::backgroundColourId));
        g.fillRoundedRectangle (r, radius);
        g.setColour (box.findColour (ComboBox::outlineColourId));
        g.drawRoundedRectangle (r, radius, 1.0f);

        const Rectangle<float> arrow ((float) width - 24.0f, 0.0f, 14.0f, (float) height);
        Path p;
        p.startNewSubPath (arrow.getX() + 3.0f, arrow.getCentreY() - 2.0f);
        p.lineTo (arrow.getCentreX(), arrow.getCentreY() + 3.0f);
        p.lineTo (arrow.getRight() - 3.0f, arrow.getCentreY() - 2.0f);
        g.setColour (box.findColour (ComboBox::arrowColourId).withAlpha (box.isEnabled() ? 1.0f : 0.3f));
        g.strokePath (p, PathStrokeType (2.2f, PathStrokeType::curved, PathStrokeType::rounded));
    }

    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (10, 1, box.getWidth() - 34, box.getHeight() - 2);
        label.setFont (getComboBoxFont (box));
    }

    juce::Font getComboBoxFont (juce::ComboBox& box) override
    {
        return ui::font (juce::jmin (15.0f, (float) box.getHeight() * 0.56f), true);
    }

    juce::Font getPopupMenuFont() override { return ui::font (15.0f); }

    juce::Label* createSliderTextBox (juce::Slider& s) override
    {
        auto* l = juce::LookAndFeel_V4::createSliderTextBox (s);
        l->setFont (ui::font (13.0f, true));
        l->setColour (juce::Label::textColourId, juce::Colours::white);
        return l;
    }

    // Toggles look like little switches
    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool) override
    {
        using namespace juce;
        const auto r = b.getLocalBounds().toFloat();
        const float h = jmin (18.0f, r.getHeight() - 4.0f);
        const auto track = Rectangle<float> (r.getX() + 2.0f, r.getCentreY() - h * 0.5f, h * 1.8f, h);
        const bool on = b.getToggleState();

        g.setColour (on ? accent.withAlpha (b.isEnabled() ? 0.9f : 0.4f) : Colours::white.withAlpha (highlighted ? 0.22f : 0.14f));
        g.fillRoundedRectangle (track, h * 0.5f);
        g.setColour (Colours::white.withAlpha (0.25f));
        g.drawRoundedRectangle (track, h * 0.5f, 1.0f);

        const float kd = h - 4.0f;
        const float kx = on ? track.getRight() - kd - 2.0f : track.getX() + 2.0f;
        g.setColour (Colours::white);
        g.fillEllipse (kx, track.getY() + 2.0f, kd, kd);

        g.setColour (Colours::white.withAlpha (b.isEnabled() ? 1.0f : 0.5f));
        g.setFont (ui::font (jmin (15.0f, r.getHeight() * 0.6f), true));
        g.drawText (b.getButtonText(), r.withTrimmedLeft (track.getWidth() + 10.0f), Justification::centredLeft);
    }

private:
    juce::Colour accent;
};
