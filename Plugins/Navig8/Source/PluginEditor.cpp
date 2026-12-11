#include "PluginEditor.h"

using namespace prism::ui;
using navig8::ui::signal;
static constexpr int kW = 1180, kH = 760;

// Section layout on the fixed 1180x760 canvas
static const juce::Rectangle<int> kSource { 24, 96, 320, 330 }, kDisplay { 364, 96, 452, 330 }, kBow { 836, 96, 320, 330 };
static const juce::Rectangle<int> kTone { 24, 446, 420, 160 }, kFx { 464, 446, 692, 160 }, kKeys { 24, 626, 1132, 110 };

Navig8Editor::Navig8Editor (Navig8Processor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&look);

    proc.presets.populate (presetBox);
    presetBox.setTextWhenNothingSelected ("Presets");
    addAndMakeVisible (presetBox);
    for (auto* b : { &prevButton, &nextButton })
    {
        b->setColour (juce::TextButton::buttonOnColourId, juce::Colours::transparentBlack);
        addAndMakeVisible (b);
    }
    prevButton.onClick = [this] { step (-1); };
    nextButton.onClick = [this] { step (+1); };

    addAndMakeVisible (radar);

    auto* waveParam = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (NID::wave));
    for (int i = 0; i < waveParam->choices.size(); ++i)
    {
        auto* b = waveKeys.add (new juce::TextButton (waveParam->choices[i]));
        b->setColour (juce::TextButton::buttonOnColourId, signal());
        b->onClick = [this, i]
        {
            if (auto* prm = proc.apvts.getParameter (NID::wave)) { prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 ((float) i)); prm->endChangeGesture(); }
        };
        addAndMakeVisible (b);
    }
    monoToggle.setColour (juce::ToggleButton::tickColourId, signal());
    monoAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, NID::mono, monoToggle);
    addAndMakeVisible (monoToggle);

    struct K { const juce::String& id; const char* name; bool large; bool bipolar; };
    const K defs[] = {
        { NID::bow, "Bow", true, false }, { NID::analog, "Analog", false, false }, { NID::digital, "Digital", false, false },
        { NID::spread, "Spread", false, false }, { NID::glide, "Glide", false, false },
        { NID::attack, "Bow Attack", true, false }, { NID::pressure, "Pressure", true, false }, { NID::drift, "Drift", true, false }, { NID::scoop, "Scoop", true, false },
        { NID::cutoff, "Tone", false, false }, { NID::reso, "Resonance", false, false }, { NID::envAmt, "Env", false, false }, { NID::release, "Release", false, false },
        { NID::phaser, "Phaser", false, false }, { NID::chorus, "Chorus", false, false }, { NID::tape, "Tape", false, false },
        { NID::delay, "Delay", false, false }, { NID::space, "Space", false, false }, { NID::width, "Width", false, true }, { NID::volume, "Volume", false, true } };
    for (auto& d : defs)
    {
        auto* k = knobs.add (new CK (proc.apvts, d.id, d.name, signal(), d.large ? CK::Size::Large : CK::Size::Small, d.bipolar));
        k->setName (d.id);
        addAndMakeVisible (k);
    }

    keyboard.setColour (juce::MidiKeyboardComponent::whiteNoteColourId, juce::Colour (0xfffbfbf9));
    keyboard.setColour (juce::MidiKeyboardComponent::blackNoteColourId, juce::Colour (0xff1c1d22));
    keyboard.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, signal().withAlpha (0.75f));
    keyboard.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, signal().withAlpha (0.25f));
    keyboard.setColour (juce::MidiKeyboardComponent::keySeparatorLineColourId, juce::Colour (0x33000000));
    keyboard.setColour (juce::MidiKeyboardComponent::shadowColourId, juce::Colour (0x44000000));
    keyboard.setAvailableRange (36, 96);
    keyboard.setKeyWidth (24.0f);
    addAndMakeVisible (keyboard);

    setResizable (true, true);
    setResizeLimits (kW * 3 / 4, kH * 3 / 4, kW * 3 / 2, kH * 3 / 2);
    getConstrainer()->setFixedAspectRatio ((double) kW / kH);
    setSize (kW, kH);
    startTimerHz (15);
}

Navig8Editor::~Navig8Editor() { stopTimer(); setLookAndFeel (nullptr); }

void Navig8Editor::step (int dir)
{
    const int n = presetBox.getNumItems();
    if (n == 0) return;
    int idx = presetBox.getSelectedItemIndex();
    for (int tries = 0; tries < n; ++tries)
    {
        idx = (idx + dir + n) % n;
        if (presetBox.getItemId (idx) != 9999) break;   // skip "Save as..."
    }
    presetBox.setSelectedItemIndex (idx, juce::sendNotification);
}

void Navig8Editor::resized()
{
    const float s = (float) getWidth() / (float) kW;
    for (auto* c : getChildren()) if (dynamic_cast<juce::TooltipWindow*> (c) == nullptr) c->setTransform (juce::AffineTransform::scale (s));

    nextButton.setBounds (kW - 24 - 40, 26, 40, 38);
    presetBox.setBounds (nextButton.getX() - 8 - 300, 28, 300, 34);
    prevButton.setBounds (presetBox.getX() - 8 - 40, 26, 40, 38);

    radar.setBounds (kDisplay.reduced (6));

    // SOURCE: Bow (large) + Analog / Digital, wave keys, Spread / Glide / Mono
    auto src = kSource.reduced (14).withTrimmedTop (22);
    auto top = src.removeFromTop (118);
    knob (NID::bow)->setBounds (top.removeFromLeft (120));
    knob (NID::analog)->setBounds (top.removeFromLeft (top.getWidth() / 2).reduced (2, 8));
    knob (NID::digital)->setBounds (top.reduced (2, 8));
    src.removeFromTop (6);
    auto keys = src.removeFromTop (66);
    const int kw = (keys.getWidth() - 12) / 3;
    for (int i = 0; i < waveKeys.size(); ++i)
        waveKeys[i]->setBounds (keys.getX() + (i % 3) * (kw + 6), keys.getY() + (i / 3) * 34, kw, 30);
    src.removeFromTop (6);
    auto bottom = src;
    knob (NID::spread)->setBounds (bottom.removeFromLeft (96));
    knob (NID::glide)->setBounds (bottom.removeFromLeft (96));
    monoToggle.setBounds (bottom.withSizeKeepingCentre (bottom.getWidth(), 30).translated (6, 0));

    // BOW: 2 x 2 large knobs
    auto bw = kBow.reduced (14).withTrimmedTop (22);
    const int hw = bw.getWidth() / 2, hh = bw.getHeight() / 2;
    knob (NID::attack)->setBounds (bw.getX(), bw.getY(), hw, hh);
    knob (NID::pressure)->setBounds (bw.getX() + hw, bw.getY(), hw, hh);
    knob (NID::drift)->setBounds (bw.getX(), bw.getY() + hh, hw, hh);
    knob (NID::scoop)->setBounds (bw.getX() + hw, bw.getY() + hh, hw, hh);

    auto row = [&] (juce::Rectangle<int> area, std::initializer_list<juce::String> ids)
    {
        auto r = area.reduced (12).withTrimmedTop (22);
        const int w = r.getWidth() / (int) ids.size();
        for (auto& id : ids) knob (id)->setBounds (r.removeFromLeft (w).reduced (2, 4));
    };
    row (kTone, { NID::cutoff, NID::reso, NID::envAmt, NID::release });
    row (kFx, { NID::phaser, NID::chorus, NID::tape, NID::delay, NID::space, NID::width, NID::volume });

    keyboard.setBounds (kKeys.reduced (12, 12));
    keyboard.setKeyWidth ((float) keyboard.getWidth() / 36.0f);   // C2..C7 = 36 white keys, edge to edge
    face = {};
}

void Navig8Editor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff2a2b2f));
    const float s = (float) getWidth() / (float) kW;
    g.addTransform (juce::AffineTransform::scale (s));

    if (! face.isValid())
    {
        std::vector<pbr::Recess> wells;
        wells.push_back ({ kDisplay.toFloat(), 18.0f, 5.0f, 2.5f });
        wells.push_back ({ kKeys.toFloat().reduced (6), 10.0f, 5.0f, 2.0f });
        wells.push_back ({ presetBox.getBounds().toFloat().expanded (3), 10.0f, 2.2f, 1.5f });
        for (auto* k : waveKeys) wells.push_back ({ k->getBounds().toFloat().reduced (1.5f), 6.5f, 1.6f, 1.2f });
        for (auto* b : { &prevButton, &nextButton }) wells.push_back ({ b->getBounds().toFloat().reduced (1.5f), 6.5f, 1.6f, 1.2f });
        face = pbr::renderChassis ((float) kW, (float) kH, 2.0f, wells);
    }
    g.setOpacity (1.0f);
    g.drawImage (face, juce::Rectangle<float> (0, 0, (float) kW, (float) kH), juce::RectanglePlacement::stretchToFit);
    for (auto pt : { juce::Point<float> (16, 16), juce::Point<float> ((float) kW - 16, 16), juce::Point<float> (16, (float) kH - 16), juce::Point<float> ((float) kW - 16, (float) kH - 16) })
        pbr::drawScrew (g, pt, 7.0f);

    // wordmark: compass rose + NAVIG8
    {
        const juce::Point<float> c (52, 46);
        g.setColour (Palette::ink()); g.drawEllipse (c.x - 20, c.y - 20, 40, 40, 1.6f);
        juce::Path needle; needle.addTriangle (c.x, c.y - 17, c.x - 5, c.y, c.x + 5, c.y);
        g.setColour (signal()); g.fillPath (needle);
        juce::Path south; south.addTriangle (c.x, c.y + 17, c.x - 5, c.y, c.x + 5, c.y);
        g.setColour (Palette::ink()); g.fillPath (south);
        mat::engraved (g, "NAVIG8", { 84, 20, 300, 34 }, fonts::display (28.0f), Palette::ink(), juce::Justification::centredLeft);
        mat::engraved (g, juce::String::fromUTF8 ("BOWED GUITAR-SYNTH ENGINE  \xc2\xb7  POLAR AUDIO"), { 86, 52, 420, 16 }, fonts::label (13.0f), Palette::ink2(), juce::Justification::centredLeft);
    }

    // engraved section frames + labels
    auto section = [&] (juce::Rectangle<int> r, const juce::String& title, bool accentBar)
    {
        auto rf = r.toFloat();
        g.setColour (juce::Colours::black.withAlpha (0.16f)); g.drawRoundedRectangle (rf, 12.0f, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.9f)); g.drawRoundedRectangle (rf.translated (0.8f, 0.8f), 12.0f, 1.0f);
        if (accentBar) { g.setColour (signal()); g.fillRoundedRectangle (rf.getX() + 14, rf.getY() + 14, 18, 4, 2); }
        mat::engraved (g, title, { rf.getX() + (accentBar ? 38.0f : 14.0f), rf.getY() + 8, 300, 16 }, fonts::display (9.5f), Palette::ink(), juce::Justification::centredLeft);
    };
    section (kSource, "SOURCE", true);
    section (kBow, "BOW", true);
    section (kTone, "TONE", false);
    section (kFx, juce::String::fromUTF8 ("FX  \xc2\xb7  PHASER > CHORUS > TAPE > DELAY > SPACE"), false);
}

void Navig8Editor::timerCallback()
{
    const int w = (int) proc.apvts.getRawParameterValue (NID::wave)->load();
    if (w != shownWave)
    {
        shownWave = w;
        for (int i = 0; i < waveKeys.size(); ++i) waveKeys[i]->setToggleState (i == w, juce::dontSendNotification);
    }
}
