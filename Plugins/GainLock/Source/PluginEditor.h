#pragma once
#include "PluginProcessor.h"
#include "AppleLook.h"

namespace gainlock::ui
{
inline juce::Colour statusColour (const Theme& t, Status s)
{
    switch (s)
    {
        case Status::InWindow: return t.green;
        case Status::Corrected: case Status::Riding: return t.orange;
        case Status::OutOfRange: case Status::NotEnough: return t.red;
        case Status::Learning: return t.blue;
        default: return t.label2;
    }
}
inline juce::String statusTitle (Status s)
{
    switch (s)
    {
        case Status::Ready: return "Ready";          case Status::Learning: return "Listening";
        case Status::InWindow: return "In Window";   case Status::Corrected: return "Corrected";
        case Status::OutOfRange: return "Out of Range"; case Status::Riding: return "Riding";
        case Status::Waiting: return "Waiting";      case Status::NotEnough: return "No Signal";
        default: return "Manual";
    }
}
inline juce::String unitFor (int metric) { return metric == 0 ? "LUFS" : "dBFS"; }
inline juce::String signedDb (float v, int dp = 1)
{
    if (std::abs (v) < 0.05f) return juce::String (0.0f, dp);
    return (v > 0 ? "+" : juce::String::fromUTF8 ("\xe2\x88\x92")) + juce::String (std::abs (v), dp);
}

// Numeric field for the template: rounded field; drag, scroll or double-click to type
class NumberField : public juce::Component
{
public:
    std::function<void (float)> onChange;
    NumberField (float lo, float hi, float step, juce::String unit) : mn (lo), mx (hi), st (step), suffix (std::move (unit))
    {
        setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
        editor.setJustification (juce::Justification::centredRight);
        editor.onReturnKey = [this] { commit(); };
        editor.onFocusLost = [this] { commit(); };
        editor.onEscapeKey = [this] { editor.setVisible (false); };
        addChildComponent (editor);
    }
    void setValue (float v) { value = v; repaint(); }
    void setSuffix (const juce::String& s) { if (s != suffix) { suffix = s; repaint(); } }
    void paint (juce::Graphics& g) override
    {
        const auto& t = theme (*this);
        auto b = getLocalBounds().toFloat().reduced (0, 4);
        g.setColour (isMouseOverOrDragging() ? t.fill.withMultipliedAlpha (1.5f) : t.fill2); g.fillRoundedRectangle (b, 6.0f);
        auto text = b.reduced (10, 0);
        g.setColour (t.label2); g.setFont (font (12.0f));
        g.drawText (suffix, text, juce::Justification::centredRight);
        g.setColour (t.label); g.setFont (font (14.0f, Weight::Medium));
        g.drawText (juce::String (value, st < 1.0f ? 1 : 0), text.withTrimmedRight (suffix.isEmpty() ? 0.0f : (float) juce::GlyphArrangement::getStringWidthInt (font (12.0f), suffix) + 5.0f),
                    juce::Justification::centredRight);
    }
    void resized() override { editor.setBounds (getLocalBounds().reduced (0, 4)); editor.setFont (font (14.0f, Weight::Medium)); }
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
    float value = 0, mn, mx, st, lastY = 0; juce::String suffix;
    juce::TextEditor editor;
};

void drawWindowBar (juce::Graphics& g, const Theme& t, juce::Rectangle<float> r, float lo, float hi, float target, float tol,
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
    void applyAppearance();
    gainlock::ui::AppleLook look;
    juce::TooltipWindow tooltips { this, 500 };
    gainlock::ui::Segmented tabs { { "Channel", "Session", "Template" } };
    juce::TextButton appearanceButton;
    std::unique_ptr<gainlock::ui::ChannelView> channel;
    std::unique_ptr<gainlock::ui::SessionView> sessionView;
    std::unique_ptr<gainlock::ui::TemplateView> templateView;
    int tab = 0;
    bool darkShown = false;
};
