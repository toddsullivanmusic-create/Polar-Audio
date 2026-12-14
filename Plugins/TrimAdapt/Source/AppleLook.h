#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

// TRIMADAPT's interface follows Apple's Human Interface Guidelines: system grouped backgrounds, inset
// cards, San Francisco type (the macOS system font; Inter elsewhere), system colours, capsule buttons,
// segmented controls, popup buttons, thin sliders and switches — in light and dark appearance.
namespace trimadapt::ui
{
struct Theme
{
    bool dark = false;
    juce::Colour bg, card, label, label2, label3, separator, fill, fill2, blue, green, orange, red, thumb;

    static Theme light()
    {
        Theme t; t.dark = false;
        t.bg = juce::Colour (0xfff2f2f7); t.card = juce::Colours::white;
        t.label = juce::Colour (0xff1d1d1f); t.label2 = juce::Colour (0x993c3c43); t.label3 = juce::Colour (0x4d3c3c43);
        t.separator = juce::Colour (0x2e3c3c43); t.fill = juce::Colour (0x1f787880); t.fill2 = juce::Colour (0x14787880);
        t.blue = juce::Colour (0xff007aff); t.green = juce::Colour (0xff34c759); t.orange = juce::Colour (0xffff9500); t.red = juce::Colour (0xffff3b30);
        t.thumb = juce::Colours::white;
        return t;
    }
    static Theme darkTheme()
    {
        Theme t; t.dark = true;
        t.bg = juce::Colour (0xff1c1c1e); t.card = juce::Colour (0xff2c2c2e);
        t.label = juce::Colours::white; t.label2 = juce::Colour (0x99ebebf5); t.label3 = juce::Colour (0x4debebf5);
        t.separator = juce::Colour (0x99545458); t.fill = juce::Colour (0x3d787880); t.fill2 = juce::Colour (0x29787880);
        t.blue = juce::Colour (0xff0a84ff); t.green = juce::Colour (0xff30d158); t.orange = juce::Colour (0xffff9f0a); t.red = juce::Colour (0xffff453a);
        t.thumb = juce::Colour (0xffe5e5ea);
        return t;
    }
};

enum class Weight { Regular, Medium, Semibold, Bold };
inline juce::Font font (float size, Weight w = Weight::Regular)
{
    static const char* styles[] = { "Regular", "Medium", "Semibold", "Bold" };
   #if JUCE_MAC
    return juce::Font (juce::FontOptions (".AppleSystemUIFont", styles[(int) w], size));
   #else
    static const char* inter[] = { "Regular", "Medium", "SemiBold", "Bold" };
    juce::ignoreUnused (styles);
    return juce::Font (juce::FontOptions ("Inter", inter[(int) w], size));
   #endif
}

// card with Apple's soft elevation (light) or hairline edge (dark)
inline void card (juce::Graphics& g, const Theme& t, juce::Rectangle<float> r, float radius = 12.0f)
{
    juce::Path p; p.addRoundedRectangle (r, radius);
    if (! t.dark)
    {
        juce::DropShadow (juce::Colours::black.withAlpha (0.05f), 12, { 0, 2 }).drawForPath (g, p);
        juce::DropShadow (juce::Colours::black.withAlpha (0.04f), 2, { 0, 1 }).drawForPath (g, p);
    }
    g.setColour (t.card); g.fillPath (p);
    if (t.dark) { g.setColour (juce::Colours::white.withAlpha (0.05f)); g.strokePath (p, juce::PathStrokeType (1.0f)); }
}

inline void pill (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c, const juce::String& text, bool darkMode)
{
    g.setColour (c.withAlpha (darkMode ? 0.22f : 0.14f)); g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    g.setColour (c); g.setFont (font (11.5f, Weight::Semibold));
    g.drawText (text, r, juce::Justification::centred);
}

// SF-Symbols-style glyphs drawn as vectors
inline void symbolCheck (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
{
    g.setColour (c); g.fillEllipse (r);
    juce::Path p; p.startNewSubPath (r.getX() + r.getWidth() * 0.28f, r.getCentreY());
    p.lineTo (r.getX() + r.getWidth() * 0.44f, r.getY() + r.getHeight() * 0.66f); p.lineTo (r.getX() + r.getWidth() * 0.73f, r.getY() + r.getHeight() * 0.34f);
    g.setColour (juce::Colours::white); g.strokePath (p, juce::PathStrokeType (r.getWidth() * 0.11f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}
inline void symbolWarning (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
{
    juce::Path tri; tri.addTriangle (r.getCentreX(), r.getY(), r.getRight(), r.getBottom(), r.getX(), r.getBottom());
    g.setColour (c); g.fillPath (tri);
    g.setColour (juce::Colours::white);
    g.fillRoundedRectangle (r.getCentreX() - r.getWidth() * 0.05f, r.getY() + r.getHeight() * 0.32f, r.getWidth() * 0.1f, r.getHeight() * 0.36f, 1.0f);
    g.fillEllipse (r.getCentreX() - r.getWidth() * 0.06f, r.getY() + r.getHeight() * 0.76f, r.getWidth() * 0.12f, r.getWidth() * 0.12f);
}
inline void symbolInfo (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
{
    g.setColour (c); g.fillEllipse (r);
    g.setColour (juce::Colours::white);
    g.fillRoundedRectangle (r.getCentreX() - r.getWidth() * 0.06f, r.getY() + r.getHeight() * 0.42f, r.getWidth() * 0.12f, r.getHeight() * 0.36f, 1.0f);
    g.fillEllipse (r.getCentreX() - r.getWidth() * 0.07f, r.getY() + r.getHeight() * 0.2f, r.getWidth() * 0.14f, r.getWidth() * 0.14f);
}


// ------------------------------------------------------------------------------------------------
// Line icons in the spirit of SF Symbols (drawn as vectors, sized to a square)
// ------------------------------------------------------------------------------------------------
namespace icons
{
inline juce::PathStrokeType stroke (float w) { return juce::PathStrokeType (w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded); }
inline void gauge (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
{
    const auto ctr = juce::Point<float> (r.getCentreX(), r.getY() + r.getHeight() * 0.62f); const float R = r.getWidth() * 0.46f;
    juce::Path a; a.addCentredArc (ctr.x, ctr.y, R, R, 0, -2.2f, 2.2f, true);
    g.setColour (c); g.strokePath (a, stroke (r.getWidth() * 0.1f));
    g.drawLine ({ ctr, ctr.getPointOnCircumference (R * 0.7f, 0.7f) }, r.getWidth() * 0.1f);
    g.fillEllipse (ctr.x - r.getWidth() * 0.08f, ctr.y - r.getWidth() * 0.08f, r.getWidth() * 0.16f, r.getWidth() * 0.16f);
}
inline void list (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
{
    g.setColour (c);
    for (int i = 0; i < 3; ++i)
    {
        const float y = r.getY() + r.getHeight() * (0.22f + 0.28f * (float) i);
        g.fillEllipse (r.getX() + r.getWidth() * 0.04f, y - r.getWidth() * 0.07f, r.getWidth() * 0.14f, r.getWidth() * 0.14f);
        g.drawLine (r.getX() + r.getWidth() * 0.32f, y, r.getRight() - r.getWidth() * 0.04f, y, r.getWidth() * 0.1f);
    }
}
inline void sliders (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
{
    g.setColour (c);
    const float k[3] = { 0.3f, 0.7f, 0.45f };
    for (int i = 0; i < 3; ++i)
    {
        const float y = r.getY() + r.getHeight() * (0.2f + 0.3f * (float) i);
        g.drawLine (r.getX(), y, r.getRight(), y, r.getWidth() * 0.08f);
        const float x = r.getX() + r.getWidth() * k[i];
        g.fillEllipse (x - r.getWidth() * 0.12f, y - r.getWidth() * 0.12f, r.getWidth() * 0.24f, r.getWidth() * 0.24f);
    }
}
inline void wave (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
{
    const float h[7] = { 0.3f, 0.6f, 1.0f, 0.75f, 0.45f, 0.8f, 0.35f };
    g.setColour (c);
    for (int i = 0; i < 7; ++i)
    {
        const float x = r.getX() + r.getWidth() * (0.08f + 0.14f * (float) i), hh = r.getHeight() * 0.8f * h[i];
        g.drawLine (x, r.getCentreY() - hh * 0.5f, x, r.getCentreY() + hh * 0.5f, r.getWidth() * 0.09f);
    }
}
inline void target (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
{
    g.setColour (c);
    for (float k : { 0.46f, 0.28f }) g.drawEllipse (r.withSizeKeepingCentre (r.getWidth() * k * 2, r.getHeight() * k * 2), r.getWidth() * 0.09f);
    g.fillEllipse (r.withSizeKeepingCentre (r.getWidth() * 0.18f, r.getHeight() * 0.18f));
}
inline void bolt (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
{
    juce::Path p;
    p.startNewSubPath (r.getX() + r.getWidth() * 0.58f, r.getY());
    p.lineTo (r.getX() + r.getWidth() * 0.18f, r.getY() + r.getHeight() * 0.58f); p.lineTo (r.getX() + r.getWidth() * 0.48f, r.getY() + r.getHeight() * 0.58f);
    p.lineTo (r.getX() + r.getWidth() * 0.40f, r.getBottom()); p.lineTo (r.getX() + r.getWidth() * 0.82f, r.getY() + r.getHeight() * 0.40f);
    p.lineTo (r.getX() + r.getWidth() * 0.52f, r.getY() + r.getHeight() * 0.40f); p.closeSubPath();
    g.setColour (c); g.fillPath (p);
}
inline void lock (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c, bool closed = true)
{
    juce::Path sh;
    const float cx = r.getCentreX(), w = r.getWidth();
    sh.addCentredArc (closed ? cx : cx + w * 0.22f, r.getY() + r.getHeight() * 0.38f, w * 0.24f, w * 0.26f, 0, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, true);
    g.setColour (c); g.strokePath (sh, stroke (w * 0.1f));
    g.fillRoundedRectangle (r.getX() + w * 0.14f, r.getY() + r.getHeight() * 0.44f, w * 0.72f, r.getHeight() * 0.52f, w * 0.1f);
}
inline void doc (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
{
    juce::Path p; p.addRoundedRectangle (r.getX() + r.getWidth() * 0.16f, r.getY(), r.getWidth() * 0.68f, r.getHeight(), r.getWidth() * 0.1f);
    g.setColour (c); g.strokePath (p, stroke (r.getWidth() * 0.09f));
    for (int i = 0; i < 3; ++i) g.drawLine (r.getX() + r.getWidth() * 0.32f, r.getY() + r.getHeight() * (0.3f + 0.2f * (float) i), r.getRight() - r.getWidth() * 0.32f, r.getY() + r.getHeight() * (0.3f + 0.2f * (float) i), r.getWidth() * 0.08f);
}
inline void sun (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
{
    g.setColour (c); g.fillEllipse (r.withSizeKeepingCentre (r.getWidth() * 0.44f, r.getHeight() * 0.44f));
    const auto ctr = r.getCentre();
    for (int i = 0; i < 8; ++i) { const float a = juce::MathConstants<float>::twoPi * (float) i / 8.0f; g.drawLine ({ ctr.getPointOnCircumference (r.getWidth() * 0.34f, a), ctr.getPointOnCircumference (r.getWidth() * 0.48f, a) }, r.getWidth() * 0.08f); }
}
} // namespace icons

// ------------------------------------------------------------------------------------------------
class AppleLook : public juce::LookAndFeel_V4
{
public:
    AppleLook() { setTheme (Theme::light()); }
    Theme theme;

    void setTheme (const Theme& t)
    {
        theme = t;
        setColour (juce::PopupMenu::backgroundColourId, t.dark ? juce::Colour (0xff323234) : juce::Colour (0xfff6f6f6));
        setColour (juce::PopupMenu::textColourId, t.label);
        setColour (juce::PopupMenu::headerTextColourId, t.label2);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, t.blue);
        setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
        setColour (juce::ComboBox::textColourId, t.label);
        setColour (juce::Label::textColourId, t.label);
        setColour (juce::TextEditor::textColourId, t.label);
        setColour (juce::TextEditor::backgroundColourId, t.card);
        setColour (juce::TextEditor::highlightColourId, t.blue.withAlpha (0.3f));
        setColour (juce::TextEditor::focusedOutlineColourId, t.blue);
        setColour (juce::TextEditor::outlineColourId, t.separator);
        setColour (juce::CaretComponent::caretColourId, t.blue);
        setColour (juce::Label::backgroundWhenEditingColourId, t.card);
        setColour (juce::Label::textWhenEditingColourId, t.label);
        setColour (juce::Label::outlineWhenEditingColourId, t.blue);
        setColour (juce::ScrollBar::thumbColourId, t.label3);
        setColour (juce::TooltipWindow::backgroundColourId, t.dark ? juce::Colour (0xff3a3a3c) : juce::Colours::white);
        setColour (juce::TooltipWindow::textColourId, t.label);
        setColour (juce::TooltipWindow::outlineColourId, t.separator);
    }

    // Buttons: property "style" = "primary" (filled accent), "destructive", or default (gray fill)
    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) override
    {
        const auto style = b.getProperties()["style"].toString();
        auto r = b.getLocalBounds().toFloat().reduced (0.5f);
        const float rad = b.getProperties().contains ("capsule") ? r.getHeight() * 0.5f : 8.0f;
        juce::Colour c;
        if (style == "primary") c = theme.blue;
        else if (style == "destructive") c = theme.red.withAlpha (theme.dark ? 0.22f : 0.12f);
        else c = b.getToggleState() ? theme.blue.withAlpha (theme.dark ? 0.3f : 0.15f) : theme.fill;
        if (! b.isEnabled()) c = c.withMultipliedAlpha (0.5f);
        if (down) c = style == "primary" ? c.darker (0.15f) : c.withMultipliedAlpha (1.6f);
        else if (over) c = style == "primary" ? c.brighter (0.08f) : c.withMultipliedAlpha (1.3f);
        g.setColour (c); g.fillRoundedRectangle (r, rad);
    }
    juce::Font getTextButtonFont (juce::TextButton& b, int) override { return font (b.getProperties().contains ("large") ? 15.0f : 13.0f, Weight::Semibold); }
    void drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool) override
    {
        const auto style = b.getProperties()["style"].toString();
        juce::Colour c = style == "primary" ? juce::Colours::white : style == "destructive" ? theme.red : (b.getToggleState() ? theme.blue : theme.label);
        if (! b.isEnabled()) c = c.withMultipliedAlpha (0.4f);
        g.setColour (c); g.setFont (getTextButtonFont (b, b.getHeight()));
        g.drawText (b.getButtonText(), b.getLocalBounds(), juce::Justification::centred);
    }

    // macOS popup button: value on the left, up/down chevrons in an accent square on the right
    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box) override
    {
        auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
        g.setColour (box.isMouseOver() ? theme.fill.withMultipliedAlpha (1.3f) : theme.fill); g.fillRoundedRectangle (r, 7.0f);
        auto chip = juce::Rectangle<float> (r.getRight() - h + 4.0f, r.getY() + 4.0f, (float) h - 8.0f, (float) h - 8.0f);
        g.setColour (theme.blue); g.fillRoundedRectangle (chip, 5.0f);
        g.setColour (juce::Colours::white);
        const float cx = chip.getCentreX(), cy = chip.getCentreY(), s = chip.getHeight() * 0.16f;
        juce::Path up, dn;
        up.startNewSubPath (cx - s, cy - s * 0.5f); up.lineTo (cx, cy - s * 1.5f); up.lineTo (cx + s, cy - s * 0.5f);
        dn.startNewSubPath (cx - s, cy + s * 0.5f); dn.lineTo (cx, cy + s * 1.5f); dn.lineTo (cx + s, cy + s * 0.5f);
        g.strokePath (up, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.strokePath (dn, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    juce::Font getComboBoxFont (juce::ComboBox&) override { return font (13.5f, Weight::Medium); }
    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (8, 0, box.getWidth() - box.getHeight() - 8, box.getHeight());
        label.setFont (getComboBoxFont (box));
        label.setColour (juce::Label::textColourId, theme.label);
    }

    void drawPopupMenuBackground (juce::Graphics& g, int w, int h) override
    {
        g.fillAll (findColour (juce::PopupMenu::backgroundColourId));
        g.setColour (theme.separator); g.drawRect (0, 0, w, h, 1);
    }
    juce::Font getPopupMenuFont() override { return font (14.0f); }
    void drawPopupMenuSectionHeader (juce::Graphics& g, const juce::Rectangle<int>& area, const juce::String& name) override
    {
        g.setColour (theme.label2); g.setFont (font (11.5f, Weight::Semibold));
        g.drawText (name.toUpperCase(), area.reduced (12, 0), juce::Justification::bottomLeft);
    }

    // Apple slider: hairline track, accent fill, white thumb with a soft shadow
    void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle, juce::Slider& s) override
    {
        auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
        auto track = b.withSizeKeepingCentre (b.getWidth(), 4.0f);
        g.setColour (theme.fill.withMultipliedAlpha (1.6f)); g.fillRoundedRectangle (track, 2.0f);
        const bool bipolar = s.getMinimum() < 0 && s.getMaximum() > 0;
        const float zero = bipolar ? (float) x + (float) w * (float) ((0 - s.getMinimum()) / (s.getMaximum() - s.getMinimum())) : (float) x;
        g.setColour (theme.blue); g.fillRoundedRectangle (juce::Rectangle<float> (juce::jmin (zero, pos), track.getY(), std::abs (pos - zero), 4.0f), 2.0f);
        if (bipolar) { g.setColour (theme.label3); g.fillRect (zero - 0.5f, track.getY() - 4.0f, 1.0f, 12.0f); }
        juce::Path knob; knob.addEllipse (pos - 11.0f, b.getCentreY() - 11.0f, 22.0f, 22.0f);
        juce::DropShadow (juce::Colours::black.withAlpha (theme.dark ? 0.5f : 0.22f), 5, { 0, 2 }).drawForPath (g, knob);
        g.setColour (theme.thumb); g.fillPath (knob);
        g.setColour (juce::Colours::black.withAlpha (0.06f)); g.strokePath (knob, juce::PathStrokeType (0.5f));
    }

    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool, bool) override
    {
        auto r = b.getLocalBounds().toFloat();
        auto sw = juce::Rectangle<float> (r.getRight() - 42.0f, r.getCentreY() - 12.5f, 42.0f, 25.0f);
        const bool on = b.getToggleState();
        g.setColour (on ? theme.green : theme.fill.withMultipliedAlpha (1.8f)); g.fillRoundedRectangle (sw, 12.5f);
        juce::Path k; k.addEllipse (on ? sw.getRight() - 23.0f : sw.getX() + 2.0f, sw.getY() + 2.0f, 21.0f, 21.0f);
        juce::DropShadow (juce::Colours::black.withAlpha (0.25f), 4, { 0, 2 }).drawForPath (g, k);
        g.setColour (juce::Colours::white); g.fillPath (k);
        g.setColour (theme.label); g.setFont (font (14.0f, Weight::Medium));
        g.drawText (b.getButtonText(), r.withTrimmedRight (52.0f), juce::Justification::centredLeft);
    }

    void drawScrollbar (juce::Graphics& g, juce::ScrollBar&, int x, int y, int w, int h, bool vertical, int thumbStart, int thumbSize, bool over, bool) override
    {
        auto t = vertical ? juce::Rectangle<float> ((float) x + (float) w * 0.5f - 3.0f, (float) thumbStart, 6.0f, (float) thumbSize)
                          : juce::Rectangle<float> ((float) thumbStart, (float) y + (float) h * 0.5f - 3.0f, (float) thumbSize, 6.0f);
        g.setColour (theme.label3.withMultipliedAlpha (over ? 1.6f : 1.0f)); g.fillRoundedRectangle (t, 3.0f);
    }
    int getDefaultScrollbarWidth() override { return 12; }

    juce::Font getLabelFont (juce::Label& l) override { return l.getFont(); }
    void fillTextEditorBackground (juce::Graphics& g, int w, int h, juce::TextEditor&) override
    {
        g.setColour (theme.card); g.fillRoundedRectangle (0, 0, (float) w, (float) h, 6.0f);
    }
    void drawTextEditorOutline (juce::Graphics& g, int w, int h, juce::TextEditor& te) override
    {
        g.setColour (te.hasKeyboardFocus (true) ? theme.blue : theme.separator);
        g.drawRoundedRectangle (1, 1, (float) w - 2, (float) h - 2, 6.0f, te.hasKeyboardFocus (true) ? 2.5f : 1.0f);
    }
};

inline const Theme& theme (const juce::Component& c)
{
    if (auto* l = dynamic_cast<AppleLook*> (&c.getLookAndFeel())) return l->theme;
    static Theme fallback = Theme::light(); return fallback;
}

// ------------------------------------------------------------------------------------------------
// Segmented control (NSSegmentedControl / UISegmentedControl)
// ------------------------------------------------------------------------------------------------
class Segmented : public juce::Component, public juce::SettableTooltipClient
{
public:
    std::function<void (int)> onChange;
    explicit Segmented (juce::StringArray labels) : items (std::move (labels)) {}
    void setSelected (int i, bool notify = false) { if (i != selected) { selected = i; repaint(); if (notify && onChange) onChange (i); } }
    int getSelected() const { return selected; }

    void paint (juce::Graphics& g) override
    {
        const auto& t = theme (*this);
        auto r = getLocalBounds().toFloat();
        g.setColour (t.fill); g.fillRoundedRectangle (r, 8.0f);
        const float w = r.getWidth() / (float) items.size();
        for (int i = 0; i < items.size(); ++i)
        {
            auto seg = juce::Rectangle<float> (r.getX() + w * (float) i, r.getY(), w, r.getHeight());
            if (i == selected)
            {
                auto s = seg.reduced (2.0f);
                juce::Path p; p.addRoundedRectangle (s, 6.5f);
                juce::DropShadow (juce::Colours::black.withAlpha (t.dark ? 0.35f : 0.12f), 4, { 0, 1 }).drawForPath (g, p);
                g.setColour (t.dark ? juce::Colour (0xff636366) : juce::Colours::white); g.fillPath (p);
            }
            else if (i > 0 && i - 1 != selected)
            {
                g.setColour (t.separator); g.fillRect (seg.getX() - 0.5f, seg.getY() + 7.0f, 1.0f, seg.getHeight() - 14.0f);
            }
            g.setColour (t.label); g.setFont (font (13.0f, i == selected ? Weight::Semibold : Weight::Medium));
            g.drawText (items[i], seg, juce::Justification::centred);
        }
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const int i = juce::jlimit (0, items.size() - 1, (int) (e.position.x / ((float) getWidth() / (float) items.size())));
        setSelected (i, true);
    }
private:
    juce::StringArray items; int selected = 0;
};
} // namespace trimadapt::ui
