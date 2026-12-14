#include "PluginEditor.h"

using namespace gainlock;
using namespace gainlock::ui;
static constexpr int kW = 1180, kH = 760;
static const juce::Rectangle<int> kBody { 24, 100, 1132, 636 };

// ------------------------------------------------------------------------------------------------
void gainlock::ui::drawWindowScale (juce::Graphics& g, juce::Rectangle<float> r, float lo, float hi, float target, float tol,
                                   float measured, bool measuredValid, float live, float result, bool big)
{
    auto xOf = [&] (float v) { return r.getX() + r.getWidth() * juce::jlimit (0.0f, 1.0f, (v - lo) / (hi - lo)); };
    g.setColour (juce::Colours::white.withAlpha (0.06f)); g.fillRoundedRectangle (r, 3.0f);
    // tolerance window
    const float wx0 = xOf (target - tol), wx1 = xOf (target + tol);
    g.setColour (okGreen().withAlpha (0.28f)); g.fillRect (wx0, r.getY(), wx1 - wx0, r.getHeight());
    g.setColour (okGreen()); g.fillRect (xOf (target) - 1.0f, r.getY() - (big ? 6.0f : 2.0f), 2.0f, r.getHeight() + (big ? 12.0f : 4.0f));
    // ticks
    if (big)
    {
        g.setFont (fonts::mono (10.0f));
        for (float v = std::ceil (lo / 6.0f) * 6.0f; v <= hi; v += 6.0f)
        {
            g.setColour (juce::Colours::white.withAlpha (0.25f)); g.fillRect (xOf (v), r.getBottom() + 4, 1.0f, 6.0f);
            g.setColour (juce::Colours::white.withAlpha (0.45f));
            g.drawText (juce::String ((int) v), juce::Rectangle<float> (40, 14).withCentre ({ xOf (v), r.getBottom() + 19 }), juce::Justification::centred);
        }
    }
    // live level bar
    if (live > lo)
    {
        g.setColour (star().withAlpha (0.55f));
        g.fillRoundedRectangle (r.withRight (xOf (live)).reduced (0, r.getHeight() * 0.3f), 2.0f);
    }
    // measured (raw) marker and result marker
    if (measuredValid)
    {
        const float mx = xOf (measured), rx = xOf (result);
        if (std::abs (mx - rx) > 2.0f)
        {
            g.setColour (juce::Colours::white.withAlpha (0.35f));
            g.drawArrow ({ mx, r.getCentreY(), rx, r.getCentreY() }, 1.5f, big ? 9.0f : 5.0f, big ? 9.0f : 5.0f);
        }
        juce::Path tri; const float s = big ? 8.0f : 4.5f;
        tri.addTriangle (mx - s, r.getY() - s * 1.4f, mx + s, r.getY() - s * 1.4f, mx, r.getY());
        g.setColour (amber()); g.fillPath (tri);
        g.setColour (juce::Colours::white); g.fillRoundedRectangle (rx - 2.0f, r.getY() - 1, 4.0f, r.getHeight() + 2, 2.0f);
    }
}

namespace gainlock::ui
{
// ================================================================================================
// CHANNEL: this input
// ================================================================================================
class ChannelView : public juce::Component
{
public:
    explicit ChannelView (GainLockProcessor& p) : proc (p), trim (p.apvts, PLID::trim, "Manual Trim", star(), ConsoleKnob::Size::Large, true)
    {
        nameLabel.setEditable (false, true, false);
        nameLabel.setFont (fonts::display (15.0f));
        nameLabel.setColour (juce::Label::textColourId, juce::Colour (0xffe8f0ff));
        nameLabel.setColour (juce::Label::backgroundWhenEditingColourId, juce::Colours::white);
        nameLabel.setColour (juce::Label::textWhenEditingColourId, Palette::ink());
        nameLabel.setTooltip ("Taken from the Logic track name. Double-click to rename.");
        nameLabel.onTextChange = [this] { proc.setNameOverride (nameLabel.getText() == proc.hostTrackName() ? juce::String() : nameLabel.getText()); };
        addAndMakeVisible (nameLabel);

        // role picker, grouped by block
        int lastGroupStart = -1; juce::String lastGroup;
        for (int i = 0; i < numRoles(); ++i)
        {
            const juce::String grp = roles()[(size_t) i].group;
            if (grp != lastGroup && grp.isNotEmpty()) { roleBox.addSectionHeading (grp); lastGroup = grp; lastGroupStart = i; }
            roleBox.addItem (roles()[(size_t) i].name, i + 1);
        }
        juce::ignoreUnused (lastGroupStart);
        roleAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, PLID::role, roleBox);
        addAndMakeVisible (roleBox);

        const char* modes[3] = { "LEARN & HOLD", "AUTO RIDE", "MANUAL" };
        for (int i = 0; i < 3; ++i)
        {
            auto* b = modeKeys.add (new juce::TextButton (modes[i]));
            b->setColour (juce::TextButton::buttonOnColourId, star());
            b->onClick = [this, i] { if (auto* prm = proc.apvts.getParameter (PLID::mode)) { prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 ((float) i)); prm->endChangeGesture(); } };
            addAndMakeVisible (b);
        }
        modeKeys[0]->setTooltip ("Listen once (soundcheck / first song), then hold that gain all service");
        modeKeys[1]->setTooltip ("Keep listening and slowly re-trim if the input drifts outside the window");
        modeKeys[2]->setTooltip ("No automatic correction - measure only, apply Manual Trim");

        learnKey.setColour (juce::TextButton::buttonOnColourId, star());
        learnKey.onClick = [this] { proc.learn(); };
        learnKey.setTooltip ("Listen to this input now and set its gain to the template");
        resetKey.setColour (juce::TextButton::buttonOnColourId, alarm());
        resetKey.onClick = [this] { proc.resetLearning(); };
        addAndMakeVisible (learnKey); addAndMakeVisible (resetKey);
        addAndMakeVisible (trim);
    }

    void refresh()
    {
        if (! nameLabel.isBeingEdited()) nameLabel.setText (proc.displayName(), juce::dontSendNotification);
        const int mode = (int) proc.apvts.getRawParameterValue (PLID::mode)->load();
        for (int i = 0; i < modeKeys.size(); ++i) modeKeys[i]->setToggleState (i == mode, juce::dontSendNotification);
        learnKey.setToggleState ((Status) proc.link.status.load() == Status::Learning, juce::dontSendNotification);
        repaint();
    }

    void resized() override
    {
        auto left = juce::Rectangle<int> (0, 0, 360, getHeight());
        nameLabel.setBounds (left.getX() + 16, 40, left.getWidth() - 32, 36);
        roleBox.setBounds (left.getX() + 16, 112, left.getWidth() - 32, 34);
        auto mk = juce::Rectangle<int> (left.getX() + 16, 194, left.getWidth() - 32, 34);
        const int w = (mk.getWidth() - 12) / 3;
        for (int i = 0; i < 3; ++i) modeKeys[i]->setBounds (mk.getX() + i * (w + 6), mk.getY(), w, 34);
        learnKey.setBounds (left.getX() + 16, 248, 210, 46);
        resetKey.setBounds (left.getX() + 236, 248, left.getWidth() - 252, 46);
        trim.setBounds (left.getX() + 110, 330, 140, 150);
        display = juce::Rectangle<int> (380, 0, getWidth() - 380, 470);
        meters = juce::Rectangle<int> (380, 486, getWidth() - 380, getHeight() - 486);
    }

    void paint (juce::Graphics& g) override
    {
        // labels on the panel
        mat::engraved (g, "INPUT", { 16, 18, 200, 16 }, fonts::display (9.5f), Palette::ink(), juce::Justification::centredLeft);
        mat::glassBackground (g, nameLabel.getBounds().toFloat(), 8.0f, star());
        mat::engraved (g, "ROLE", { 16, 90, 200, 16 }, fonts::display (9.5f), Palette::ink(), juce::Justification::centredLeft);
        const int role = proc.link.role.load(), resolved = proc.link.resolvedRole.load();
        g.setFont (fonts::label (13.0f)); g.setColour (Palette::ink2());
        juce::String detected = role == 0 ? juce::String::fromUTF8 ("Detected \xe2\x86\x92 ") + roles()[(size_t) juce::jlimit (0, numRoles() - 1, resolved)].name
                                          : juce::String ("Set manually");
        g.drawText (detected, 16, 150, 330, 18, juce::Justification::centredLeft);
        mat::engraved (g, "MODE", { 16, 172, 200, 16 }, fonts::display (9.5f), Palette::ink(), juce::Justification::centredLeft);

        drawDisplay (g);
        drawMeters (g);
    }

private:
    void drawDisplay (juce::Graphics& g)
    {
        auto b = display.toFloat();
        mat::glassBackground (g, b, 14.0f, star());
        const auto& l = proc.link;
        const int metric = l.metric.load();
        const float target = l.target.load(), tol = l.tolerance.load(), meas = l.measured.load(), applied = l.applied.load(), live = l.live.load();
        const bool valid = l.measuredValid.load() || (Status) l.status.load() == Status::Learning;
        const auto st = (Status) l.status.load();
        const float lo = metric == 0 ? -48.0f : -36.0f, hi = metric == 0 ? -6.0f : 0.0f;

        auto inner = b.reduced (26, 20);
        g.setColour (juce::Colour (0xffe8f0ff).withAlpha (0.55f)); g.setFont (fonts::mono (10.5f));
        g.drawText ("TARGET WINDOW  (" + unitFor (metric) + (metric == 0 ? ", gated average" : ", typical hit") + ")", inner.removeFromTop (16), juce::Justification::centredLeft);
        inner.removeFromTop (22);
        auto scale = inner.removeFromTop (26);
        drawWindowScale (g, scale, lo, hi, target, tol, meas, valid, live, meas + l.autoTrim.load(), true);
        inner.removeFromTop (40);

        // readouts
        auto cells = inner.removeFromTop (78);
        const int cw = (int) cells.getWidth() / 4;
        auto cell = [&] (const juce::String& label, const juce::String& value, juce::Colour c)
        {
            auto r = cells.removeFromLeft ((float) cw);
            g.setColour (juce::Colour (0xffe8f0ff).withAlpha (0.5f)); g.setFont (fonts::mono (10.0f));
            g.drawText (label, r.removeFromTop (16), juce::Justification::centredLeft);
            g.setColour (c); g.setFont (fonts::mono (26.0f));
            g.drawText (value, r.removeFromTop (36), juce::Justification::centredLeft);
        };
        cell ("MEASURED (RAW)", valid ? juce::String (meas, 1) : juce::String ("--.-"), amber());
        cell ("TARGET", juce::String (target, 1) + juce::String::fromUTF8 (" \xc2\xb1") + juce::String (tol, 1), okGreen());
        cell ("APPLIED", signedDb (applied) + " dB", juce::Colour (0xffe8f0ff));
        cell ("STATUS", statusText (st), statusColour (st));

        // board advice
        juce::String advice;
        if (st == Status::Learning) advice = "Listening... " + juce::String (juce::roundToInt (l.progress.load() * 100.0f)) + " %";
        else if (! l.measuredValid.load()) advice = st == Status::NotEnough ? "Not enough signal to measure. Play the source and press LEARN again." : "Press LEARN while this source is playing.";
        else
        {
            const float err = target - meas;
            advice = std::abs (err) <= tol ? juce::String ("Board gain is inside the window. No correction needed.")
                   : "Board: " + juce::String (err > 0 ? "raise" : "lower") + " this preamp about " + juce::String (std::abs (err), 1) + " dB" +
                     (st == Status::OutOfRange ? "  (beyond GAINLOCK's range - fix at the board)" : "  - GAINLOCK is compensating meanwhile.");
        }
        g.setColour (juce::Colour (0xffe8f0ff)); g.setFont (fonts::label (16.0f));
        g.drawText (advice, inner.removeFromTop (26), juce::Justification::centredLeft);
        if (st == Status::Learning)
        {
            auto bar = inner.removeFromTop (6);
            g.setColour (juce::Colours::white.withAlpha (0.1f)); g.fillRoundedRectangle (bar, 3);
            g.setColour (star()); g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * l.progress.load()), 3);
        }
        inner.removeFromTop (14);

        // 60 s history: raw (blue) vs result (white), target band
        auto hist = inner;
        g.setColour (juce::Colours::white.withAlpha (0.05f)); g.fillRoundedRectangle (hist, 6);
        auto yOf = [&] (float v) { return hist.getBottom() - hist.getHeight() * juce::jlimit (0.0f, 1.0f, (v - lo) / (hi - lo)); };
        g.setColour (okGreen().withAlpha (0.14f)); g.fillRect (hist.getX(), yOf (target + tol), hist.getWidth(), yOf (target - tol) - yOf (target + tol));
        auto line = [&] (const std::array<float, GainLockProcessor::kHistory>& h, juce::Colour c, float w)
        {
            juce::Path p; bool started = false;
            const int n = GainLockProcessor::kHistory, start = proc.histWrite.load();
            for (int i = 0; i < n; ++i)
            {
                const float v = h[(size_t) ((start + i) % n)];
                if (v <= lo) { started = false; continue; }
                const juce::Point<float> pt (hist.getX() + hist.getWidth() * (float) i / (float) (n - 1), yOf (v));
                if (! started) { p.startNewSubPath (pt); started = true; } else p.lineTo (pt);
            }
            g.setColour (c); g.strokePath (p, juce::PathStrokeType (w));
        };
        line (proc.histRaw, star().withAlpha (0.8f), 1.4f);
        line (proc.histOut, juce::Colours::white.withAlpha (0.9f), 1.6f);
        g.setColour (juce::Colour (0xffe8f0ff).withAlpha (0.45f)); g.setFont (fonts::mono (9.5f));
        g.drawText ("LAST 60 s   blue = input as gained on the board   white = after GAINLOCK", hist.reduced (8, 4), juce::Justification::topLeft);
        mat::glassOverlay (g, b, 14.0f);
    }

    void drawMeters (juce::Graphics& g)
    {
        auto b = meters.toFloat();
        mat::glassBackground (g, b, 12.0f, star());
        auto r = b.reduced (22, 18);
        auto bar = [&] (const juce::String& label, float lin)
        {
            auto row = r.removeFromTop (34);
            g.setColour (juce::Colour (0xffe8f0ff).withAlpha (0.6f)); g.setFont (fonts::mono (10.5f));
            g.drawText (label, row.removeFromLeft (60), juce::Justification::centredLeft);
            const float db = juce::Decibels::gainToDecibels (lin, -60.0f);
            auto track = row.reduced (0, 9);
            g.setColour (juce::Colours::white.withAlpha (0.07f)); g.fillRoundedRectangle (track, 3);
            const float f = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
            juce::ColourGradient cg (okGreen(), track.getX(), 0, alarm(), track.getRight(), 0, false); cg.addColour (0.8, amber());
            g.setGradientFill (cg); g.fillRoundedRectangle (track.withWidth (track.getWidth() * f), 3);
            g.setColour (juce::Colour (0xffe8f0ff)); g.setFont (fonts::mono (11.0f));
            g.drawText (juce::String (db, 1) + " dBFS", row.withX (row.getRight() - 90).withWidth (90).toNearestInt(), juce::Justification::centredRight);
        };
        bar ("IN", inLv); r.removeFromTop (6); bar ("OUT", outLv);
        mat::glassOverlay (g, b, 12.0f);
    }

public:
    void tickMeters()
    {
        const float i = proc.inPeak.exchange (0.0f), o = proc.outPeak.exchange (0.0f);
        inLv = i > inLv ? i : inLv * 0.85f; outLv = o > outLv ? o : outLv * 0.85f;
    }

private:
    GainLockProcessor& proc;
    juce::Label nameLabel;
    juce::ComboBox roleBox; std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> roleAttach;
    juce::OwnedArray<juce::TextButton> modeKeys;
    juce::TextButton learnKey { "LEARN" }, resetKey { "RESET" };
    ConsoleKnob trim;
    juce::Rectangle<int> display, meters;
    float inLv = 0, outLv = 0;
};

// ================================================================================================
// SESSION: every GAINLOCK instance in the project
// ================================================================================================
class SessionTable : public juce::Component
{
public:
    explicit SessionTable (Session& s) : session (s) {}
    static constexpr int kRow = 34;

    void update()
    {
        rows = session.snapshot();
        std::sort (rows.begin(), rows.end(), [] (ChannelLink* a, ChannelLink* b) { return a->uid < b->uid; });
        setSize (getWidth(), juce::jmax (kRow * (int) rows.size() + 4, getParentHeight()));
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const int x[] = { 10, 44, 240, 420, 520, 620, 720, 820, 900, 1010 };
        g.setFont (fonts::mono (12.0f));
        for (int i = 0; i < (int) rows.size(); ++i)
        {
            auto* l = rows[(size_t) i];
            auto r = juce::Rectangle<int> (0, i * kRow, getWidth(), kRow);
            if (i % 2) { g.setColour (juce::Colours::white.withAlpha (0.03f)); g.fillRect (r); }
            if (i == hover) { g.setColour (star().withAlpha (0.12f)); g.fillRect (r); }
            const auto st = (Status) l->status.load();
            const int metric = l->metric.load();
            const bool valid = l->measuredValid.load();
            const float meas = l->measured.load(), tgt = l->target.load(), tol = l->tolerance.load();
            const int rr = juce::jlimit (0, numRoles() - 1, l->resolvedRole.load());
            auto txt = [&] (int col, int w, const juce::String& s, juce::Colour c, juce::Justification j = juce::Justification::centredLeft)
            { g.setColour (c); g.drawText (s, x[col], r.getY(), w, kRow, j); };
            const auto fg = juce::Colour (0xffe8f0ff);
            txt (0, 30, juce::String (i + 1).paddedLeft ('0', 2), fg.withAlpha (0.4f));
            txt (1, 190, l->getName(), fg);
            txt (2, 175, juce::String (roles()[(size_t) rr].name) + (l->role.load() == 0 ? " *" : "") + juce::String::fromUTF8 (" \xe2\x96\xbe"), star().brighter (0.4f));
            const char* modes[3] = { "HOLD", "RIDE", "MANUAL" };
            txt (3, 90, modes[juce::jlimit (0, 2, l->mode.load())], fg.withAlpha (0.7f));
            txt (4, 95, valid ? juce::String (meas, 1) : juce::String ("--"), amber());
            txt (5, 95, juce::String (tgt, 1) + (metric == 0 ? " L" : " pk"), okGreen());
            const float err = tgt - meas;
            txt (6, 95, ! valid ? juce::String ("--") : (std::abs (err) <= tol ? juce::String ("OK") : signedDb (err)), ! valid ? fg.withAlpha (0.4f) : (std::abs (err) <= tol ? okGreen() : amber()));
            txt (7, 75, signedDb (l->applied.load()), fg);
            txt (8, 105, statusText (st), statusColour (st));
            const float lo = metric == 0 ? -48.0f : -36.0f, hi = metric == 0 ? -6.0f : 0.0f;
            drawWindowScale (g, juce::Rectangle<float> ((float) x[9], (float) r.getY() + 12.0f, (float) (getWidth() - x[9] - 14), 10.0f),
                             lo, hi, tgt, tol, meas, valid, l->live.load(), meas + l->autoTrim.load(), false);
        }
        if (rows.empty())
        {
            g.setColour (juce::Colour (0xffe8f0ff).withAlpha (0.5f)); g.setFont (fonts::label (16.0f));
            g.drawText ("No GAINLOCK instances found. Insert GAINLOCK as the first plugin on each input.", getLocalBounds().withHeight (80), juce::Justification::centred);
        }
    }

    void mouseMove (const juce::MouseEvent& e) override { hover = e.y / kRow; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        const int i = e.y / kRow;
        if (i < 0 || i >= (int) rows.size()) return;
        auto* l = rows[(size_t) i];
        juce::PopupMenu m;
        juce::PopupMenu roleMenu; juce::String grp;
        for (int k = 0; k < numRoles(); ++k)
        {
            if (juce::String (roles()[(size_t) k].group) != grp && juce::String (roles()[(size_t) k].group).isNotEmpty()) { grp = roles()[(size_t) k].group; roleMenu.addSectionHeader (grp); }
            roleMenu.addItem (100 + k, roles()[(size_t) k].name, true, l->role.load() == k);
        }
        m.addSectionHeader (l->getName());
        m.addItem (1, "Learn this input");
        m.addItem (2, "Reset");
        m.addSubMenu ("Role", roleMenu);
        juce::PopupMenu modeMenu;
        modeMenu.addItem (10, "Learn & Hold", true, l->mode.load() == 0);
        modeMenu.addItem (11, "Auto Ride", true, l->mode.load() == 1);
        modeMenu.addItem (12, "Manual", true, l->mode.load() == 2);
        m.addSubMenu ("Mode", modeMenu);
        const int uid = l->uid;
        m.showMenuAsync (juce::PopupMenu::Options(), [this, uid] (int res)
        {
            for (auto* link : session.snapshot())   // re-resolve: the instance may have gone away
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
        const char* labels[] = { "LEARN ALL", "ALL HOLD", "ALL RIDE", "ALL MANUAL", "RESET ALL", "EXPORT GAIN SHEET" };
        for (int i = 0; i < 6; ++i)
        {
            auto* b = keys.add (new juce::TextButton (labels[i]));
            b->setColour (juce::TextButton::buttonOnColourId, i == 4 ? alarm() : star());
            addAndMakeVisible (b);
        }
        keys[0]->onClick = [this] { proc.session->learnAll(); };
        keys[1]->onClick = [this] { proc.session->setModeAll (GainLockProcessor::LearnHold); };
        keys[2]->onClick = [this] { proc.session->setModeAll (GainLockProcessor::AutoRide); };
        keys[3]->onClick = [this] { proc.session->setModeAll (GainLockProcessor::Manual); };
        keys[4]->onClick = [this] { proc.session->resetAll(); };
        keys[5]->onClick = [this] { exportSheet(); };
        keys[0]->setTooltip ("Every input listens now (do this during soundcheck / the first song)");
        keys[5]->setTooltip ("Write a CSV of every input: measured level, target, and how much to change each preamp");
        viewport.setViewedComponent (&table, false);
        viewport.setScrollBarsShown (true, false);
        addAndMakeVisible (viewport);
    }

    void refresh() { table.update(); repaint(); }

    void resized() override
    {
        auto top = getLocalBounds().removeFromTop (46);
        const int w = (top.getWidth() - 5 * 8) / 6;
        for (int i = 0; i < keys.size(); ++i) keys[i]->setBounds (top.getX() + i * (w + 8), top.getY(), w, 44);
        list = getLocalBounds().withTrimmedTop (62);
        viewport.setBounds (list.reduced (8).withTrimmedTop (34));
        table.setSize (viewport.getWidth() - viewport.getScrollBarThickness(), juce::jmax (viewport.getHeight(), table.getHeight()));
    }

    void paint (juce::Graphics& g) override
    {
        mat::glassBackground (g, list.toFloat(), 14.0f, star());
        const int x[] = { 10, 44, 240, 420, 520, 620, 720, 820, 900, 1010 };
        const char* head[] = { "#", "TRACK", "ROLE  (* = auto)", "MODE", "MEASURED", "TARGET", "BOARD", "TRIM", "STATUS", "WINDOW" };
        g.setFont (fonts::mono (10.0f)); g.setColour (juce::Colour (0xffe8f0ff).withAlpha (0.5f));
        for (int i = 0; i < 10; ++i) g.drawText (head[i], list.getX() + 8 + x[i], list.getY() + 10, 180, 20, juce::Justification::centredLeft);
        g.setColour (juce::Colours::white.withAlpha (0.08f)); g.drawHorizontalLine (list.getY() + 40, (float) list.getX() + 10, (float) list.getRight() - 10);
    }

    void paintOverChildren (juce::Graphics& g) override { mat::glassOverlay (g, list.toFloat(), 14.0f); }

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
    juce::Rectangle<int> list;
};

// ================================================================================================
// TEMPLATE: the preference sheet (shared by every instance)
// ================================================================================================
class TemplateRow : public juce::Component
{
public:
    TemplateRow (Session& s, int roleIndex) : session (s), role (roleIndex),
        target (-60, 0, 0.5f, ""), tol (0, 12, 0.5f, ""), range (0, 36, 1, ""), learn (3, 300, 1, " s")
    {
        metricKey.setClickingTogglesState (false);
        metricKey.setColour (juce::TextButton::buttonOnColourId, juce::Colours::transparentBlack);
        metricKey.onClick = [this] { edit ([] (RoleSetting& st) { st.metric = st.metric == Metric::Loudness ? Metric::Peak : Metric::Loudness; }); };
        metricKey.setTooltip ("LUFS = gated average loudness (sustained sources). PEAK = typical hit peak (drums, click).");
        addAndMakeVisible (metricKey);
        target.onChange = [this] (float v) { edit ([v] (RoleSetting& st) { st.target = v; }); };
        tol.onChange = [this] (float v) { edit ([v] (RoleSetting& st) { st.tolerance = v; }); };
        range.onChange = [this] (float v) { edit ([v] (RoleSetting& st) { st.range = v; }); };
        learn.onChange = [this] (float v) { edit ([v] (RoleSetting& st) { st.learnSec = v; }); };
        for (auto* c : { &target, &tol, &range, &learn }) addAndMakeVisible (c);
    }
    void load (const RoleSetting& st)
    {
        metricKey.setButtonText (st.metric == Metric::Loudness ? "LUFS" : "PEAK");
        target.setValue (st.target); tol.setValue (st.tolerance); range.setValue (st.range); learn.setValue (st.learnSec);
    }
    void resized() override
    {
        metricKey.setBounds (380, 3, 90, getHeight() - 6);
        target.setBounds (500, 0, 110, getHeight()); tol.setBounds (640, 0, 110, getHeight());
        range.setBounds (780, 0, 110, getHeight()); learn.setBounds (920, 0, 110, getHeight());
    }
    void paint (juce::Graphics& g) override
    {
        const auto& r = roles()[(size_t) role];
        g.setColour (juce::Colour (0xffe8f0ff).withAlpha (0.45f)); g.setFont (fonts::mono (10.0f));
        g.drawText (juce::String (r.group).toUpperCase(), 12, 0, 110, getHeight(), juce::Justification::centredLeft);
        g.setColour (juce::Colour (0xffe8f0ff)); g.setFont (fonts::label (15.0f));
        g.drawText (r.name, 120, 0, 250, getHeight(), juce::Justification::centredLeft);
    }
private:
    void edit (std::function<void (RoleSetting&)> fn)
    {
        auto t = session.getTemplate();
        if (role < (int) t.settings.size()) { fn (t.settings[(size_t) role]); session.setTemplate (t); load (t.settings[(size_t) role]); }
    }
    Session& session; int role;
    juce::TextButton metricKey;
    NumberCell target, tol, range, learn;
};

class TemplateView : public juce::Component
{
public:
    explicit TemplateView (GainLockProcessor& p) : proc (p)
    {
        nameLabel.setEditable (false, true, false);
        nameLabel.setFont (fonts::display (13.0f));
        nameLabel.setColour (juce::Label::textColourId, juce::Colour (0xffe8f0ff));
        nameLabel.setColour (juce::Label::backgroundWhenEditingColourId, juce::Colours::white);
        nameLabel.setColour (juce::Label::textWhenEditingColourId, Palette::ink());
        nameLabel.onTextChange = [this] { auto t = proc.session->getTemplate(); t.name = nameLabel.getText(); proc.session->setTemplate (t); };
        addAndMakeVisible (nameLabel);
        for (auto* b : { &saveKey, &loadKey, &defaultsKey }) { b->setColour (juce::TextButton::buttonOnColourId, star()); addAndMakeVisible (b); }
        saveKey.onClick = [this] { save(); };
        loadKey.onClick = [this] { load(); };
        defaultsKey.onClick = [this] { auto t = Template::defaults(); t.name = proc.session->getTemplate().name; proc.session->setTemplate (t); reload(); };
        for (int i = 1; i < numRoles(); ++i) content.addAndMakeVisible (rows.add (new TemplateRow (*proc.session, i)));
        viewport.setViewedComponent (&content, false);
        viewport.setScrollBarsShown (true, false);
        addAndMakeVisible (viewport);
        reload();
    }

    void reload()
    {
        const auto t = proc.session->getTemplate();
        nameLabel.setText (t.name, juce::dontSendNotification);
        for (int i = 0; i < rows.size(); ++i) rows[i]->load (t.settings[(size_t) i + 1]);
        shownVersion = proc.session->templateVersion();
    }
    void refresh() { if (proc.session->templateVersion() != shownVersion) reload(); }

    void resized() override
    {
        nameLabel.setBounds (120, 6, 360, 34);
        defaultsKey.setBounds (getWidth() - 190, 0, 190, 44);
        loadKey.setBounds (defaultsKey.getX() - 128, 0, 120, 44);
        saveKey.setBounds (loadKey.getX() - 128, 0, 120, 44);
        list = getLocalBounds().withTrimmedTop (62);
        viewport.setBounds (list.reduced (8).withTrimmedTop (34));
        content.setSize (viewport.getWidth() - viewport.getScrollBarThickness(), rows.size() * 32);
        for (int i = 0; i < rows.size(); ++i) rows[i]->setBounds (0, i * 32, content.getWidth(), 32);
    }

    void paint (juce::Graphics& g) override
    {
        mat::engraved (g, "TEMPLATE", { 0, 14, 120, 18 }, fonts::display (9.5f), Palette::ink(), juce::Justification::centredLeft);
        mat::glassBackground (g, nameLabel.getBounds().toFloat(), 8.0f, star());
        mat::glassBackground (g, list.toFloat(), 14.0f, star());
        const char* head[] = { "BLOCK", "ROLE", "MEASURE", "TARGET", "WINDOW \xc2\xb1 dB", "MAX TRIM \xc2\xb1 dB", "LEARN TIME" };
        const int x[] = { 12, 120, 380, 500, 640, 780, 920 };
        g.setFont (fonts::mono (10.0f)); g.setColour (juce::Colour (0xffe8f0ff).withAlpha (0.5f));
        for (int i = 0; i < 7; ++i) g.drawText (juce::String::fromUTF8 (head[i]), list.getX() + 8 + x[i], list.getY() + 10, 150, 20, juce::Justification::centredLeft);
        g.setColour (juce::Colours::white.withAlpha (0.08f)); g.drawHorizontalLine (list.getY() + 40, (float) list.getX() + 10, (float) list.getRight() - 10);
    }
    void paintOverChildren (juce::Graphics& g) override { mat::glassOverlay (g, list.toFloat(), 14.0f); }

private:
    void save()
    {
        chooser = std::make_unique<juce::FileChooser> ("Save GAINLOCK template", Template::folder().getChildFile (proc.session->getTemplate().name + ".gainlock"), "*.gainlock");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                              [this] (const juce::FileChooser& fc) { auto f = fc.getResult(); if (f != juce::File()) proc.session->getTemplate().save (f.withFileExtension ("gainlock")); });
    }
    void load()
    {
        Template::folder().createDirectory();
        chooser = std::make_unique<juce::FileChooser> ("Load GAINLOCK template", Template::folder(), "*.gainlock");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc) { Template t; if (Template::load (fc.getResult(), t)) { proc.session->setTemplate (t); reload(); } });
    }

    GainLockProcessor& proc;
    juce::Label nameLabel;
    juce::TextButton saveKey { "SAVE AS..." }, loadKey { "LOAD..." }, defaultsKey { "RESTORE DEFAULTS" };
    juce::Component content; juce::OwnedArray<TemplateRow> rows;
    juce::Viewport viewport;
    juce::Rectangle<int> list;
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
    int i = 0;
    for (auto* b : { &tabChannel, &tabSession, &tabTemplate })
    {
        b->setColour (juce::TextButton::buttonOnColourId, star());
        const int idx = i++;
        b->onClick = [this, idx] { showTab (idx); };
        addAndMakeVisible (b);
    }
    setResizable (true, true);
    setResizeLimits (kW * 3 / 4, kH * 3 / 4, kW * 3 / 2, kH * 3 / 2);
    getConstrainer()->setFixedAspectRatio ((double) kW / kH);
    setSize (kW, kH);
    showTab (0);
    startTimerHz (15);
}

GainLockEditor::~GainLockEditor() { stopTimer(); setLookAndFeel (nullptr); }

void GainLockEditor::showTab (int t)
{
    tab = t;
    channel->setVisible (t == 0); sessionView->setVisible (t == 1); templateView->setVisible (t == 2);
    tabChannel.setToggleState (t == 0, juce::dontSendNotification);
    tabSession.setToggleState (t == 1, juce::dontSendNotification);
    tabTemplate.setToggleState (t == 2, juce::dontSendNotification);
    timerCallback();
}

void GainLockEditor::resized()
{
    const float s = (float) getWidth() / (float) kW;
    for (auto* c : getChildren()) if (dynamic_cast<juce::TooltipWindow*> (c) == nullptr) c->setTransform (juce::AffineTransform::scale (s));
    tabTemplate.setBounds (kW - 24 - 140, 26, 140, 44);
    tabSession.setBounds (tabTemplate.getX() - 148, 26, 140, 44);
    tabChannel.setBounds (tabSession.getX() - 148, 26, 140, 44);
    for (juce::Component* v : { (juce::Component*) channel.get(), (juce::Component*) sessionView.get(), (juce::Component*) templateView.get() }) v->setBounds (kBody);
    face = {};
}

void GainLockEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff2a2b2f));
    const float s = (float) getWidth() / (float) kW;
    g.addTransform (juce::AffineTransform::scale (s));
    if (! face.isValid())
    {
        std::vector<prism::ui::pbr::Recess> wells;
        for (auto* b : { &tabChannel, &tabSession, &tabTemplate }) wells.push_back ({ b->getBounds().toFloat().reduced (1.5f), 6.5f, 1.6f, 1.2f });
        face = prism::ui::pbr::renderChassis ((float) kW, (float) kH, 2.0f, wells);
    }
    g.setOpacity (1.0f);
    g.drawImage (face, juce::Rectangle<float> (0, 0, (float) kW, (float) kH), juce::RectanglePlacement::stretchToFit);
    for (auto pt : { juce::Point<float> (16, 16), juce::Point<float> ((float) kW - 16, 16), juce::Point<float> (16, (float) kH - 16), juce::Point<float> ((float) kW - 16, (float) kH - 16) })
        prism::ui::pbr::drawScrew (g, pt, 7.0f);

    // logo: a padlock whose shackle is a gain arc
    {
        const juce::Point<float> c (50, 50);
        juce::Path shackle; shackle.addCentredArc (c.x, c.y - 4, 11, 11, 0, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, true);
        g.setColour (Palette::ink()); g.strokePath (shackle, juce::PathStrokeType (3.2f));
        g.setColour (star()); g.fillRoundedRectangle (c.x - 15, c.y - 2, 30, 22, 4);
        g.setColour (juce::Colours::white); g.fillRect (c.x - 9, c.y + 13, 4.0f, 3.0f); g.fillRect (c.x - 3, c.y + 8, 4.0f, 8.0f); g.fillRect (c.x + 3, c.y + 4, 4.0f, 12.0f);
    }
    prism::ui::mat::engraved (g, "GAINLOCK", { 78, 22, 320, 34 }, prism::ui::fonts::display (27.0f), prism::ui::Palette::ink(), juce::Justification::centredLeft);
    prism::ui::mat::engraved (g, juce::String::fromUTF8 ("INPUT GAIN COMPENSATION  \xc2\xb7  POLAR AUDIO"), { 80, 54, 420, 16 }, prism::ui::fonts::label (13.0f), prism::ui::Palette::ink2(), juce::Justification::centredLeft);
    const int n = proc.session->count();
    prism::ui::mat::engraved (g, juce::String (n) + (n == 1 ? " INPUT LINKED" : " INPUTS LINKED"), { 470, 34, 220, 20 }, prism::ui::fonts::display (9.5f), star(), juce::Justification::centredLeft);
}

void GainLockEditor::timerCallback()
{
    if (tab == 0) { channel->tickMeters(); channel->refresh(); }
    if (tab == 1) sessionView->refresh();
    if (tab == 2) templateView->refresh();
    repaint (juce::Rectangle<int> (460, 24, 240, 40).transformedBy (juce::AffineTransform::scale ((float) getWidth() / (float) kW)));
}
