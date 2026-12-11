#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine.h"
#include "UI/Components.h"

namespace NID
{
static const juce::String bow = "bow", analog = "analog", digital = "digital", wave = "wave", spread = "spread",
    attack = "attack", pressure = "pressure", drift = "drift", scoop = "scoop",
    cutoff = "cutoff", reso = "reso", envAmt = "envAmt", release = "release",
    phaser = "phaser", chorus = "chorus", tape = "tape", delay = "delay", space = "space", width = "width",
    volume = "volume", mono = "mono", glide = "glide";
}

class Navig8Processor : public juce::AudioProcessor
{
public:
    Navig8Processor();
    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& l) const override { return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo(); }
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "NAVIG8"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;
    polar::PresetManager presets;
    juce::MidiKeyboardState keyboardState;

    // UI feeds (radar display)
    std::array<std::atomic<float>, navig8::Engine::kVoices> uiLevel, uiNote, uiDrift;
    std::atomic<float> meterL { 0 }, meterR { 0 };
    std::atomic<int> lastNote { -1 };

    static std::vector<polar::Preset> factoryPresets();

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    navig8::Engine engine;
    juce::LinearSmoothedValue<float> vol;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Navig8Processor)
};
