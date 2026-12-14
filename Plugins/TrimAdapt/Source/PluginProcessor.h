#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Analyzer.h"
#include "Session.h"

namespace PLID
{
static const juce::String role = "role", mode = "mode", trim = "trim", compare = "compare";
}

class TrimAdaptProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    enum Mode { LearnHold = 0, AutoRide = 1, Manual = 2 };

    TrimAdaptProcessor();
    ~TrimAdaptProcessor() override;

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "TRIMADAPT"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;
    void updateTrackProperties (const TrackProperties&) override;

    // actions (message thread)
    void learn()          { link.learnRequest.store (true); }
    void resetLearning()  { link.resetRequest.store (true); }
    void setNameOverride (const juce::String& n) { nameOverride = n.trim(); syncWithSession(); }
    juce::String displayName() const;
    juce::String hostTrackName() const { const juce::SpinLock::ScopedLockType l (trackLock); return trackName; }

    // pulls template settings, applies requests from other instances (also called by tests)
    void syncWithSession();

    juce::AudioProcessorValueTreeState apvts;
    juce::SharedResourcePointer<trimadapt::Session> session;
    trimadapt::ChannelLink link;

    // UI history (one point per 100 ms): raw live level and result level
    static constexpr int kHistory = 600;
    std::array<float, kHistory> histRaw {}, histOut {};
    std::atomic<int> histWrite { 0 };
    std::atomic<float> outPeak { 0 }, inPeak { 0 };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void timerCallback() override { syncWithSession(); }
    void onHop();
    void decide (float measured);
    float p (const juce::String& id) const { return apvts.getRawParameterValue (id)->load(); }

    trimadapt::Analyzer analyzer;
    double sr = 48000;

    // settings for the resolved role, published by syncWithSession() for the audio thread
    std::atomic<int> sMetric { 0 };
    std::atomic<float> sTarget { -20.0f }, sTol { 1.5f }, sRange { 18.0f }, sLearnSec { 20.0f };
    std::atomic<bool> reevaluate { false };
    int lastRole = -99, lastVersion = -1;

    // audio-thread state
    float autoTarget = 0.0f, autoCurrent = 0.0f, gainDb = 0.0f;
    float measLoud = -120.0f, measHit = -120.0f; bool validLoud = false, validHit = false;
    int hopCounter = 0;
    bool lastCompare = false, wasLocked = false;
    float frozenTarget = 0.0f, lastNormal = 0.0f;
    trimadapt::Status status = trimadapt::Status::Ready;
    std::atomic<bool> restoredPending { false };
    std::atomic<float> restoredAuto { 0 }, restoredLoud { -120 }, restoredHit { -120 };
    std::atomic<int> restoredFlags { 0 }, restoredStatus { 0 };

    juce::String trackName, nameOverride;
    mutable juce::SpinLock trackLock;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TrimAdaptProcessor)
};
