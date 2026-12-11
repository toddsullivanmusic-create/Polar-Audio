#pragma once
#include "PluginProcessor.h"
#include "UI/PrismLook.h"
#include "UI/ConsoleKnob.h"

namespace navig8::ui
{
using namespace prism::ui;
inline juce::Colour signal()  { return juce::Colour (0xffff6a1a); }   // aviation orange
inline juce::Colour phosphor() { return juce::Colour (0xff35f0b0); }  // radar green

// Radar display: each sounding voice is a contact. Bearing = pitch class (C at north), range = octave,
// size = level, and the voice's pitch drift nudges its bearing so you can watch the notes wander.
class Radar : public juce::Component, private juce::Timer
{
public:
    explicit Radar (Navig8Processor& p) : proc (p) { setInterceptsMouseClicks (false, false); startTimerHz (30); }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        mat::glassBackground (g, b, 14.0f, phosphor());
        const auto c = juce::Point<float> (b.getX() + b.getWidth() * 0.36f, b.getCentreY());
        const float R = b.getHeight() * 0.42f;
        // range rings and bearing ticks
        for (int i = 1; i <= 4; ++i)
        {
            const float r = R * (float) i / 4.0f;
            g.setColour (phosphor().withAlpha (i == 4 ? 0.35f : 0.16f)); g.drawEllipse (c.x - r, c.y - r, r * 2, r * 2, 1.0f);
        }
        static const char* notes[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        g.setFont (fonts::mono (9.5f));
        for (int i = 0; i < 12; ++i)
        {
            const float a = juce::MathConstants<float>::twoPi * (float) i / 12.0f;
            const auto p1 = c.getPointOnCircumference (R * 1.0f, a), p2 = c.getPointOnCircumference (R * 1.06f, a);
            g.setColour (phosphor().withAlpha (0.5f)); g.drawLine ({ p1, p2 }, 1.2f);
            const auto tp = c.getPointOnCircumference (R * 1.17f, a);
            g.setColour (phosphor().withAlpha (0.65f)); g.drawText (notes[i], juce::Rectangle<float> (24, 12).withCentre (tp), juce::Justification::centred);
        }
        g.setColour (phosphor().withAlpha (0.12f));
        g.drawLine (c.x - R, c.y, c.x + R, c.y, 1.0f); g.drawLine (c.x, c.y - R, c.x, c.y + R, 1.0f);
        // rotating sweep with a fading wake
        for (int k = 0; k < 28; ++k)
        {
            const float a = sweep - (float) k * 0.03f;
            g.setColour (phosphor().withAlpha (0.22f * (1.0f - (float) k / 28.0f)));
            g.drawLine ({ c, c.getPointOnCircumference (R, a) }, 2.0f);
        }
        // contacts
        int count = 0; float maxDrift = 0;
        for (int i = 0; i < navig8::Engine::kVoices; ++i)
        {
            auto& ct = contacts[(size_t) i];
            if (ct.level < 0.003f && ct.trail.empty()) continue;
            if (! ct.trail.empty())
            {
                for (size_t k = 1; k < ct.trail.size(); ++k)
                {
                    g.setColour (signal().withAlpha (0.35f * (float) k / (float) ct.trail.size()));
                    g.drawLine ({ ct.trail[k - 1], ct.trail[k] }, 1.5f);
                }
            }
            if (ct.level < 0.003f) continue;
            ++count; maxDrift = juce::jmax (maxDrift, std::abs (ct.drift));
            const auto p = ct.pos;
            const float s = 4.0f + 10.0f * juce::jmin (1.0f, ct.level);
            g.setGradientFill (juce::ColourGradient (signal().withAlpha (0.6f), p.x, p.y, signal().withAlpha (0.0f), p.x + s * 2.2f, p.y, true));
            g.fillEllipse (p.x - s * 2.2f, p.y - s * 2.2f, s * 4.4f, s * 4.4f);
            g.setColour (signal().brighter (0.4f)); g.fillEllipse (p.x - s * 0.45f, p.y - s * 0.45f, s * 0.9f, s * 0.9f);
        }
        g.setColour (phosphor()); g.fillEllipse (c.x - 3, c.y - 3, 6, 6);

        // readout panel
        auto info = b.withTrimmedLeft (b.getWidth() * 0.70f).reduced (10, 18);
        g.setColour (phosphor().withAlpha (0.12f)); g.drawVerticalLine ((int) info.getX() - 8, b.getY() + 14, b.getBottom() - 14);
        auto line = [&] (const juce::String& label, const juce::String& value)
        {
            g.setColour (phosphor().withAlpha (0.55f)); g.setFont (fonts::mono (9.5f));
            g.drawText (label, info.removeFromTop (14), juce::Justification::centredLeft);
            g.setColour (phosphor()); g.setFont (fonts::mono (17.0f));
            g.drawText (value, info.removeFromTop (24), juce::Justification::centredLeft);
            info.removeFromTop (8);
        };
        const int ln = proc.lastNote.load();
        line ("BEARING", ln >= 0 ? juce::String (juce::roundToInt ((float) (ln % 12) * 30.0f)).paddedLeft ('0', 3) + juce::String::fromUTF8 ("\xc2\xb0") : "---");
        line ("NOTE", ln >= 0 ? juce::MidiMessage::getMidiNoteName (ln, true, true, 4) : "---");
        line ("CONTACTS", juce::String (count).paddedLeft ('0', 2));
        line ("DRIFT", juce::String::fromUTF8 ("\xc2\xb1") + juce::String (maxDrift, 1) + " ct");
        mat::glassOverlay (g, b, 14.0f);
    }

private:
    struct Contact { float level = 0, drift = 0; juce::Point<float> pos; std::vector<juce::Point<float>> trail; };

    void timerCallback() override
    {
        sweep += 0.06f;
        auto b = getLocalBounds().toFloat();
        const auto c = juce::Point<float> (b.getX() + b.getWidth() * 0.36f, b.getCentreY());
        const float R = b.getHeight() * 0.42f;
        for (int i = 0; i < navig8::Engine::kVoices; ++i)
        {
            auto& ct = contacts[(size_t) i];
            const float lv = proc.uiLevel[(size_t) i].load();
            const int note = (int) proc.uiNote[(size_t) i].load();
            ct.drift = proc.uiDrift[(size_t) i].load();
            ct.level += (lv - ct.level) * 0.4f;
            const float bearing = juce::MathConstants<float>::twoPi * ((float) (note % 12) + ct.drift / 100.0f * 2.0f) / 12.0f;
            const float range = R * juce::jlimit (0.12f, 0.98f, (float) (note - 24) / 72.0f);
            ct.pos = c.getPointOnCircumference (range, bearing);
            if (ct.level > 0.003f) { ct.trail.push_back (ct.pos); if (ct.trail.size() > 24) ct.trail.erase (ct.trail.begin()); }
            else if (! ct.trail.empty()) ct.trail.erase (ct.trail.begin());
        }
        repaint();
    }

    Navig8Processor& proc;
    std::array<Contact, navig8::Engine::kVoices> contacts;
    float sweep = 0;
};
} // namespace navig8::ui

class Navig8Editor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit Navig8Editor (Navig8Processor&);
    ~Navig8Editor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void step (int dir);

    Navig8Processor& proc;
    prism::ui::PrismLook look;
    juce::TooltipWindow tooltips { this, 600 };

    juce::ComboBox presetBox;
    juce::TextButton prevButton { "<" }, nextButton { ">" };
    navig8::ui::Radar radar { proc };
    juce::OwnedArray<juce::TextButton> waveKeys;
    juce::ToggleButton monoToggle { "Mono" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> monoAttach;

    using CK = prism::ui::ConsoleKnob;
    juce::OwnedArray<CK> knobs;   // created in the constructor
    CK* knob (const juce::String& id) { for (auto* k : knobs) if (k->getName() == id) return k; return nullptr; }

    juce::MidiKeyboardComponent keyboard { proc.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard };
    juce::Image face;
    int shownWave = -1;
};
