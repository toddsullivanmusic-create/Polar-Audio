#include "PluginEditor.h"

using namespace trimadapt;
using namespace trimadapt::ui;
static constexpr int kW = 1240, kH = 780, kSide = 240;
static const juce::Rectangle<int> kContent { 268, 24, 944, 732 };

static float textWidth (const juce::Font& f, const juce::String& s) { return juce::GlyphArrangement::getStringWidth (f, s); }
static void hairline (juce::Graphics& g, const Theme& t, float x0, float x1, float y) { g.setColour (t.separator); g.fillRect (x0, y, x1 - x0, 1.0f); }
static void caps (juce::Graphics& g, const Theme& t, const juce::String& s, juce::Rectangle<float> r)
{
    g.setColour (t.label2); g.setFont (font (11.5f, Weight::Semibold));
    g.drawText (s.toUpperCase(), r, juce::Justification::bottomLeft);
}
static void iconBadge (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c, std::function<void (juce::Graphics&, juce::Rectangle<float>, juce::Colour)> icon)
{
    g.setColour (c); g.fillRoundedRectangle (r, r.getWidth() * 0.28f);
    icon (g, r.reduced (r.getWidth() * 0.24f), juce::Colours::white);
}
static void appIcon (juce::Graphics& g, juce::Rectangle<float> ic)
{
    juce::Path sq; sq.addRoundedRectangle (ic, ic.getWidth() * 0.24f);
    juce::DropShadow (juce::Colours::black.withAlpha (0.2f), 5, { 0, 2 }).drawForPath (g, sq);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff64d2ff), ic.getX(), ic.getY(), juce::Colour (0xff0a5cd8), ic.getRight(), ic.getBottom(), false));
    g.fillPath (sq);
    g.setColour (juce::Colours::white.withAlpha (0.18f)); g.fillRoundedRectangle (ic.withHeight (ic.getHeight() * 0.5f).reduced (2, 2), ic.getWidth() * 0.2f);
    // a trim arc with a needle settling into a target notch
    const auto c = juce::Point<float> (ic.getCentreX(), ic.getY() + ic.getHeight() * 0.64f); const float R = ic.getWidth() * 0.3f;
    juce::Path a; a.addCentredArc (c.x, c.y, R, R, 0, -2.1f, 2.1f, true);
    g.setColour (juce::Colours::white); g.strokePath (a, icons::stroke (ic.getWidth() * 0.075f));
    g.setColour (juce::Colour (0xff30d158)); g.fillEllipse (c.getPointOnCircumference (R, 0.35f).x - ic.getWidth() * 0.07f, c.getPointOnCircumference (R, 0.35f).y - ic.getWidth() * 0.07f, ic.getWidth() * 0.14f, ic.getWidth() * 0.14f);
    g.setColour (juce::Colours::white); g.drawLine ({ c, c.getPointOnCircumference (R * 0.8f, 0.35f) }, ic.getWidth() * 0.07f);
    g.fillEllipse (c.x - ic.getWidth() * 0.06f, c.y - ic.getWidth() * 0.06f, ic.getWidth() * 0.12f, ic.getWidth() * 0.12f);
}

// ------------------------------------------------------------------------------------------------
void trimadapt::ui::NumberField::paint (juce::Graphics& g)
{
    const auto& t = theme (*this);
    auto b = getLocalBounds().toFloat().reduced (0, 5);
    g.setColour (isMouseOverOrDragging() ? t.fill.withMultipliedAlpha (1.5f) : t.fill2); g.fillRoundedRectangle (b, 7.0f);
    auto text = b.reduced (12, 0);
    g.setColour (t.label2); g.setFont (font (12.0f));
    g.drawText (suffix, text, juce::Justification::centredRight);
    g.setColour (t.label); g.setFont (font (14.5f, Weight::Medium));
    const float sw = suffix.isEmpty() ? 0.0f : textWidth (font (12.0f), suffix) + 6.0f;
    g.drawText (st < 1.0f ? minus (value, 1) : minus (value, 0), text.withTrimmedRight (sw), juce::Justification::centredRight);
}

void trimadapt::ui::drawWindowBar (juce::Graphics& g, const Theme& t, juce::Rectangle<float> r, float lo, float hi, float target, float tol,
                                   float measured, bool measuredValid, float live, float result)
{
    auto xOf = [&] (float v) { return r.getX() + r.getWidth() * juce::jlimit (0.0f, 1.0f, (v - lo) / (hi - lo)); };
    const float rad = r.getHeight() * 0.5f;
    g.setColour (t.fill); g.fillRoundedRectangle (r, rad);
    if (live > lo) { g.setColour (t.blue.withAlpha (0.45f)); g.fillRoundedRectangle (r.withRight (juce::jmax (r.getX() + r.getHeight(), xOf (live))), rad); }
    const float wx0 = xOf (target - tol), wx1 = xOf (target + tol);
    g.setColour (t.green.withAlpha (t.dark ? 0.4f : 0.3f)); g.fillRoundedRectangle (juce::Rectangle<float> (wx0, r.getY(), wx1 - wx0, r.getHeight()), juce::jmin (rad, (wx1 - wx0) * 0.5f));
    g.setColour (t.green); g.fillRoundedRectangle (xOf (target) - 1.0f, r.getY() - 2.0f, 2.0f, r.getHeight() + 4.0f, 1.0f);
    if (measuredValid)
    {
        const float d = 10.0f;
        g.setColour (juce::Colours::white); g.fillEllipse (xOf (measured) - d * 0.5f, r.getCentreY() - d * 0.5f, d, d);
        g.setColour (t.orange); g.fillEllipse (xOf (measured) - d * 0.5f + 2.0f, r.getCentreY() - d * 0.5f + 2.0f, d - 4.0f, d - 4.0f);
        juce::ignoreUnused (result);
    }
}

void trimadapt::ui::drawRing (juce::Graphics& g, const Theme& t, juce::Point<float> c, float R, float w, float lo, float hi, float target, float tol,
                              float measured, bool valid, float live, float result, float progress)
{
    const float a0 = -juce::MathConstants<float>::pi * 0.75f, a1 = juce::MathConstants<float>::pi * 0.75f;
    auto ang = [&] (float v) { return a0 + (a1 - a0) * juce::jlimit (0.0f, 1.0f, (v - lo) / (hi - lo)); };
    auto arc = [&] (float r, float from, float to, float width, juce::Colour col)
    {
        if (to - from < 0.001f) return;
        juce::Path p; p.addCentredArc (c.x, c.y, r, r, 0, from, to, true);
        g.setColour (col); g.strokePath (p, icons::stroke (width));
    };
    arc (R, a0, a1, w, t.fill);
    // the window
    arc (R, ang (target - tol), ang (target + tol), w, t.green.withAlpha (t.dark ? 0.55f : 0.45f));
    // live input on an inner track
    arc (R - w - 6.0f, a0, a1, 5.0f, t.fill2);
    if (live > lo) arc (R - w - 6.0f, a0, ang (live), 5.0f, t.blue);
    // scale ticks
    for (float v = std::ceil (lo / 6.0f) * 6.0f; v <= hi + 0.01f; v += 6.0f)
    {
        const float a = ang (v);
        g.setColour (t.label3); g.drawLine ({ c.getPointOnCircumference (R + w * 0.5f + 4.0f, a), c.getPointOnCircumference (R + w * 0.5f + 9.0f, a) }, 1.2f);
    }
    // target notch
    g.setColour (t.green);
    g.drawLine ({ c.getPointOnCircumference (R - w * 0.5f - 3.0f, ang (target)), c.getPointOnCircumference (R + w * 0.5f + 3.0f, ang (target)) }, 3.0f);
    // learning progress: a thin full-circle ring that fills clockwise
    if (progress > 0.0f && progress < 1.0f)
    {
        arc (R + w * 0.5f + 16.0f, 0.0f, juce::MathConstants<float>::twoPi, 3.0f, t.blue.withAlpha (0.15f));
        arc (R + w * 0.5f + 16.0f, 0.0f, juce::MathConstants<float>::twoPi * progress, 3.0f, t.blue);
    }
    if (valid)
    {
        auto dot = [&] (float v, juce::Colour fillC, float d)
        {
            const auto p = c.getPointOnCircumference (R, ang (v));
            juce::Path e; e.addEllipse (p.x - d * 0.5f, p.y - d * 0.5f, d, d);
            juce::DropShadow (juce::Colours::black.withAlpha (0.3f), 4, { 0, 1 }).drawForPath (g, e);
            g.setColour (juce::Colours::white); g.fillPath (e);
            g.setColour (fillC); g.fillEllipse (p.x - d * 0.5f + 3.0f, p.y - d * 0.5f + 3.0f, d - 6.0f, d - 6.0f);
        };
        if (std::abs (ang (result) - ang (measured)) > 0.02f) dot (result, t.label, w + 2.0f);
        dot (measured, t.orange, w + 6.0f);
    }
    g.setColour (t.label3); g.setFont (font (11.0f, Weight::Medium));
    g.drawText (minus (lo, 0), juce::Rectangle<float> (40, 14).withCentre (c.getPointOnCircumference (R + 4.0f, a0 - 0.22f)), juce::Justification::centred);
    g.drawText (minus (hi, 0), juce::Rectangle<float> (40, 14).withCentre (c.getPointOnCircumference (R + 4.0f, a1 + 0.22f)), juce::Justification::centred);
}

namespace trimadapt::ui
{
static void tile (juce::Graphics& g, const Theme& t, juce::Rectangle<float> r, juce::Colour iconCol,
                  std::function<void (juce::Graphics&, juce::Rectangle<float>, juce::Colour)> icon,
                  const juce::String& label, const juce::String& value, const juce::String& unit, const juce::String& foot, juce::Colour valueCol, juce::Colour footCol)
{
    card (g, t, r, 14.0f);
    auto in = r.reduced (18, 16);
    iconBadge (g, in.removeFromTop (28).withWidth (28), iconCol, icon);
    g.setColour (t.label2); g.setFont (font (13.0f, Weight::Semibold));
    g.drawText (label, juce::Rectangle<float> (in.getX() + 38, r.getY() + 16, 200, 28), juce::Justification::centredLeft);
    in.removeFromTop (6);
    const auto vf = font (34.0f, Weight::Regular);
    g.setColour (valueCol); g.setFont (vf);
    auto vr = in.removeFromTop (42);
    g.drawText (value, vr, juce::Justification::centredLeft);
    g.setColour (t.label2); g.setFont (font (15.0f, Weight::Medium));
    g.drawText (unit, vr.withTrimmedLeft (textWidth (vf, value) + 6.0f), juce::Justification::centredLeft);
    g.setColour (footCol); g.setFont (font (12.5f));
    g.drawText (foot, in.removeFromTop (20), juce::Justification::centredLeft);
}

// ================================================================================================
// Sidebar
// ================================================================================================
class Sidebar : public juce::Component
{
public:
    explicit Sidebar (TrimAdaptEditor& e) : ed (e)
    {
        autoLearn.setButtonText ("Auto-Learn");
        autoLearn.setTooltip ("Arm every input: each one learns the moment its source starts playing");
        autoLearn.onClick = [this] { ed.proc.session->armAll (autoLearn.getToggleState()); };
        lockTrims.setButtonText ("Lock Trims");
        lockTrims.setTooltip ("Freeze every trim for the service: no learning, riding or template changes can move a gain");
        lockTrims.onClick = [this] { ed.proc.session->setLocked (lockTrims.getToggleState()); };
        addAndMakeVisible (autoLearn); addAndMakeVisible (lockTrims);
        appearance.onChange = [this] (int i) { ed.setAppearance (i); };
        addAndMakeVisible (appearance);
    }

    void refresh()
    {
        autoLearn.setToggleState (ed.proc.session->anyArmed(), juce::dontSendNotification);
        lockTrims.setToggleState (ed.proc.session->isLocked(), juce::dontSendNotification);
        appearance.setSelected (ed.appearance());
        counts = { 0, 0, 0, 0 }; linked = 0;
        for (auto* l : ed.proc.session->snapshot())
        {
            ++linked;
            const auto s = (Status) l->status.load();
            if (l->clippedRecently() || s == Status::OutOfRange || s == Status::NotEnough) ++counts[2];
            else if (s == Status::InWindow) ++counts[0];
            else if (s == Status::Corrected || s == Status::Riding) ++counts[1];
            else if (s == Status::Learning || s == Status::Armed) ++counts[3];
        }
        repaint();
    }

    void resized() override
    {
        autoLearn.setBounds (28, 266, 184, 30);
        lockTrims.setBounds (28, 336, 184, 30);
        appearance.setBounds (16, 664, 208, 30);
    }

    void paint (juce::Graphics& g) override
    {
        const auto& t = theme (*this);
        g.setGradientFill (juce::ColourGradient (t.dark ? juce::Colour (0xff262628) : juce::Colour (0xffeaeaed), 0, 0,
                                                 t.dark ? juce::Colour (0xff1f1f21) : juce::Colour (0xfff1f1f4), 0, (float) getHeight(), false));
        g.fillAll();
        g.setColour (t.separator); g.fillRect ((float) getWidth() - 1.0f, 0.0f, 1.0f, (float) getHeight());

        appIcon (g, { 20, 22, 40, 40 });
        g.setColour (t.label); g.setFont (font (17.0f, Weight::Bold));
        g.drawText ("TrimAdapt", 72, 23, 160, 22, juce::Justification::centredLeft);
        g.setColour (t.label2); g.setFont (font (12.0f));
        g.drawText ("Polar Audio", 72, 44, 160, 16, juce::Justification::centredLeft);

        static const char* names[3] = { "Channel", "Session", "Template" };
        for (int i = 0; i < 3; ++i)
        {
            auto r = navRect (i);
            const bool sel = ed.page == i, hov = hover == i;
            if (sel) { g.setColour (t.blue); g.fillRoundedRectangle (r, 8.0f); }
            else if (hov) { g.setColour (t.fill2); g.fillRoundedRectangle (r, 8.0f); }
            const auto ic = juce::Rectangle<float> (r.getX() + 12, r.getCentreY() - 9, 18, 18);
            const auto col = sel ? juce::Colours::white : t.blue;
            if (i == 0) icons::gauge (g, ic, col); else if (i == 1) icons::list (g, ic, col); else icons::sliders (g, ic, col);
            g.setColour (sel ? juce::Colours::white : t.label); g.setFont (font (14.5f, Weight::Medium));
            g.drawText (names[i], r.withTrimmedLeft (42), juce::Justification::centredLeft);
        }

        caps (g, t, "Service", { 28, 222, 180, 16 });
        card (g, t, { 16, 244, 208, 152 }, 12.0f);
        g.setColour (t.label2); g.setFont (font (12.0f));
        g.drawFittedText ("Each input learns the moment its source plays.", 28, 296, 184, 30, juce::Justification::topLeft, 2, 1.0f);
        hairline (g, t, 28, 224, 322);
        g.setColour (t.label2);
        g.drawFittedText ("Freeze every trim for the service.", 28, 366, 184, 20, juce::Justification::topLeft, 1, 1.0f);

        caps (g, t, "Session", { 28, 418, 180, 16 });
        card (g, t, { 16, 440, 208, 186 }, 12.0f);
        g.setColour (t.label); g.setFont (font (34.0f, Weight::Regular));
        g.drawText (juce::String (linked), 30, 452, 80, 40, juce::Justification::centredLeft);
        g.setColour (t.label2); g.setFont (font (13.0f, Weight::Medium));
        g.drawText (linked == 1 ? "input linked" : "inputs linked", 30 + (int) textWidth (font (34.0f), juce::String (linked)) + 8, 460, 140, 30, juce::Justification::centredLeft);
        const juce::Colour cols[4] = { t.green, t.orange, t.red, t.blue };
        static const char* labels[4] = { "In window", "Correcting", "Needs attention", "Listening / armed" };
        for (int i = 0; i < 4; ++i)
        {
            const float y = 504.0f + 28.0f * (float) i;
            g.setColour (cols[i]); g.fillEllipse (30, y + 6, 9, 9);
            g.setColour (t.label); g.setFont (font (13.0f));
            g.drawText (labels[i], 48, (int) y, 140, 21, juce::Justification::centredLeft);
            g.setColour (t.label2); g.setFont (font (13.0f, Weight::Semibold));
            g.drawText (juce::String (counts[(size_t) i]), 150, (int) y, 60, 21, juce::Justification::centredRight);
        }

        caps (g, t, "Appearance", { 28, 640, 180, 16 });
        g.setColour (t.label3); g.setFont (font (11.0f));
        g.drawText (juce::String::fromUTF8 ("TrimAdapt 1.0  \xc2\xb7  Polar Audio"), 20, getHeight() - 32, 200, 16, juce::Justification::centredLeft);
    }

    void mouseMove (const juce::MouseEvent& e) override { int h = -1; for (int i = 0; i < 3; ++i) if (navRect (i).contains (e.position)) h = i; if (h != hover) { hover = h; repaint(); } }
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
    void mouseUp (const juce::MouseEvent& e) override { for (int i = 0; i < 3; ++i) if (navRect (i).contains (e.position)) ed.showPage (i); }

private:
    static juce::Rectangle<float> navRect (int i) { return { 12.0f, 88.0f + 40.0f * (float) i, 216.0f, 36.0f }; }
    TrimAdaptEditor& ed;
    juce::ToggleButton autoLearn, lockTrims;
    Segmented appearance { { "Auto", "Light", "Dark" } };
    std::array<int, 4> counts {}; int linked = 0, hover = -1;
};

// ================================================================================================
// Chart with hover inspection
// ================================================================================================
class ChartView : public juce::Component
{
public:
    explicit ChartView (TrimAdaptProcessor& p) : proc (p) {}
    float lo = -48, hi = -6, target = -20, tol = 1.5f; int metric = 0;

    void paint (juce::Graphics& g) override
    {
        const auto& t = theme (*this);
        auto chart = getLocalBounds().toFloat().withTrimmedRight (36).withTrimmedTop (8).withTrimmedBottom (8);
        auto yOf = [&] (float v) { return chart.getBottom() - chart.getHeight() * juce::jlimit (0.0f, 1.0f, (v - lo) / (hi - lo)); };
        g.setFont (font (11.0f));
        for (float v = std::ceil (lo / 6.0f) * 6.0f; v <= hi + 0.01f; v += 6.0f)
        {
            g.setColour (t.separator.withMultipliedAlpha (0.6f)); g.fillRect (chart.getX(), yOf (v), chart.getWidth(), 1.0f);
            g.setColour (t.label3); g.drawText (minus (v, 0), juce::Rectangle<float> (chart.getRight() + 6, yOf (v) - 7, 30, 14), juce::Justification::centredLeft);
        }
        g.setColour (t.green.withAlpha (t.dark ? 0.16f : 0.11f));
        g.fillRoundedRectangle (chart.getX(), yOf (target + tol), chart.getWidth(), yOf (target - tol) - yOf (target + tol), 3.0f);

        const int n = TrimAdaptProcessor::kHistory, start = proc.histWrite.load();
        auto at = [&] (const std::array<float, TrimAdaptProcessor::kHistory>& h, int i) { return h[(size_t) ((start + i) % n)]; };
        auto series = [&] (const std::array<float, TrimAdaptProcessor::kHistory>& h, bool fillUnder, juce::Colour c, float w)
        {
            juce::Path line, area; bool started = false; float lastX = chart.getX();
            for (int i = 0; i < n; ++i)
            {
                const float v = at (h, i);
                const float x = chart.getX() + chart.getWidth() * (float) i / (float) (n - 1);
                if (v <= lo) { if (started && fillUnder) { area.lineTo (lastX, chart.getBottom()); area.closeSubPath(); } started = false; continue; }
                const juce::Point<float> pt (x, yOf (v));
                if (! started) { line.startNewSubPath (pt); if (fillUnder) { area.startNewSubPath (x, chart.getBottom()); area.lineTo (pt); } started = true; }
                else { line.lineTo (pt); if (fillUnder) area.lineTo (pt); }
                lastX = x;
            }
            if (started && fillUnder) { area.lineTo (lastX, chart.getBottom()); area.closeSubPath(); }
            if (fillUnder)
            {
                g.setGradientFill (juce::ColourGradient (c.withAlpha (0.3f), 0, chart.getY(), c.withAlpha (0.0f), 0, chart.getBottom(), false));
                g.fillPath (area);
            }
            g.setColour (c); g.strokePath (line, icons::stroke (w));
        };
        series (proc.histRaw, true, t.blue, 2.0f);
        series (proc.histOut, false, t.label.withAlpha (0.85f), 1.6f);

        if (hoverX >= 0 && chart.contains ((float) hoverX, chart.getCentreY()))
        {
            const int i = juce::jlimit (0, n - 1, (int) std::round ((hoverX - chart.getX()) / chart.getWidth() * (float) (n - 1)));
            const float x = chart.getX() + chart.getWidth() * (float) i / (float) (n - 1);
            const float vi = at (proc.histRaw, i), vo = at (proc.histOut, i);
            g.setColour (t.label3); g.fillRect (x - 0.5f, chart.getY(), 1.0f, chart.getHeight());
            for (auto [v, c] : { std::pair<float, juce::Colour> { vi, t.blue }, { vo, t.label } })
                if (v > lo) { g.setColour (juce::Colours::white); g.fillEllipse (x - 5, yOf (v) - 5, 10, 10); g.setColour (c); g.fillEllipse (x - 3.5f, yOf (v) - 3.5f, 7, 7); }
            const float secs = (float) (n - 1 - i) / 10.0f;
            const juce::String txt = minus (-secs, 1) + " s     In " + (vi > lo ? minus (vi) : juce::String::fromUTF8 ("\xe2\x80\x94")) + "     Out " + (vo > lo ? minus (vo) : juce::String::fromUTF8 ("\xe2\x80\x94")) + "  " + unitFor (metric);
            const auto bf = font (12.5f, Weight::Medium);
            const float bw = textWidth (bf, txt) + 24.0f;
            auto bub = juce::Rectangle<float> (juce::jlimit (chart.getX(), chart.getRight() - bw, x - bw * 0.5f), chart.getY() + 4, bw, 28);
            juce::Path bp; bp.addRoundedRectangle (bub, 8.0f);
            juce::DropShadow (juce::Colours::black.withAlpha (0.18f), 8, { 0, 2 }).drawForPath (g, bp);
            g.setColour (t.dark ? juce::Colour (0xff3a3a3c) : juce::Colours::white); g.fillPath (bp);
            g.setColour (t.label); g.setFont (bf); g.drawText (txt, bub, juce::Justification::centred);
        }
    }
    void mouseMove (const juce::MouseEvent& e) override { hoverX = (int) e.position.x; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hoverX = -1; repaint(); }
private:
    TrimAdaptProcessor& proc; int hoverX = -1;
};

// ================================================================================================
// CHANNEL
// ================================================================================================
class ChannelView : public juce::Component
{
public:
    explicit ChannelView (TrimAdaptProcessor& p) : proc (p), chart (p)
    {
        nameLabel.setEditable (false, true, false);
        nameLabel.setFont (font (30.0f, Weight::Bold));
        nameLabel.setTooltip ("Taken from the Logic track name. Double-click to rename.");
        nameLabel.onTextChange = [this] { proc.setNameOverride (nameLabel.getText() == proc.hostTrackName() ? juce::String() : nameLabel.getText()); };
        addAndMakeVisible (nameLabel);

        compare.onChange = [this] (int i) { if (auto* prm = proc.apvts.getParameter (PLID::compare)) { prm->beginChangeGesture(); prm->setValueNotifyingHost ((float) i); prm->endChangeGesture(); } };
        compare.setTooltip ("A/B: hear the input as gained on the board (Raw) or after TrimAdapt (Locked)");
        addAndMakeVisible (compare);

        learnKey.getProperties().set ("style", "primary"); learnKey.getProperties().set ("capsule", true);
        learnKey.onClick = [this] { proc.learn(); };
        learnKey.setTooltip ("Listen to this input now and set its gain to the template");
        resetKey.getProperties().set ("style", "destructive"); resetKey.getProperties().set ("capsule", true);
        resetKey.onClick = [this] { proc.resetLearning(); };
        addAndMakeVisible (learnKey); addAndMakeVisible (resetKey);

        juce::String lastGroup;
        for (int i = 0; i < numRoles(); ++i)
        {
            const juce::String grp = roles()[(size_t) i].group;
            if (grp != lastGroup && grp.isNotEmpty()) { roleBox.addSectionHeading (grp); lastGroup = grp; }
            roleBox.addItem (roles()[(size_t) i].name, i + 1);
        }
        roleAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, PLID::role, roleBox);
        addAndMakeVisible (roleBox);
        mode.onChange = [this] (int i) { if (auto* prm = proc.apvts.getParameter (PLID::mode)) { prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 ((float) i)); prm->endChangeGesture(); } };
        addAndMakeVisible (mode);
        trim.setSliderStyle (juce::Slider::LinearHorizontal);
        trim.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        trim.setDoubleClickReturnValue (true, 0.0);
        trimAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.apvts, PLID::trim, trim);
        addAndMakeVisible (trim);
        addAndMakeVisible (chart);
    }

    void refresh()
    {
        const auto& t = theme (*this);
        if (! nameLabel.isBeingEdited()) nameLabel.setText (proc.displayName(), juce::dontSendNotification);
        nameLabel.setColour (juce::Label::textColourId, t.label);
        mode.setSelected ((int) proc.apvts.getRawParameterValue (PLID::mode)->load());
        compare.setSelected (proc.apvts.getRawParameterValue (PLID::compare)->load() > 0.5f ? 1 : 0);
        const bool locked = proc.session->isLocked();
        for (juce::Component* c : { (juce::Component*) &learnKey, (juce::Component*) &resetKey, (juce::Component*) &mode, (juce::Component*) &trim, (juce::Component*) &roleBox })
            c->setEnabled (! locked);
        mode.setAlpha (locked ? 0.5f : 1.0f);
        const auto st = (Status) proc.link.status.load();
        learnKey.setButtonText (st == Status::Learning ? "Listening..." : "Learn");
        const float pk = proc.inPeak.exchange (0.0f);
        peakHold = pk > peakHold ? pk : peakHold * 0.97f;
        applied.step (proc.link.applied.load());
        meas.step (proc.link.measured.load(), 0.3f);
        live.step (proc.link.live.load(), 0.35f);
        result.step (proc.link.measured.load() + proc.link.autoTrim.load(), 0.25f);
        prog.step (proc.link.progress.load(), 0.3f);
        const int metric = proc.link.metric.load();
        chart.metric = metric; chart.lo = metric == 0 ? -48.0f : -36.0f; chart.hi = metric == 0 ? -6.0f : 0.0f;
        chart.target = proc.link.target.load(); chart.tol = proc.link.tolerance.load();
        chart.repaint();
        repaint();
    }

    void resized() override
    {
        nameLabel.setBounds (-4, -2, 520, 42);
        compare.setBounds (530, 6, 170, 32);
        learnKey.setBounds (712, 4, 128, 36);
        resetKey.setBounds (848, 4, 96, 36);
        roleBox.setBounds (130, 492, 226, 32);
        mode.setBounds (16, 570, 340, 32);
        trim.setBounds (16, 684, 260, 34);
        chart.setBounds (408, 84 + 2 * 128 + 24 + 52, 516, 732 - (84 + 2 * 128 + 24 + 52) - 14);
    }

    void paint (juce::Graphics& g) override
    {
        const auto& t = theme (*this);
        const auto& l = proc.link;
        const auto st = (Status) l.status.load();
        const int metric = l.metric.load();
        const float target = l.target.load(), tol = l.tolerance.load();
        const bool valid = l.measuredValid.load() || st == Status::Learning;
        const float lo = metric == 0 ? -48.0f : -36.0f, hi = metric == 0 ? -6.0f : 0.0f;
        const int role = l.role.load(), resolved = juce::jlimit (0, numRoles() - 1, l.resolvedRole.load());
        static const char* modeNames[3] = { "Learn & Hold", "Auto Ride", "Manual" };

        // subtitle
        juce::String sub = juce::String (roles()[(size_t) resolved].name) + (role == 0 ? juce::String (" (auto)") : juce::String())
                         + juce::String::fromUTF8 ("  \xc2\xb7  ") + modeNames[juce::jlimit (0, 2, l.mode.load())];
        g.setColour (t.label2); g.setFont (font (14.0f));
        g.drawText (sub, 0, 42, 520, 22, juce::Justification::centredLeft);
        if (proc.session->isLocked())
        {
            const float x = textWidth (font (14.0f), sub) + 14.0f;
            auto b = juce::Rectangle<float> (x, 42, 128, 22);
            g.setColour (t.orange.withAlpha (0.16f)); g.fillRoundedRectangle (b, 11);
            icons::lock (g, juce::Rectangle<float> (b.getX() + 9, b.getY() + 4, 13, 14), t.orange);
            g.setColour (t.orange); g.setFont (font (12.0f, Weight::Semibold)); g.drawText ("Locked for service", b.withTrimmedLeft (26), juce::Justification::centredLeft);
        }

        // hero ring
        auto hero = juce::Rectangle<float> (0, 84, 372, 380);
        card (g, t, hero, 16.0f);
        const auto c = juce::Point<float> (hero.getCentreX(), hero.getY() + 200.0f);
        drawRing (g, t, c, 128.0f, 16.0f, lo, hi, target, tol, meas.v, valid, live.v, result.v, st == Status::Learning ? prog.v : 0.0f);
        g.setColour (t.label2); g.setFont (font (12.0f, Weight::Semibold));
        g.drawText (compareOn() ? "RAW (COMPARE)" : "APPLIED", juce::Rectangle<float> (c.x - 100, c.y - 62, 200, 16), juce::Justification::centred);
        const auto vf = font (56.0f, Weight::Regular);
        const juce::String av = signedDb (applied.v);
        g.setColour (t.label); g.setFont (vf);
        g.drawText (av, juce::Rectangle<float> (c.x - 120, c.y - 44, 240, 64), juce::Justification::centred);
        g.setColour (t.label2); g.setFont (font (17.0f, Weight::Medium));
        g.drawText ("dB", juce::Rectangle<float> (c.x - 60, c.y + 16, 120, 22), juce::Justification::centred);
        pill (g, juce::Rectangle<float> (c.x - 58, c.y + 48, 116, 26), statusColour (t, st), statusTitle (st), t.dark);
        g.setColour (t.label2); g.setFont (font (12.5f));
        g.drawText (metric == 0 ? juce::String::fromUTF8 ("Gated loudness \xc2\xb7 LUFS") : juce::String::fromUTF8 ("Typical hit peak \xc2\xb7 dBFS"),
                    juce::Rectangle<float> (hero.getX(), hero.getBottom() - 40, hero.getWidth(), 20), juce::Justification::centred);

        // controls
        auto ctl = juce::Rectangle<float> (0, 480, 372, 252);
        card (g, t, ctl, 16.0f);
        g.setColour (t.label); g.setFont (font (14.0f, Weight::Medium));
        g.drawText ("Role", 16, 480, 100, 56, juce::Justification::centredLeft);
        hairline (g, t, 16, 372, 536);
        g.setColour (t.label);
        g.drawText ("Mode", 16, 544, 100, 22, juce::Justification::centredLeft);
        static const juce::String desc[3] = { juce::CharPointer_UTF8 ("Listens once \xe2\x80\x94 at soundcheck or the first song \xe2\x80\x94 then holds that gain."),
                                              "Keeps listening and gently re-trims only when the input leaves its window.",
                                              "Measures only and applies just your Manual Trim." };
        g.setColour (t.label2); g.setFont (font (12.5f));
        g.drawFittedText (desc[juce::jlimit (0, 2, mode.getSelected())], 16, 606, 340, 34, juce::Justification::topLeft, 2, 1.0f);
        hairline (g, t, 16, 372, 646);
        g.setColour (t.label); g.setFont (font (14.0f, Weight::Medium));
        g.drawText ("Manual Trim", 16, 654, 200, 24, juce::Justification::centredLeft);
        g.setFont (font (16.0f, Weight::Medium));
        g.drawText (signedDb ((float) trim.getValue()) + " dB", 280, 684, 76, 34, juce::Justification::centredRight);

        // tiles
        const float tw = 272.0f, th = 128.0f;
        const float meV = meas.v, err = target - l.measured.load();
        const bool clip = l.clippedRecently();
        const float pkDb = juce::Decibels::gainToDecibels (peakHold, -90.0f);
        tile (g, t, { 388, 84, tw, th }, t.orange, icons::wave, "Measured",
              valid ? minus (meV) : juce::String::fromUTF8 ("\xe2\x80\x94"), valid ? unitFor (metric) : juce::String(),
              st == Status::Learning ? "Listening " + juce::String (juce::roundToInt (prog.v * 100.0f)) + "%" : (metric == 0 ? "Gated average, as gained on the board" : "Typical hit, bleed rejected"),
              t.label, t.label2);
        tile (g, t, { 388 + tw + 12, 84, tw, th }, t.green, icons::target, "Target",
              minus (target), juce::String::fromUTF8 ("\xc2\xb1") + juce::String (tol, 1),
              "Max trim " + juce::String::fromUTF8 ("\xc2\xb1") + juce::String (proc.session->setting (l.resolvedRole.load()).range, 0) + " dB", t.label, t.label2);
        tile (g, t, { 388, 84 + th + 12, tw, th }, clip ? t.red : t.blue, icons::bolt, "Input Peak",
              pkDb <= -89.0f ? juce::String::fromUTF8 ("\xe2\x88\x92\xe2\x88\x9e") : minus (pkDb), "dBFS",
              clip ? juce::String::fromUTF8 ("Clipping at the board \xe2\x80\x94 lower this preamp") : "Headroom " + juce::String (juce::jmax (0.0f, -pkDb), 1) + " dB",
              clip ? t.red : t.label, clip ? t.red : t.label2);
        const bool inWin = l.measuredValid.load() && std::abs (err) <= tol;
        tile (g, t, { 388 + tw + 12, 84 + th + 12, tw, th }, ! l.measuredValid.load() ? t.label3 : (inWin ? t.green : (st == Status::OutOfRange ? t.red : t.orange)),
              [inWin] (juce::Graphics& gg, juce::Rectangle<float> r, juce::Colour c) { inWin ? icons::target (gg, r, c) : icons::sliders (gg, r, c); },
              "Board Advice", ! l.measuredValid.load() ? juce::String::fromUTF8 ("\xe2\x80\x94") : (inWin ? juce::String ("OK") : signedDb (err)),
              ! l.measuredValid.load() || inWin ? juce::String() : "dB",
              ! l.measuredValid.load() ? "Press Learn while this source plays" : (inWin ? "Preamp is inside the window" : (err > 0 ? "Raise this preamp at the board" : "Lower this preamp at the board")),
              t.label, t.label2);

        // chart card
        auto cc = juce::Rectangle<float> (388, 84 + 2 * th + 24, 556, 732 - (84 + 2 * th + 24));
        card (g, t, cc, 16.0f);
        g.setColour (t.label); g.setFont (font (16.0f, Weight::Semibold));
        g.drawText ("Last 60 Seconds", cc.getX() + 20, cc.getY() + 18, 220, 22, juce::Justification::centredLeft);
        auto legend = [&] (float x, juce::Colour col, const juce::String& s)
        {
            g.setColour (col); g.fillEllipse (x, cc.getY() + 25, 8, 8);
            g.setColour (t.label2); g.setFont (font (12.5f)); g.drawText (s, (int) x + 13, (int) cc.getY() + 18, 150, 22, juce::Justification::centredLeft);
        };
        legend (cc.getRight() - 262, t.blue, "Input (as gained)");
        legend (cc.getRight() - 132, t.label, "After TrimAdapt");
        juce::ignoreUnused (lo, hi);
    }

private:
    bool compareOn() const { return proc.apvts.getRawParameterValue (PLID::compare)->load() > 0.5f; }
    TrimAdaptProcessor& proc;
    juce::Label nameLabel;
    Segmented compare { { "Locked", "Raw" } };
    juce::TextButton learnKey { "Learn" }, resetKey { "Reset" };
    juce::ComboBox roleBox; std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> roleAttach;
    Segmented mode { { "Learn & Hold", "Auto Ride", "Manual" } };
    juce::Slider trim; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> trimAttach;
    ChartView chart;
    Eased applied, meas, live, result, prog;
    float peakHold = 0;
};

// ================================================================================================
// SESSION
// ================================================================================================
static const int kCol[] = { 18, 56, 262, 334, 434, 534, 622, 692, 806 };

static bool inFilter (int filter, int role)
{
    if (filter == 0) return true;
    const juce::String g = roles()[(size_t) juce::jlimit (0, numRoles() - 1, role)].group;
    switch (filter)
    {
        case 1: return g == "Vocals";
        case 2: return g == "Guitars" || g == "Keys" || g == "Bass";
        case 3: return g == "Drums";
        case 4: return g == "Tracks" || g == "Playback";
        case 5: return g == "Comms" || g == "Monitor";
        default: return true;
    }
}

class SessionTable : public juce::Component
{
public:
    explicit SessionTable (Session& s) : session (s) {}
    static constexpr int kRow = 58;
    int filter = 0;

    void update()
    {
        rows.clear();
        for (auto* l : session.snapshot()) if (inFilter (filter, l->resolvedRole.load())) rows.push_back (l);
        std::sort (rows.begin(), rows.end(), [] (ChannelLink* a, ChannelLink* b)
        {
            const int ga = a->resolvedRole.load(), gb = b->resolvedRole.load();
            return ga != gb ? ga < gb : a->uid < b->uid;
        });
        setSize (getWidth(), juce::jmax (kRow * (int) rows.size(), getParentHeight()));
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const auto& t = theme (*this);
        for (int i = 0; i < (int) rows.size(); ++i)
        {
            auto* l = rows[(size_t) i];
            const float y = (float) (i * kRow);
            if (i == hover) { g.setColour (t.fill2); g.fillRect (0.0f, y, (float) getWidth(), (float) kRow); }
            if (i > 0) hairline (g, t, 56.0f, (float) getWidth(), y);
            const auto st = (Status) l->status.load();
            const int metric = l->metric.load();
            const bool valid = l->measuredValid.load();
            const float meas = l->measured.load(), tgt = l->target.load(), tol = l->tolerance.load();
            const int rr = juce::jlimit (0, numRoles() - 1, l->resolvedRole.load());
            const float lo = metric == 0 ? -48.0f : -36.0f, hi = metric == 0 ? -6.0f : 0.0f;

            // mini ring
            {   // compact status ring: how far up the scale this input sits, in its status colour
                const auto col = statusColour (t, st);
                const float a0 = -juce::MathConstants<float>::pi * 0.75f, a1 = juce::MathConstants<float>::pi * 0.75f;
                const float frac = st == Status::Learning ? l->progress.load()
                                 : (valid ? juce::jlimit (0.0f, 1.0f, (meas - lo) / (hi - lo)) : 0.0f);
                const juce::Point<float> c ((float) kCol[0] + 16.0f, y + 29.0f);
                juce::Path bg; bg.addCentredArc (c.x, c.y, 12, 12, 0, a0, a1, true);
                g.setColour (col.withAlpha (0.18f)); g.strokePath (bg, icons::stroke (4.0f));
                if (frac > 0.01f)
                {
                    juce::Path fg; fg.addCentredArc (c.x, c.y, 12, 12, 0, a0, a0 + (a1 - a0) * frac, true);
                    g.setColour (col); g.strokePath (fg, icons::stroke (4.0f));
                }
                juce::ignoreUnused (tgt, tol);
            }

            g.setColour (t.label); g.setFont (font (14.5f, Weight::Semibold));
            const juce::String name = l->getName();
            g.drawText (name, kCol[1], (int) y + 10, 200, 20, juce::Justification::centredLeft);
            if (l->clippedRecently())
            {
                const float x = (float) kCol[1] + juce::jmin (150.0f, textWidth (font (14.5f, Weight::Semibold), name)) + 8.0f;
                pill (g, juce::Rectangle<float> (x, y + 11, 40, 18), t.red, "CLIP", t.dark);
            }
            g.setColour (t.blue); g.setFont (font (12.5f));
            g.drawText (juce::String (roles()[(size_t) rr].name) + (l->role.load() == 0 ? "  (auto)" : "") + juce::String::fromUTF8 ("  \xe2\x8c\x84"),
                        kCol[1], (int) y + 30, 200, 18, juce::Justification::centredLeft);

            auto cell = [&] (int col, int w, const juce::String& s, juce::Colour c, Weight wt = Weight::Regular)
            { g.setColour (c); g.setFont (font (14.0f, wt)); g.drawText (s, kCol[col], (int) y, w, kRow, juce::Justification::centredLeft); };
            static const char* modes[3] = { "Hold", "Ride", "Manual" };
            {
                auto chip = juce::Rectangle<float> ((float) kCol[2], y + 17, 58, 24);
                g.setColour (t.fill2); g.fillRoundedRectangle (chip, 6);
                g.setColour (t.label2); g.setFont (font (12.5f, Weight::Medium)); g.drawText (modes[juce::jlimit (0, 2, l->mode.load())], chip, juce::Justification::centred);
            }
            cell (3, 96, valid ? minus (meas) + " " + unitFor (metric) : juce::String::fromUTF8 ("\xe2\x80\x94"), valid ? t.label : t.label3);
            cell (4, 96, minus (tgt) + " " + unitFor (metric), t.label2);
            const float err = tgt - meas;
            cell (5, 86, ! valid ? juce::String::fromUTF8 ("\xe2\x80\x94") : (std::abs (err) <= tol ? juce::String ("OK") : signedDb (err) + " dB"),
                  ! valid ? t.label3 : (std::abs (err) <= tol ? t.green : t.orange), Weight::Semibold);
            cell (6, 70, signedDb (l->applied.load()) + " dB", t.label);
            pill (g, juce::Rectangle<float> ((float) kCol[7], y + 17, 102, 24), statusColour (t, st), statusTitle (st), t.dark);
            drawWindowBar (g, t, juce::Rectangle<float> ((float) kCol[8], y + 25.0f, (float) (getWidth() - kCol[8] - 20), 8.0f),
                           lo, hi, tgt, tol, meas, valid, l->live.load(), meas + l->autoTrim.load());
        }
        if (rows.empty())
        {
            g.setColour (t.label2); g.setFont (font (15.0f));
            g.drawText (filter == 0 ? "No TrimAdapt instances yet. Insert TrimAdapt as the first plugin on each input." : "No inputs in this group.",
                        getLocalBounds().withHeight (140), juce::Justification::centred);
        }
    }

    void mouseMove (const juce::MouseEvent& e) override { const int h = e.y / kRow; if (h != hover) { hover = h; repaint(); } }
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        const int i = e.y / kRow;
        if (i < 0 || i >= (int) rows.size()) return;
        auto* l = rows[(size_t) i];
        juce::PopupMenu m, roleMenu, modeMenu; juce::String grp;
        for (int k = 0; k < numRoles(); ++k)
        {
            const juce::String rg = roles()[(size_t) k].group;
            if (rg != grp && rg.isNotEmpty()) { grp = rg; roleMenu.addSectionHeader (grp); }
            roleMenu.addItem (100 + k, roles()[(size_t) k].name, true, l->role.load() == k);
        }
        const bool locked = session.isLocked();
        m.addSectionHeader (l->getName());
        m.addItem (1, "Learn This Input", ! locked);
        m.addItem (3, "Arm Auto-Learn", ! locked, l->armed.load());
        m.addItem (2, "Reset", ! locked);
        m.addSeparator();
        m.addSubMenu ("Role", roleMenu, ! locked);
        modeMenu.addItem (10, "Learn & Hold", true, l->mode.load() == 0);
        modeMenu.addItem (11, "Auto Ride", true, l->mode.load() == 1);
        modeMenu.addItem (12, "Manual", true, l->mode.load() == 2);
        m.addSubMenu ("Mode", modeMenu, ! locked);
        const int uid = l->uid;
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [this, uid] (int res)
        {
            for (auto* link : session.snapshot())
                if (link->uid == uid)
                {
                    if (res == 1) link->learnRequest.store (true);
                    else if (res == 2) link->resetRequest.store (true);
                    else if (res == 3) link->armed.store (! link->armed.load());
                    else if (res >= 10 && res <= 12) link->modeRequest.store (res - 10);
                    else if (res >= 100) link->roleRequest.store (res - 100);
                }
        });
    }

private:
    Session& session;
    std::vector<ChannelLink*> rows;
    int hover = -1;
};

class SessionView : public juce::Component
{
public:
    explicit SessionView (TrimAdaptProcessor& p) : proc (p), table (*p.session)
    {
        learnAll.getProperties().set ("style", "primary"); learnAll.getProperties().set ("capsule", true);
        resetAll.getProperties().set ("style", "destructive"); resetAll.getProperties().set ("capsule", true);
        for (auto* b : { &setModes, &exportKey }) b->getProperties().set ("capsule", true);
        learnAll.onClick = [this] { proc.session->learnAll(); };
        learnAll.setTooltip (juce::String::fromUTF8 ("Every input listens now \xe2\x80\x94 do this during soundcheck or the first song"));
        setModes.onClick = [this]
        {
            juce::PopupMenu m;
            m.addItem (1, "Learn & Hold"); m.addItem (2, "Auto Ride"); m.addItem (3, "Manual");
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&setModes), [this] (int r) { if (r > 0) proc.session->setModeAll (r - 1); });
        };
        resetAll.onClick = [this] { proc.session->resetAll(); };
        exportKey.onClick = [this] { exportSheet(); };
        exportKey.setTooltip ("Save a spreadsheet of every input: measured level, target, and how much to change each preamp");
        for (auto* b : { &learnAll, &setModes, &resetAll, &exportKey }) addAndMakeVisible (b);
        filter.onChange = [this] (int i) { table.filter = i; table.update(); };
        addAndMakeVisible (filter);
        viewport.setViewedComponent (&table, false);
        viewport.setScrollBarsShown (true, false);
        addAndMakeVisible (viewport);
    }

    void refresh()
    {
        const bool locked = proc.session->isLocked();
        for (auto* b : { &learnAll, &setModes, &resetAll }) b->setEnabled (! locked);
        counts = { 0, 0, 0, 0 };
        for (auto* l : proc.session->snapshot())
        {
            const auto s = (Status) l->status.load();
            if (l->clippedRecently() || s == Status::OutOfRange || s == Status::NotEnough) ++counts[2];
            else if (s == Status::InWindow) ++counts[0];
            else if (s == Status::Corrected || s == Status::Riding) ++counts[1];
            else if (s == Status::Learning || s == Status::Armed) ++counts[3];
        }
        table.update();
        repaint (0, 0, getWidth(), 200);
    }

    void resized() override
    {
        int x = getWidth();
        for (auto* b : { &exportKey, &resetAll, &setModes, &learnAll })
        {
            const int w = b == &learnAll ? 112 : (b == &setModes ? 140 : (b == &resetAll ? 100 : 104));
            x -= w; b->setBounds (x, 4, w, 36); x -= 10;
        }
        filter.setBounds (0, 196, 600, 30);
        viewport.setBounds (0, 290, getWidth(), getHeight() - 294);
        table.setSize (viewport.getWidth() - viewport.getScrollBarThickness(), juce::jmax (viewport.getHeight(), table.getHeight()));
    }

    void paint (juce::Graphics& g) override
    {
        const auto& t = theme (*this);
        g.setColour (t.label); g.setFont (font (30.0f, Weight::Bold));
        g.drawText ("Session", 0, -2, 400, 42, juce::Justification::centredLeft);
        const int n = proc.session->count();
        g.setColour (t.label2); g.setFont (font (14.0f));
        g.drawText (juce::String (n) + (n == 1 ? " input" : " inputs") + " linked in this project" + (proc.session->isLocked() ? juce::String::fromUTF8 ("  \xc2\xb7  Locked for service") : juce::String()),
                    0, 42, 500, 22, juce::Justification::centredLeft);

        const juce::Colour cols[4] = { t.green, t.orange, t.red, t.blue };
        static const char* labels[4] = { "In Window", "Correcting", "Needs Attention", "Listening" };
        const float tw = ((float) getWidth() - 36.0f) / 4.0f;
        for (int i = 0; i < 4; ++i)
        {
            auto r = juce::Rectangle<float> ((float) i * (tw + 12.0f), 84.0f, tw, 96.0f);
            card (g, t, r, 14.0f);
            iconBadge (g, juce::Rectangle<float> (r.getX() + 16, r.getY() + 16, 26, 26), cols[i],
                       [i] (juce::Graphics& gg, juce::Rectangle<float> rr, juce::Colour c) { if (i == 0) icons::target (gg, rr, c); else if (i == 1) icons::sliders (gg, rr, c); else if (i == 2) icons::bolt (gg, rr, c); else icons::wave (gg, rr, c); });
            g.setColour (t.label2); g.setFont (font (13.0f, Weight::Semibold));
            g.drawText (labels[i], (int) r.getX() + 52, (int) r.getY() + 16, 160, 26, juce::Justification::centredLeft);
            g.setColour (t.label); g.setFont (font (32.0f));
            g.drawText (juce::String (counts[(size_t) i]), (int) r.getX() + 16, (int) r.getY() + 46, 120, 40, juce::Justification::centredLeft);
        }

        auto tc = juce::Rectangle<float> (0, 242, (float) getWidth(), (float) getHeight() - 242);
        card (g, t, tc, 16.0f);
        static const char* head[] = { "", "Input", "Mode", "Measured", "Target", "Board", "Trim", "Status", "Window" };
        g.setColour (t.label2); g.setFont (font (12.5f, Weight::Semibold));
        for (int i = 1; i < 9; ++i) g.drawText (head[i], kCol[i], 242, 160, 48, juce::Justification::centredLeft);
        hairline (g, t, 0, (float) getWidth(), 289);
    }

private:
    void exportSheet()
    {
        auto dir = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Polar Audio").getChildFile ("TRIMADAPT").getChildFile ("Gain Sheets");
        dir.createDirectory();
        auto f = dir.getChildFile ("GainSheet_" + juce::Time::getCurrentTime().formatted ("%Y-%m-%d_%H%M") + ".csv");
        if (f.replaceWithText (proc.session->gainSheetCSV())) f.revealToUser();
    }

    TrimAdaptProcessor& proc;
    juce::TextButton learnAll { "Learn All" }, setModes { juce::String::fromUTF8 ("Set All Modes \xe2\x8c\x84") }, resetAll { "Reset All" }, exportKey { "Export..." };
    Segmented filter { { "All", "Vocals", "Instruments", "Drums", "Playback", "Comms" } };
    SessionTable table;
    juce::Viewport viewport;
    std::array<int, 4> counts {};
};

// ================================================================================================
// TEMPLATE
// ================================================================================================
static const int kTCol[] = { 16, 250, 392, 530, 668, 806 };

class TemplateRow : public juce::Component
{
public:
    TemplateRow (Session& s, int roleIndex) : session (s), role (roleIndex),
        target (-60, 0, 0.5f, ""), tol (0, 12, 0.5f, "dB"), range (0, 36, 1, "dB"), learn (3, 300, 1, "s")
    {
        metric.onChange = [this] (int i) { edit ([i] (RoleSetting& st) { st.metric = i == 0 ? Metric::Loudness : Metric::Peak; }); };
        addAndMakeVisible (metric);
        target.onChange = [this] (float v) { edit ([v] (RoleSetting& st) { st.target = v; }); };
        tol.onChange = [this] (float v) { edit ([v] (RoleSetting& st) { st.tolerance = v; }); };
        range.onChange = [this] (float v) { edit ([v] (RoleSetting& st) { st.range = v; }); };
        learn.onChange = [this] (float v) { edit ([v] (RoleSetting& st) { st.learnSec = v; }); };
        for (auto* c : { &target, &tol, &range, &learn }) addAndMakeVisible (c);
    }
    void load (const RoleSetting& st)
    {
        metric.setSelected (st.metric == Metric::Loudness ? 0 : 1);
        target.setSuffix (st.metric == Metric::Loudness ? "LUFS" : "dBFS");
        target.setValue (st.target); tol.setValue (st.tolerance); range.setValue (st.range); learn.setValue (st.learnSec);
    }
    void resized() override
    {
        metric.setBounds (kTCol[1], 11, 118, 26);
        target.setBounds (kTCol[2], 2, 126, 44); tol.setBounds (kTCol[3], 2, 126, 44);
        range.setBounds (kTCol[4], 2, 126, 44); learn.setBounds (kTCol[5], 2, 104, 44);
    }
    void paint (juce::Graphics& g) override
    {
        const auto& t = theme (*this);
        g.setColour (t.label); g.setFont (font (14.5f));
        g.drawText (roles()[(size_t) role].name, kTCol[0], 0, 228, getHeight(), juce::Justification::centredLeft);
    }
private:
    void edit (std::function<void (RoleSetting&)> fn)
    {
        auto tm = session.getTemplate();
        if (role < (int) tm.settings.size()) { fn (tm.settings[(size_t) role]); session.setTemplate (tm); load (tm.settings[(size_t) role]); }
    }
    Session& session; int role;
    Segmented metric { { "LUFS", "Peak" } };
    NumberField target, tol, range, learn;
};

class TemplateList : public juce::Component
{
public:
    explicit TemplateList (Session& s)
    {
        juce::String grp;
        for (int i = 1; i < numRoles(); ++i)
        {
            const juce::String rg = roles()[(size_t) i].group;
            if (rg != grp) { grp = rg; groups.add (rg); groupStart.add (i); }
            addAndMakeVisible (rows.add (new TemplateRow (s, i)));
        }
    }
    static constexpr int kRowH = 48, kHead = 34, kGap = 18;
    int layout (int width)
    {
        int y = 0;
        for (int gi = 0; gi < groups.size(); ++gi)
        {
            sectionY.set (gi, y); y += kHead;
            const int start = groupStart[gi], end = gi + 1 < groups.size() ? groupStart[gi + 1] : numRoles();
            for (int r = start; r < end; ++r) { rows[r - 1]->setBounds (0, y, width, kRowH); y += kRowH; }
            cardEnd.set (gi, y); y += kGap;
        }
        return y;
    }
    void loadAll (const Template& tm) { for (int i = 0; i < rows.size(); ++i) rows[i]->load (tm.settings[(size_t) i + 1]); }
    void paint (juce::Graphics& g) override
    {
        const auto& t = theme (*this);
        for (int gi = 0; gi < groups.size(); ++gi)
        {
            caps (g, t, groups[gi], juce::Rectangle<int> (16, sectionY[gi], getWidth(), kHead - 8).toFloat());
            const int top = sectionY[gi] + kHead;
            card (g, t, juce::Rectangle<float> (0, (float) top, (float) getWidth(), (float) (cardEnd[gi] - top)), 14.0f);
            const int start = groupStart[gi], end = gi + 1 < groups.size() ? groupStart[gi + 1] : numRoles();
            for (int r = start + 1; r < end; ++r) hairline (g, t, 16.0f, (float) getWidth(), (float) (top + (r - start) * kRowH));
        }
    }
private:
    juce::StringArray groups; juce::Array<int> groupStart, sectionY, cardEnd;
    juce::OwnedArray<TemplateRow> rows;
};

class TemplateView : public juce::Component
{
public:
    explicit TemplateView (TrimAdaptProcessor& p) : proc (p), list (*p.session)
    {
        nameLabel.setEditable (false, true, false);
        nameLabel.setFont (font (14.0f));
        nameLabel.setTooltip ("Double-click to rename this template");
        nameLabel.onTextChange = [this] { auto tm = proc.session->getTemplate(); tm.name = nameLabel.getText(); proc.session->setTemplate (tm); };
        addAndMakeVisible (nameLabel);
        for (auto* b : { &saveKey, &loadKey, &defaultsKey }) { b->getProperties().set ("capsule", true); addAndMakeVisible (b); }
        saveKey.onClick = [this] { save(); };
        loadKey.onClick = [this] { load(); };
        defaultsKey.onClick = [this] { auto tm = Template::defaults(); tm.name = proc.session->getTemplate().name; proc.session->setTemplate (tm); reload(); };
        viewport.setViewedComponent (&list, false);
        viewport.setScrollBarsShown (true, false);
        addAndMakeVisible (viewport);
        reload();
    }

    void reload()
    {
        const auto tm = proc.session->getTemplate();
        nameLabel.setText (tm.name, juce::dontSendNotification);
        list.loadAll (tm);
        shownVersion = proc.session->templateVersion();
    }
    void refresh()
    {
        nameLabel.setColour (juce::Label::textColourId, theme (*this).label2);
        const bool locked = proc.session->isLocked();
        list.setEnabled (! locked); list.setAlpha (locked ? 0.55f : 1.0f);
        for (auto* b : { &loadKey, &defaultsKey }) b->setEnabled (! locked);
        if (proc.session->templateVersion() != shownVersion) reload();
    }

    void resized() override
    {
        nameLabel.setBounds (-3, 42, 400, 22);
        int x = getWidth();
        for (auto* b : { &defaultsKey, &loadKey, &saveKey }) { const int w = b == &defaultsKey ? 150 : 104; x -= w; b->setBounds (x, 4, w, 36); x -= 10; }
        viewport.setBounds (0, 110, getWidth(), getHeight() - 110);
        const int w = viewport.getWidth() - viewport.getScrollBarThickness() - 4;
        list.setSize (w, list.layout (w));
    }

    void paint (juce::Graphics& g) override
    {
        const auto& t = theme (*this);
        g.setColour (t.label); g.setFont (font (30.0f, Weight::Bold));
        g.drawText ("Template", 0, -2, 400, 42, juce::Justification::centredLeft);
        static const juce::String head[] = { "Block", "Measure", "Target", juce::CharPointer_UTF8 ("Window \xc2\xb1"), juce::CharPointer_UTF8 ("Max Trim \xc2\xb1"), "Learn" };
        g.setColour (t.label2); g.setFont (font (12.5f, Weight::Semibold));
        for (int i = 0; i < 6; ++i) g.drawText (head[i], kTCol[i], 80, 160, 26, juce::Justification::centredLeft);
        if (proc.session->isLocked())
        {
            g.setColour (t.orange); g.setFont (font (12.5f, Weight::Semibold));
            g.drawText ("Locked for service: unlock in the sidebar to edit", getWidth() - 360, 80, 360, 26, juce::Justification::centredRight);
        }
    }

private:
    void save()
    {
        chooser = std::make_unique<juce::FileChooser> ("Save TrimAdapt Template", Template::folder().getChildFile (proc.session->getTemplate().name + ".trimadapt"), "*.trimadapt");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                              [this] (const juce::FileChooser& fc) { auto f = fc.getResult(); if (f != juce::File()) proc.session->getTemplate().save (f.withFileExtension ("trimadapt")); });
    }
    void load()
    {
        Template::folder().createDirectory();
        chooser = std::make_unique<juce::FileChooser> ("Open TrimAdapt Template", Template::folder(), "*.trimadapt;*.gainlock");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc) { Template tm; if (Template::load (fc.getResult(), tm)) { proc.session->setTemplate (tm); reload(); } });
    }

    TrimAdaptProcessor& proc;
    juce::Label nameLabel;
    juce::TextButton saveKey { "Save As..." }, loadKey { "Open..." }, defaultsKey { "Restore Defaults" };
    TemplateList list;
    juce::Viewport viewport;
    std::unique_ptr<juce::FileChooser> chooser;
    int shownVersion = -1;
};
} // namespace trimadapt::ui

// ================================================================================================
TrimAdaptEditor::TrimAdaptEditor (TrimAdaptProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&look);
    sidebar = std::make_unique<Sidebar> (*this);
    channel = std::make_unique<ChannelView> (p);
    sessionView = std::make_unique<SessionView> (p);
    templateView = std::make_unique<TemplateView> (p);
    addAndMakeVisible (*sidebar);
    addChildComponent (*channel); addChildComponent (*sessionView); addChildComponent (*templateView);
    applyAppearance();
    setResizable (true, true);
    setResizeLimits (kW * 3 / 4, kH * 3 / 4, kW * 3 / 2, kH * 3 / 2);
    getConstrainer()->setFixedAspectRatio ((double) kW / kH);
    setSize (kW, kH);
    showPage (0, false);
    startTimerHz (30);
}

TrimAdaptEditor::~TrimAdaptEditor() { stopTimer(); setLookAndFeel (nullptr); }

void TrimAdaptEditor::setAppearance (int a) { proc.apvts.state.setProperty ("appearance", juce::jlimit (0, 2, a), nullptr); applyAppearance(); }

void TrimAdaptEditor::applyAppearance()
{
    const int a = appearance();
    const bool dark = a == 2 || (a == 0 && juce::Desktop::getInstance().isDarkModeActive());
    darkShown = dark;
    look.setTheme (dark ? Theme::darkTheme() : Theme::light());
    sendLookAndFeelChange();
    repaint();
}

void TrimAdaptEditor::showPage (int pg, bool animate)
{
    page = pg;
    juce::Component* pages[3] = { channel.get(), sessionView.get(), templateView.get() };
    for (int i = 0; i < 3; ++i)
    {
        if (i == pg)
        {
            if (animate && ! pages[i]->isVisible()) { pages[i]->setAlpha (0.0f); pages[i]->setVisible (true); juce::Desktop::getInstance().getAnimator().fadeIn (pages[i], 180); }
            else pages[i]->setVisible (true);
        }
        else pages[i]->setVisible (false);
    }
    timerCallback();
}

void TrimAdaptEditor::resized()
{
    const float s = (float) getWidth() / (float) kW;
    for (auto* c : getChildren()) if (dynamic_cast<juce::TooltipWindow*> (c) == nullptr) c->setTransform (juce::AffineTransform::scale (s));
    sidebar->setBounds (0, 0, kSide, kH);
    for (juce::Component* v : { (juce::Component*) channel.get(), (juce::Component*) sessionView.get(), (juce::Component*) templateView.get() }) v->setBounds (kContent);
}

void TrimAdaptEditor::paint (juce::Graphics& g) { g.fillAll (look.theme.bg); }

void TrimAdaptEditor::timerCallback()
{
    if (appearance() == 0 && juce::Desktop::getInstance().isDarkModeActive() != darkShown) applyAppearance();
    static int frame = 0;
    if (++frame % 3 == 0) sidebar->refresh();
    if (page == 0) channel->refresh();
    if (page == 1 && frame % 2 == 0) sessionView->refresh();
    if (page == 2 && frame % 3 == 0) templateView->refresh();
}
