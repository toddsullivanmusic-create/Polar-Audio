#pragma once
#include "PluginProcessor.h"
#include "AppleLook.h"

namespace trimadapt::ui
{
inline juce::Colour statusColour (const Theme& t, Status s)
{
    switch (s)
    {
        case Status::InWindow: return t.green;
        case Status::Corrected: case Status::Riding: return t.orange;
        case Status::OutOfRange: case Status::NotEnough: return t.red;
        case Status::Learning: case Status::Armed: return t.blue;
        default: return t.label2;
    }
}
inline juce::String statusTitle (Status s)
{
    switch (s)
    {
        case Status::Ready: return "Ready";             case Status::Learning: return "Listening";
        case Status::InWindow: return "In Window";      case Status::Corrected: return "Corrected";
        case Status::OutOfRange: return "Out of Range"; case Status::Riding: return "Riding";
        case Status::Waiting: return "Waiting";         case Status::NotEnough: return "No Signal";
        case Status::Armed: return "Armed";             default: return "Manual";
    }
}
inline juce::String unitFor (int metric) { return metric == 0 ? "LUFS" : "dBFS"; }
inline juce::String signedDb (float v, int dp = 1)
{
    if (std::abs (v) < 0.05f) return juce::String (0.0f, dp);
    return (v > 0 ? "+" : juce::String::fromUTF8 ("\xe2\x88\x92")) + juce::String (std::abs (v), dp);
}
inline juce::String minus (float v, int dp = 1) { return v < 0 ? juce::String::fromUTF8 ("\xe2\x88\x92") + juce::String (-v, dp) : juce::String (v, dp); }

// eased value for smooth, Apple-like number and gauge motion
struct Eased
{
    float v = 0; bool init = false;
    float step (float target, float k = 0.22f) { if (! init || std::abs (target - v) > 40.0f) { v = target; init = true; } else v += (target - v) * k; return v; }
};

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
    void paint (juce::Graphics& g) override;
    void resized() override { editor.setBounds (getLocalBounds().reduced (0, 5)); editor.setFont (font (14.0f, Weight::Medium)); }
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
                    float measured, bool measuredValid, float live, float result);
void drawRing (juce::Graphics& g, const Theme& t, juce::Point<float> c, float R, float width, float lo, float hi, float target, float tol,
               float measured, bool valid, float live, float result, float progress);

class Sidebar;
class ChannelView;
class SessionView;
class TemplateView;
} // namespace trimadapt::ui

class TrimAdaptEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit TrimAdaptEditor (TrimAdaptProcessor&);
    ~TrimAdaptEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void showPage (int p, bool animate = true);
    void setAppearance (int a);
    int appearance() const { return (int) proc.apvts.state.getProperty ("appearance", 0); }
    int page = 0;

    TrimAdaptProcessor& proc;

private:
    void timerCallback() override;
    void applyAppearance();
    trimadapt::ui::AppleLook look;
    juce::TooltipWindow tooltips { this, 500 };
    std::unique_ptr<trimadapt::ui::Sidebar> sidebar;
    std::unique_ptr<trimadapt::ui::ChannelView> channel;
    std::unique_ptr<trimadapt::ui::SessionView> sessionView;
    std::unique_ptr<trimadapt::ui::TemplateView> templateView;
    bool darkShown = false;
};
