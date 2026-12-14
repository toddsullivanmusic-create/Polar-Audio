#pragma once
#include "PluginProcessor.h"
#include "UI/PrismLook.h"
#include "UI/ConsoleKnob.h"

namespace gainlock::ui
{
using namespace prism::ui;
inline juce::Colour star()    { return juce::Colour (0xff2f80ed); }   // GAINLOCK blue
inline juce::Colour okGreen() { return juce::Colour (0xff2ed47a); }
inline juce::Colour amber()   { return juce::Colour (0xfff5a623); }
inline juce::Colour alarm()   { return juce::Colour (0xffff4d4f); }
inline juce::Colour statusColour (Status s)
{
    switch (s)
    {
        case Status::InWindow: return okGreen();
        case Status::Corrected: case Status::Riding: return amber();
        case Status::OutOfRange: case Status::NotEnough: return alarm();
        case Status::Learning: return star();
        default: return juce::Colour (0xff9aa3b5);
    }
}
inline juce::String unitFor (int metric) { return metric == 0 ? "LUFS" : "dBFS pk"; }
inline juce::String signedDb (float v, int dp = 1) { return (v > 0.05f ? "+" : (v < -0.05f ? "" : juce::String (juce::CharPointer_UTF8 ("\xc2\xb1")))) + juce::String (v, dp); }

// Numeric cell for the template sheet: drag up/down, scroll, double-click to type
class NumberCell : public juce::Component
{
public:
    std::function<void (float)> onChange;
    NumberCell (float lo, float hi, float step, juce::String suffix) : mn (lo), mx (hi), st (step), suf (std::move (suffix))
    {
        setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
        editor.setJustification (juce::Justification::centred);
        editor.setFont (fonts::mono (12.0f));
        editor.onReturnKey = [this] { commit(); };
        editor.onFocusLost = [this] { commit(); };
        editor.onEscapeKey = [this] { editor.setVisible (false); };
        addChildComponent (editor);
    }
    void setValue (float v) { value = v; repaint(); }
    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat().reduced (2, 3);
        g.setColour (juce::Colour (0xff15171c)); g.fillRoundedRectangle (b, 5.0f);
        g.setColour (isMouseOverOrDragging() ? star() : juce::Colours::white.withAlpha (0.08f)); g.drawRoundedRectangle (b, 5.0f, 1.0f);
        g.setColour (juce::Colour (0xffe8f0ff)); g.setFont (fonts::mono (12.0f));
        g.drawText (juce::String (value, st < 1.0f ? 1 : 0) + suf, b, juce::Justification::centred);
    }
    void resized() override { editor.setBounds (getLocalBounds().reduced (2, 3)); }
    void mouseDown (const juce::MouseEvent& e) override { lastY = e.position.y; }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        const float d = (lastY - e.position.y) / (e.mods.isShiftDown() ? 40.0f : 8.0f);
        if (std::abs (d) >= 1.0f) { lastY = e.position.y; set (value + std::trunc (d) * st); }
    }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override { set (value + (w.deltaY > 0 ? st : -st)); }
    void mouseDoubleClick (const juce::MouseEvent&) override
    {
        editor.setText (juce::String (value, st < 1.0f ? 1 : 0), false);
        editor.setVisible (true); editor.grabKeyboardFocus(); editor.selectAll();
    }
private:
    void commit() { if (! editor.isVisible()) return; editor.setVisible (false); set (editor.getText().getFloatValue()); }
    void set (float v) { v = juce::jlimit (mn, mx, std::round (v / st) * st); if (v != value) { value = v; repaint(); if (onChange) onChange (v); } }
    float value = 0, mn, mx, st, lastY = 0; juce::String suf;
    juce::TextEditor editor;
};

// Horizontal "target window" scale used in both the channel display and session rows
void drawWindowScale (juce::Graphics& g, juce::Rectangle<float> r, float lo, float hi, float target, float tol,
                      float measured, bool measuredValid, float live, float result, bool big);

class ChannelView;
class SessionView;
class TemplateView;
} // namespace gainlock::ui

class GainLockEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit GainLockEditor (GainLockProcessor&);
    ~GainLockEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void showTab (int t);

    GainLockProcessor& proc;

private:
    void timerCallback() override;
    prism::ui::PrismLook look;
    juce::TooltipWindow tooltips { this, 500 };
    juce::TextButton tabChannel { "CHANNEL" }, tabSession { "SESSION" }, tabTemplate { "TEMPLATE" };
    std::unique_ptr<gainlock::ui::ChannelView> channel;
    std::unique_ptr<gainlock::ui::SessionView> sessionView;
    std::unique_ptr<gainlock::ui::TemplateView> templateView;
    juce::Image face;
    int tab = 0;
};
