#include "PluginEditor.h"

using namespace gainlock;
using namespace gainlock::ui;
static constexpr int kW = 1180, kH = 760;
static const juce::Rectangle<int> kBody { 24, 84, 1132, 652 };

static float textWidth (const juce::Font& f, const juce::String& s) { return juce::GlyphArrangement::getStringWidth (f, s); }
static void sectionHeader (juce::Graphics& g, const Theme& t, const juce::String& s, juce::Rectangle<int> r)
{
    g.setColour (t.label2); g.setFont (font (12.0f, Weight::Semibold));
    g.drawText (s.toUpperCase(), r.withTrimmedLeft (16), juce::Justification::bottomLeft);
}
static void hairline (juce::Graphics& g, const Theme& t, float x0, float x1, float y) { g.setColour (t.separator); g.fillRect (x0, y, x1 - x0, 1.0f); }

// ------------------------------------------------------------------------------------------------
void gainlock::ui::drawWindowBar (juce::Graphics& g, const Theme& t, juce::Rectangle<float> r, float lo, float hi, float target, float tol,
                                  float measured, bool measuredValid, float live, float result, bool big)
{
    auto xOf = [&] (float v) { return r.getX() + r.getWidth() * juce::jlimit (0.0f, 1.0f, (v - lo) / (hi - lo)); };
    const float rad = r.getHeight() * 0.5f;
    g.setColour (t.fill); g.fillRoundedRectangle (r, rad);
    if (live > lo) { g.setColour (t.blue.withAlpha (0.45f)); g.fillRoundedRectangle (r.withRight (juce::jmax (r.getX() + r.getHeight(), xOf (live))), rad); }
    const float wx0 = xOf (target - tol), wx1 = xOf (target + tol);
    g.setColour (t.green.withAlpha (t.dark ? 0.35f : 0.28f)); g.fillRoundedRectangle (juce::Rectangle<float> (wx0, r.getY(), wx1 - wx0, r.getHeight()), juce::jmin (rad, (wx1 - wx0) * 0.5f));
    g.setColour (t.green); g.fillRoundedRectangle (xOf (target) - 1.0f, r.getY() - (big ? 5.0f : 2.0f), 2.0f, r.getHeight() + (big ? 10.0f : 4.0f), 1.0f);
    if (big)
    {
        g.setFont (font (11.0f));
        for (float v = std::ceil (lo / 6.0f) * 6.0f; v <= hi + 0.01f; v += 6.0f)
        {
            g.setColour (t.label3);
            g.drawText (juce::String ((int) v), juce::Rectangle<float> (40, 14).withCentre ({ xOf (v), r.getBottom() + 16 }), juce::Justification::centred);
        }
    }
    if (measuredValid)
    {
        const float d = big ? 16.0f : 10.0f;
        auto dot = [&] (float x, juce::Colour fillC, juce::Colour ring)
        {
            juce::Path p; p.addEllipse (x - d * 0.5f, r.getCentreY() - d * 0.5f, d, d);
            juce::DropShadow (juce::Colours::black.withAlpha (0.25f), 3, { 0, 1 }).drawForPath (g, p);
            g.setColour (ring); g.fillPath (p);
            g.setColour (fillC); g.fillEllipse (x - d * 0.5f + 2.5f, r.getCentreY() - d * 0.5f + 2.5f, d - 5.0f, d - 5.0f);
        };
        dot (xOf (measured), t.orange, juce::Colours::white);
        if (std::abs (xOf (result) - xOf (measured)) > 1.0f) dot (xOf (result), t.label, juce::Colours::white);
    }
}

namespace gainlock::ui
{
// ================================================================================================
// CHANNEL
// ================================================================================================
class ChannelView : public juce::Component
{
public:
    explicit ChannelView (GainLockProcessor& p) : proc (p)
    {
        nameLabel.setEditable (false, true, false);
        nameLabel.setJustificationType (juce::Justification::centredRight);
        nameLabel.setFont (font (14.0f, Weight::Medium));
        nameLabel.setTooltip ("Taken from the Logic track name. Double-click to rename.");
        nameLabel.onTextChange = [this] { proc.setNameOverride (nameLabel.getText() == proc.hostTrackName() ? juce::String() : nameLabel.getText()); };
        addAndMakeVisible (nameLabel);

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

        learnKey.getProperties().set ("style", "primary"); learnKey.getProperties().set ("capsule", true); learnKey.getProperties().set ("large", true);
        learnKey.onClick = [this] { proc.learn(); };
        learnKey.setTooltip ("Listen to this input now and set its gain to the template");
        resetKey.getProperties().set ("style", "destructive"); resetKey.getProperties().set ("capsule", true); resetKey.getProperties().set ("large", true);
        resetKey.onClick = [this] { proc.resetLearning(); };
        addAndMakeVisible (learnKey); addAndMakeVisible (resetKey);

        trim.setSliderStyle (juce::Slider::LinearHorizontal);
        trim.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        trim.setDoubleClickReturnValue (true, 0.0);
        trimAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.apvts, PLID::trim, trim);
        addAndMakeVisible (trim);
    }

    void refresh()
    {
        if (! nameLabel.isBeingEdited()) nameLabel.setText (proc.displayName(), juce::dontSendNotification);
        nameLabel.setColour (juce::Label::textColourId, theme (*this).label);
        mode.setSelected ((int) proc.apvts.getRawParameterValue (PLID::mode)->load());
        const bool learning = (Status) proc.link.status.load() == Status::Learning;
        learnKey.setButtonText (learning ? "Listening..." : "Learn");
        const float i = proc.inPeak.exchange (0.0f), o = proc.outPeak.exchange (0.0f);
        inLv = i > inLv ? i : inLv * 0.85f; outLv = o > outLv ? o : outLv * 0.85f;
        repaint();
    }

    void resized() override
    {
        nameLabel.setBounds (120, 22, 204, 48);
        roleBox.setBounds (120, 79, 204, 30);
        mode.setBounds (12, 188, 316, 32);
        learnKey.setBounds (0, 304, 214, 44);
        resetKey.setBounds (224, 304, 116, 44);
        trim.setBounds (12, 398, 226, 40);
    }

    void paint (juce::Graphics& g) override
    {
        const auto& t = theme (*this);
        const auto& l = proc.link;
        // --- left column ---
        sectionHeader (g, t, "Input", { 0, 0, 340, 18 });
        card (g, t, { 0, 22, 340, 96 });
        g.setColour (t.label); g.setFont (font (14.0f));
        g.drawText ("Name", 16, 22, 100, 48, juce::Justification::centredLeft);
        g.drawText ("Role", 16, 70, 100, 48, juce::Justification::centredLeft);
        hairline (g, t, 16, 340, 70);
        const int role = l.role.load(), resolved = juce::jlimit (0, numRoles() - 1, l.resolvedRole.load());
        g.setColour (t.label2); g.setFont (font (12.0f));
        g.drawText (role == 0 ? juce::String::fromUTF8 ("Detected from the track name \xe2\x86\x92 ") + roles()[(size_t) resolved].name : juce::String ("Set manually for this input"),
                    16, 122, 324, 18, juce::Justification::centredLeft);

        sectionHeader (g, t, "Mode", { 0, 150, 340, 18 });
        card (g, t, { 0, 172, 340, 116 });
        static const juce::String desc[3] = { juce::CharPointer_UTF8 ("Listens once \xe2\x80\x94 at soundcheck or the first song \xe2\x80\x94 then holds that gain for the whole service."),
                                       "Keeps listening and gently re-trims only when the input leaves its window. Holds still in silence.",
                                       "Measures only. Applies just your Manual Trim." };
        g.setColour (t.label2); g.setFont (font (13.0f));
        g.drawFittedText (desc[juce::jlimit (0, 2, mode.getSelected())], 16, 226, 310, 54, juce::Justification::centredLeft, 3, 1.0f);

        sectionHeader (g, t, "Manual Trim", { 0, 360, 340, 18 });
        card (g, t, { 0, 382, 340, 72 });
        g.setColour (t.label); g.setFont (font (17.0f, Weight::Medium));
        g.drawText (signedDb ((float) trim.getValue()) + " dB", 244, 382, 84, 72, juce::Justification::centredRight);

        sectionHeader (g, t, "Levels", { 0, 474, 340, 18 });
        card (g, t, { 0, 496, 340, 156 });
        meter (g, t, { 16, 512, 308, 56 }, "Input", inLv);
        hairline (g, t, 16, 340, 574);
        meter (g, t, { 16, 584, 308, 56 }, "Output", outLv);

        // --- right column: the window ---
        auto rc = juce::Rectangle<float> (364, 0, 768, 652);
        card (g, t, rc, 14.0f);
        const int metric = l.metric.load();
        const float target = l.target.load(), tol = l.tolerance.load(), meas = l.measured.load(), applied = l.applied.load(), live = l.live.load();
        const auto st = (Status) l.status.load();
        const bool valid = l.measuredValid.load() || st == Status::Learning;
        const float lo = metric == 0 ? -48.0f : -36.0f, hi = metric == 0 ? -6.0f : 0.0f;
        auto in = rc.reduced (28, 24);

        auto head = in.removeFromTop (52);
        g.setColour (t.label); g.setFont (font (22.0f, Weight::Bold));
        g.drawText ("Target Window", head.removeFromTop (28), juce::Justification::centredLeft);
        g.setColour (t.label2); g.setFont (font (13.5f));
        g.drawText (metric == 0 ? juce::String::fromUTF8 ("Gated average loudness \xc2\xb7 LUFS") : juce::String::fromUTF8 ("Typical hit peak \xc2\xb7 dBFS"), head, juce::Justification::centredLeft);
        pill (g, juce::Rectangle<float> (in.getRight() - 120, rc.getY() + 30, 120, 26), statusColour (t, st), statusTitle (st), t.dark);

        in.removeFromTop (16);
        auto stats = in.removeFromTop (84);
        const float sw = stats.getWidth() / 3.0f;
        auto stat = [&] (const juce::String& label, const juce::String& value, const juce::String& unit, juce::Colour c)
        {
            auto r = stats.removeFromLeft (sw);
            g.setColour (t.label2); g.setFont (font (13.0f, Weight::Medium));
            g.drawText (label, r.removeFromTop (20), juce::Justification::centredLeft);
            const auto vf = font (40.0f, Weight::Regular);
            g.setColour (c); g.setFont (vf);
            g.drawText (value, r.removeFromTop (52), juce::Justification::centredLeft);
            g.setColour (t.label2); g.setFont (font (16.0f, Weight::Medium));
            g.drawText (unit, juce::Rectangle<float> (r.getX() + textWidth (vf, value) + 6.0f, r.getY() - 40.0f, 80, 30), juce::Justification::centredLeft);
        };
        stat ("Measured", valid ? juce::String (meas, 1) : juce::String::fromUTF8 ("\xe2\x80\x94"), valid ? unitFor (metric) : juce::String(), t.orange);
        stat ("Target", juce::String (target, 1), juce::String::fromUTF8 ("\xc2\xb1") + juce::String (tol, 1), t.green);
        stat ("Applied", signedDb (applied), "dB", t.label);

        in.removeFromTop (22);
        drawWindowBar (g, t, in.removeFromTop (12), lo, hi, target, tol, meas, valid, live, meas + l.autoTrim.load(), true);
        in.removeFromTop (40);

        // advice
        auto adv = in.removeFromTop (28);
        auto icon = adv.removeFromLeft (22).withSizeKeepingCentre (20, 20);
        juce::String advice;
        if (st == Status::Learning)
        {
            symbolInfo (g, icon, t.blue);
            advice = "Listening to this input... " + juce::String (juce::roundToInt (l.progress.load() * 100.0f)) + "%";
        }
        else if (! l.measuredValid.load())
        {
            if (st == Status::NotEnough) { symbolWarning (g, icon, t.red); advice = "Not enough signal to measure. Play the source and press Learn again."; }
            else { symbolInfo (g, icon, t.blue); advice = "Press Learn while this source is playing."; }
        }
        else
        {
            const float err = target - meas;
            if (std::abs (err) <= tol) { symbolCheck (g, icon, t.green); advice = "The board gain is inside the window. No correction needed."; }
            else
            {
                symbolWarning (g, icon, st == Status::OutOfRange ? t.red : t.orange);
                advice = (err > 0 ? "Raise" : "Lower") + juce::String (" this preamp about ") + juce::String (std::abs (err), 1) + " dB" +
                         (st == Status::OutOfRange ? juce::String::fromUTF8 (" \xe2\x80\x94 beyond GainLock's range, fix it at the board.") : juce::String::fromUTF8 (" \xe2\x80\x94 GainLock is compensating for now."));
            }
        }
        g.setColour (t.label); g.setFont (font (15.0f));
        g.drawText (advice, adv.withTrimmedLeft (10), juce::Justification::centredLeft);
        if (st == Status::Learning)
        {
            auto bar = in.removeFromTop (14).withTrimmedTop (8).withTrimmedLeft (32);
            g.setColour (t.fill); g.fillRoundedRectangle (bar, 3);
            g.setColour (t.blue); g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * l.progress.load()), 3);
        }
        else in.removeFromTop (14);

        in.removeFromTop (14);
        hairline (g, t, in.getX(), in.getRight(), in.getY());
        in.removeFromTop (18);

        // chart
        auto ch = in.removeFromTop (24);
        g.setColour (t.label); g.setFont (font (15.0f, Weight::Semibold));
        g.drawText ("Last 60 Seconds", ch, juce::Justification::centredLeft);
        auto legend = [&] (float x, juce::Colour c, const juce::String& s)
        {
            g.setColour (c); g.fillEllipse (x, ch.getCentreY() - 4, 8, 8);
            g.setColour (t.label2); g.setFont (font (12.5f)); g.drawText (s, juce::Rectangle<float> (x + 13, ch.getY(), 160, ch.getHeight()), juce::Justification::centredLeft);
        };
        legend (ch.getRight() - 290, t.blue, "Input (as gained)");
        legend (ch.getRight() - 140, t.label, "After GainLock");
        in.removeFromTop (10);
        auto chart = in.withTrimmedRight (34);
        auto yOf = [&] (float v) { return chart.getBottom() - chart.getHeight() * juce::jlimit (0.0f, 1.0f, (v - lo) / (hi - lo)); };
        g.setFont (font (11.0f));
        for (float v = std::ceil (lo / 6.0f) * 6.0f; v <= hi + 0.01f; v += 6.0f)
        {
            g.setColour (t.separator.withMultipliedAlpha (0.7f)); g.fillRect (chart.getX(), yOf (v), chart.getWidth(), 1.0f);
            g.setColour (t.label3); g.drawText (juce::String ((int) v), juce::Rectangle<float> (chart.getRight() + 4, yOf (v) - 7, 30, 14), juce::Justification::centredLeft);
        }
        g.setColour (t.green.withAlpha (t.dark ? 0.14f : 0.10f));
        g.fillRect (chart.getX(), yOf (target + tol), chart.getWidth(), yOf (target - tol) - yOf (target + tol));
        auto series = [&] (const std::array<float, GainLockProcessor::kHistory>& h, bool fillUnder, juce::Colour c, float w)
        {
            juce::Path line, area; bool started = false; float lastX = chart.getX();
            const int n = GainLockProcessor::kHistory, start = proc.histWrite.load();
            for (int i = 0; i < n; ++i)
            {
                const float v = h[(size_t) ((start + i) % n)];
                const float x = chart.getX() + chart.getWidth() * (float) i / (float) (n - 1);
                if (v <= lo)
                {
                    if (started && fillUnder) { area.lineTo (lastX, chart.getBottom()); area.closeSubPath(); }
                    started = false; continue;
                }
                const juce::Point<float> pt (x, yOf (v));
                if (! started) { line.startNewSubPath (pt); if (fillUnder) { area.startNewSubPath (x, chart.getBottom()); area.lineTo (pt); } started = true; }
                else { line.lineTo (pt); if (fillUnder) area.lineTo (pt); }
                lastX = x;
            }
            if (started && fillUnder) { area.lineTo (lastX, chart.getBottom()); area.closeSubPath(); }
            if (fillUnder)
            {
                g.setGradientFill (juce::ColourGradient (c.withAlpha (0.28f), 0, chart.getY(), c.withAlpha (0.0f), 0, chart.getBottom(), false));
                g.fillPath (area);
            }
            g.setColour (c); g.strokePath (line, juce::PathStrokeType (w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        };
        series (proc.histRaw, true, t.blue, 2.0f);
        series (proc.histOut, false, t.label.withAlpha (0.85f), 1.6f);
    }

private:
    static void meter (juce::Graphics& g, const Theme& t, juce::Rectangle<float> r, const juce::String& label, float lin)
    {
        const float db = juce::Decibels::gainToDecibels (lin, -60.0f);
        g.setColour (t.label); g.setFont (font (14.0f));
        g.drawText (label, r.removeFromTop (24), juce::Justification::centredLeft);
        g.setColour (t.label2); g.setFont (font (13.0f, Weight::Medium));
        g.drawText (db <= -59.9f ? juce::String::fromUTF8 ("\xe2\x88\x92\xe2\x88\x9e dBFS") : signedDb (db) + " dBFS", r.translated (0, -24).withHeight (24), juce::Justification::centredRight);
        auto track = r.withHeight (8.0f).translated (0, 6);
        g.setColour (t.fill); g.fillRoundedRectangle (track, 4);
        const float f = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
        const juce::Colour c = db > -1.0f ? t.red : (db > -9.0f ? t.orange : t.green);
        g.setColour (c); g.fillRoundedRectangle (track.withWidth (juce::jmax (8.0f, track.getWidth() * f)), 4);
    }

    GainLockProcessor& proc;
    juce::Label nameLabel;
    juce::ComboBox roleBox; std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> roleAttach;
    Segmented mode { { "Learn & Hold", "Auto Ride", "Manual" } };
    juce::TextButton learnKey { "Learn" }, resetKey { "Reset" };
    juce::Slider trim; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> trimAttach;
    float inLv = 0, outLv = 0;
};

// ================================================================================================
// SESSION
// ================================================================================================
static const int kCol[] = { 20, 270, 360, 460, 560, 660, 750, 890 };

class SessionTable : public juce::Component
{
public:
    explicit SessionTable (Session& s) : session (s) {}
    static constexpr int kRow = 54;

    void update()
    {
        rows = session.snapshot();
        std::sort (rows.begin(), rows.end(), [] (ChannelLink* a, ChannelLink* b) { return a->uid < b->uid; });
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
            if (i > 0) hairline (g, t, 20.0f, (float) getWidth(), y);
            const auto st = (Status) l->status.load();
            const int metric = l->metric.load();
            const bool valid = l->measuredValid.load();
            const float meas = l->measured.load(), tgt = l->target.load(), tol = l->tolerance.load();
            const int rr = juce::jlimit (0, numRoles() - 1, l->resolvedRole.load());

            g.setColour (t.label); g.setFont (font (14.5f, Weight::Semibold));
            g.drawText (l->getName(), kCol[0], (int) y + 9, 240, 20, juce::Justification::centredLeft);
            g.setColour (t.blue); g.setFont (font (12.5f));
            g.drawText (juce::String (roles()[(size_t) rr].name) + (l->role.load() == 0 ? "  (auto)" : "") + juce::String::fromUTF8 ("  \xe2\x8c\x84"),
                        kCol[0], (int) y + 28, 240, 18, juce::Justification::centredLeft);

            auto cell = [&] (int col, const juce::String& s, juce::Colour c, Weight w = Weight::Regular)
            { g.setColour (c); g.setFont (font (14.0f, w)); g.drawText (s, kCol[col], (int) y, 96, kRow, juce::Justification::centredLeft); };
            static const char* modes[3] = { "Hold", "Ride", "Manual" };
            cell (1, modes[juce::jlimit (0, 2, l->mode.load())], t.label2);
            cell (2, valid ? juce::String (meas, 1) + " " + unitFor (metric) : juce::String::fromUTF8 ("\xe2\x80\x94"), valid ? t.label : t.label3);
            cell (3, juce::String (tgt, 1) + " " + unitFor (metric), t.label2);
            const float err = tgt - meas;
            cell (4, ! valid ? juce::String::fromUTF8 ("\xe2\x80\x94") : (std::abs (err) <= tol ? juce::String ("OK") : signedDb (err) + " dB"),
                  ! valid ? t.label3 : (std::abs (err) <= tol ? t.green : t.orange), Weight::Medium);
            cell (5, signedDb (l->applied.load()) + " dB", t.label);
            pill (g, juce::Rectangle<float> ((float) kCol[6], y + 15.0f, 112.0f, 24.0f), statusColour (t, st), statusTitle (st), t.dark);
            const float lo = metric == 0 ? -48.0f : -36.0f, hi = metric == 0 ? -6.0f : 0.0f;
            drawWindowBar (g, t, juce::Rectangle<float> ((float) kCol[7], y + 23.0f, (float) (getWidth() - kCol[7] - 24), 8.0f),
                           lo, hi, tgt, tol, meas, valid, l->live.load(), meas + l->autoTrim.load(), false);
        }
        if (rows.empty())
        {
            g.setColour (t.label2); g.setFont (font (15.0f));
            g.drawText ("No GainLock instances yet. Insert GainLock as the first plugin on each input.", getLocalBounds().withHeight (120), juce::Justification::centred);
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
        m.addSectionHeader (l->getName());
        m.addItem (1, "Learn This Input");
        m.addItem (2, "Reset");
        m.addSeparator();
        m.addSubMenu ("Role", roleMenu);
        modeMenu.addItem (10, "Learn & Hold", true, l->mode.load() == 0);
        modeMenu.addItem (11, "Auto Ride", true, l->mode.load() == 1);
        modeMenu.addItem (12, "Manual", true, l->mode.load() == 2);
        m.addSubMenu ("Mode", modeMenu);
        const int uid = l->uid;
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [this, uid] (int res)
        {
            for (auto* link : session.snapshot())
                if (link->uid == uid)
                {
                    if (res == 1) link->learnRequest.store (true);
                    else if (res == 2) link->resetRequest.store (true);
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
    explicit SessionView (GainLockProcessor& p) : proc (p), table (*p.session)
    {
        const char* labels[] = { "Learn All", "Hold All", "Ride All", "Manual All", "Reset All", "Export Gain Sheet..." };
        for (int i = 0; i < 6; ++i)
        {
            auto* b = keys.add (new juce::TextButton (labels[i]));
            if (i == 0) b->getProperties().set ("style", "primary");
            if (i == 4) b->getProperties().set ("style", "destructive");
            addAndMakeVisible (b);
        }
        keys[0]->onClick = [this] { proc.session->learnAll(); };
        keys[1]->onClick = [this] { proc.session->setModeAll (GainLockProcessor::LearnHold); };
        keys[2]->onClick = [this] { proc.session->setModeAll (GainLockProcessor::AutoRide); };
        keys[3]->onClick = [this] { proc.session->setModeAll (GainLockProcessor::Manual); };
        keys[4]->onClick = [this] { proc.session->resetAll(); };
        keys[5]->onClick = [this] { exportSheet(); };
        keys[0]->setTooltip (juce::String::fromUTF8 ("Every input listens now \xe2\x80\x94 do this during soundcheck or the first song"));
        keys[5]->setTooltip ("Save a spreadsheet of every input: measured level, target, and how much to change each preamp");
        viewport.setViewedComponent (&table, false);
        viewport.setScrollBarsShown (true, false);
        addAndMakeVisible (viewport);
    }

    void refresh() { table.update(); repaint (0, 0, getWidth(), 70); }

    void resized() override
    {
        const int widths[] = { 104, 92, 92, 108, 98, 168 };
        int x = getWidth();
        for (int i = 5; i >= 0; --i) { x -= widths[i]; keys[i]->setBounds (x, 12, widths[i], 32); x -= 8; }
        viewport.setBounds (0, 120, getWidth(), getHeight() - 124);
        table.setSize (viewport.getWidth() - viewport.getScrollBarThickness(), juce::jmax (viewport.getHeight(), table.getHeight()));
    }

    void paint (juce::Graphics& g) override
    {
        const auto& t = theme (*this);
        g.setColour (t.label); g.setFont (font (28.0f, Weight::Bold));
        g.drawText ("Session", 0, 0, 400, 36, juce::Justification::centredLeft);
        const int n = proc.session->count();
        g.setColour (t.label2); g.setFont (font (14.0f));
        g.drawText (juce::String (n) + (n == 1 ? " input" : " inputs") + " linked in this project", 0, 38, 400, 20, juce::Justification::centredLeft);
        card (g, t, getLocalBounds().toFloat().withTrimmedTop (76), 14.0f);
        static const char* head[] = { "Track", "Mode", "Measured", "Target", "Board", "Trim", "Status", "Window" };
        g.setColour (t.label2); g.setFont (font (12.5f, Weight::Semibold));
        for (int i = 0; i < 8; ++i) g.drawText (head[i], kCol[i], 76, 160, 44, juce::Justification::centredLeft);
        hairline (g, t, 0, (float) getWidth(), 119);
    }

private:
    void exportSheet()
    {
        auto dir = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Polar Audio").getChildFile ("GAINLOCK").getChildFile ("Gain Sheets");
        dir.createDirectory();
        auto f = dir.getChildFile ("GainSheet_" + juce::Time::getCurrentTime().formatted ("%Y-%m-%d_%H%M") + ".csv");
        if (f.replaceWithText (proc.session->gainSheetCSV())) f.revealToUser();
    }

    GainLockProcessor& proc;
    juce::OwnedArray<juce::TextButton> keys;
    SessionTable table;
    juce::Viewport viewport;
};

// ================================================================================================
// TEMPLATE
// ================================================================================================
static const int kTCol[] = { 16, 300, 450, 612, 774, 936 };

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
        repaint();
    }
    void resized() override
    {
        metric.setBounds (kTCol[1], 10, 116, 26);
        target.setBounds (kTCol[2], 2, 140, 42); tol.setBounds (kTCol[3], 2, 140, 42);
        range.setBounds (kTCol[4], 2, 140, 42); learn.setBounds (kTCol[5], 2, 140, 42);
    }
    void paint (juce::Graphics& g) override
    {
        const auto& t = theme (*this);
        g.setColour (t.label); g.setFont (font (14.5f));
        g.drawText (roles()[(size_t) role].name, kTCol[0], 0, 270, getHeight(), juce::Justification::centredLeft);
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
    static constexpr int kRowH = 46, kHead = 34, kGap = 16;
    int layout (int width)
    {
        int y = 0;
        for (int gi = 0; gi < groups.size(); ++gi)
        {
            sectionY.set (gi, y);
            y += kHead;
            const int start = groupStart[gi], end = gi + 1 < groups.size() ? groupStart[gi + 1] : numRoles();
            for (int r = start; r < end; ++r) { rows[r - 1]->setBounds (0, y, width, kRowH); y += kRowH; }
            cardEnd.set (gi, y);
            y += kGap;
        }
        return y;
    }
    void loadAll (const Template& tm) { for (int i = 0; i < rows.size(); ++i) rows[i]->load (tm.settings[(size_t) i + 1]); }
    void paint (juce::Graphics& g) override
    {
        const auto& t = theme (*this);
        for (int gi = 0; gi < groups.size(); ++gi)
        {
            sectionHeader (g, t, groups[gi], { 0, sectionY[gi], getWidth(), kHead - 8 });
            const int top = sectionY[gi] + kHead;
            card (g, t, juce::Rectangle<float> (0, (float) top, (float) getWidth(), (float) (cardEnd[gi] - top)), 12.0f);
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
    explicit TemplateView (GainLockProcessor& p) : proc (p), list (*p.session)
    {
        nameLabel.setEditable (false, true, false);
        nameLabel.setFont (font (14.0f));
        nameLabel.setTooltip ("Double-click to rename this template");
        nameLabel.onTextChange = [this] { auto tm = proc.session->getTemplate(); tm.name = nameLabel.getText(); proc.session->setTemplate (tm); };
        addAndMakeVisible (nameLabel);
        for (auto* b : { &saveKey, &loadKey, &defaultsKey }) addAndMakeVisible (b);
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
    void refresh() { nameLabel.setColour (juce::Label::textColourId, theme (*this).label2); if (proc.session->templateVersion() != shownVersion) reload(); }

    void resized() override
    {
        nameLabel.setBounds (0, 36, 400, 22);
        int x = getWidth();
        for (auto* b : { &defaultsKey, &loadKey, &saveKey }) { const int w = b == &defaultsKey ? 150 : 104; x -= w; b->setBounds (x, 12, w, 32); x -= 8; }
        viewport.setBounds (0, 106, getWidth(), getHeight() - 106);
        const int w = viewport.getWidth() - viewport.getScrollBarThickness() - 4;
        list.setSize (w, list.layout (w));
    }

    void paint (juce::Graphics& g) override
    {
        const auto& t = theme (*this);
        g.setColour (t.label); g.setFont (font (28.0f, Weight::Bold));
        g.drawText ("Template", 0, 0, 400, 36, juce::Justification::centredLeft);
        static const char* head[] = { "Block", "Measure", "Target", juce::CharPointer_UTF8 ("Window \xc2\xb1"), juce::CharPointer_UTF8 ("Max Trim \xc2\xb1"), "Learn Time" };
        g.setColour (t.label2); g.setFont (font (12.5f, Weight::Semibold));
        for (int i = 0; i < 6; ++i) g.drawText (juce::String::fromUTF8 (head[i]), kTCol[i], 76, 160, 26, juce::Justification::centredLeft);
    }

private:
    void save()
    {
        chooser = std::make_unique<juce::FileChooser> ("Save GainLock Template", Template::folder().getChildFile (proc.session->getTemplate().name + ".gainlock"), "*.gainlock");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                              [this] (const juce::FileChooser& fc) { auto f = fc.getResult(); if (f != juce::File()) proc.session->getTemplate().save (f.withFileExtension ("gainlock")); });
    }
    void load()
    {
        Template::folder().createDirectory();
        chooser = std::make_unique<juce::FileChooser> ("Open GainLock Template", Template::folder(), "*.gainlock");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc) { Template tm; if (Template::load (fc.getResult(), tm)) { proc.session->setTemplate (tm); reload(); } });
    }

    GainLockProcessor& proc;
    juce::Label nameLabel;
    juce::TextButton saveKey { "Save As..." }, loadKey { "Open..." }, defaultsKey { "Restore Defaults" };
    TemplateList list;
    juce::Viewport viewport;
    std::unique_ptr<juce::FileChooser> chooser;
    int shownVersion = -1;
};
} // namespace gainlock::ui

// ================================================================================================
GainLockEditor::GainLockEditor (GainLockProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&look);
    channel = std::make_unique<ChannelView> (p);
    sessionView = std::make_unique<SessionView> (p);
    templateView = std::make_unique<TemplateView> (p);
    addChildComponent (*channel); addChildComponent (*sessionView); addChildComponent (*templateView);
    tabs.onChange = [this] (int i) { showTab (i); };
    addAndMakeVisible (tabs);
    appearanceButton.setTooltip ("Appearance: Automatic / Light / Dark");
    appearanceButton.onClick = [this]
    {
        const int a = ((int) proc.apvts.state.getProperty ("appearance", 0) + 1) % 3;
        proc.apvts.state.setProperty ("appearance", a, nullptr);
        applyAppearance();
    };
    addAndMakeVisible (appearanceButton);
    applyAppearance();
    setResizable (true, true);
    setResizeLimits (kW * 3 / 4, kH * 3 / 4, kW * 3 / 2, kH * 3 / 2);
    getConstrainer()->setFixedAspectRatio ((double) kW / kH);
    setSize (kW, kH);
    showTab (0);
    startTimerHz (15);
}

GainLockEditor::~GainLockEditor() { stopTimer(); setLookAndFeel (nullptr); }

void GainLockEditor::applyAppearance()
{
    const int a = (int) proc.apvts.state.getProperty ("appearance", 0);
    const bool dark = a == 2 || (a == 0 && juce::Desktop::getInstance().isDarkModeActive());
    darkShown = dark;
    look.setTheme (dark ? Theme::darkTheme() : Theme::light());
    static const char* names[3] = { "Auto", "Light", "Dark" };
    appearanceButton.setButtonText (names[a]);
    sendLookAndFeelChange();
    repaint();
}

void GainLockEditor::showTab (int t)
{
    tab = t;
    tabs.setSelected (t);
    channel->setVisible (t == 0); sessionView->setVisible (t == 1); templateView->setVisible (t == 2);
    timerCallback();
}

void GainLockEditor::resized()
{
    const float s = (float) getWidth() / (float) kW;
    for (auto* c : getChildren()) if (dynamic_cast<juce::TooltipWindow*> (c) == nullptr) c->setTransform (juce::AffineTransform::scale (s));
    tabs.setBounds (kW / 2 - 170, 16, 340, 32);
    appearanceButton.setBounds (kW - 24 - 64, 16, 64, 32);
    for (juce::Component* v : { (juce::Component*) channel.get(), (juce::Component*) sessionView.get(), (juce::Component*) templateView.get() }) v->setBounds (kBody);
}

void GainLockEditor::paint (juce::Graphics& g)
{
    const auto& t = look.theme;
    g.fillAll (t.bg);
    g.addTransform (juce::AffineTransform::scale ((float) getWidth() / (float) kW));
    // toolbar
    g.setColour (t.dark ? juce::Colour (0xff2a2a2c) : juce::Colour (0xfff9f9f9)); g.fillRect (0, 0, kW, 64);
    g.setColour (t.separator); g.fillRect (0.0f, 63.5f, (float) kW, 1.0f);
    // app icon: rounded square, blue gradient, lock with level bars
    {
        auto ic = juce::Rectangle<float> (22, 14, 36, 36);
        juce::Path sq; sq.addRoundedRectangle (ic, 9.0f);
        juce::DropShadow (juce::Colours::black.withAlpha (0.18f), 4, { 0, 1 }).drawForPath (g, sq);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff5ac8fa), ic.getX(), ic.getY(), juce::Colour (0xff0060df), ic.getRight(), ic.getBottom(), false));
        g.fillPath (sq);
        const juce::Point<float> c = ic.getCentre();
        juce::Path shackle; shackle.addCentredArc (c.x, c.y - 3, 6.5f, 6.5f, 0, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, true);
        g.setColour (juce::Colours::white); g.strokePath (shackle, juce::PathStrokeType (2.4f));
        g.fillRoundedRectangle (c.x - 9, c.y - 2, 18, 13, 3);
        g.setColour (juce::Colour (0xff0a6cf0));
        g.fillRect (c.x - 5.0f, c.y + 6.0f, 2.2f, 2.5f); g.fillRect (c.x - 1.1f, c.y + 3.5f, 2.2f, 5.0f); g.fillRect (c.x + 2.8f, c.y + 1.0f, 2.2f, 7.5f);
    }
    g.setColour (t.label); g.setFont (font (17.0f, Weight::Semibold));
    g.drawText ("GainLock", 68, 14, 200, 20, juce::Justification::centredLeft);
    g.setColour (t.label2); g.setFont (font (12.0f));
    g.drawText ("Input Gain Compensation", 68, 33, 220, 16, juce::Justification::centredLeft);
    // linked badge
    const int n = proc.session->count();
    const juce::String badge = juce::String (n) + (n == 1 ? " input linked" : " inputs linked");
    const float bw = textWidth (font (12.5f, Weight::Medium), badge) + 34.0f;
    auto b = juce::Rectangle<float> ((float) appearanceButton.getX() - 12.0f - bw, 19.0f, bw, 26.0f);
    g.setColour (t.fill2); g.fillRoundedRectangle (b, 13.0f);
    g.setColour (t.green); g.fillEllipse (b.getX() + 12, b.getCentreY() - 4, 8, 8);
    g.setColour (t.label2); g.setFont (font (12.5f, Weight::Medium));
    g.drawText (badge, b.withTrimmedLeft (26), juce::Justification::centredLeft);
}

void GainLockEditor::timerCallback()
{
    if ((int) proc.apvts.state.getProperty ("appearance", 0) == 0 && juce::Desktop::getInstance().isDarkModeActive() != darkShown) applyAppearance();
    if (tab == 0) channel->refresh();
    if (tab == 1) sessionView->refresh();
    if (tab == 2) templateView->refresh();
    repaint (juce::Rectangle<int> (800, 14, 270, 36).transformedBy (juce::AffineTransform::scale ((float) getWidth() / (float) kW)));
}
