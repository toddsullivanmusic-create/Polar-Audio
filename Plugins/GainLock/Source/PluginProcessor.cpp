#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;
using namespace gainlock;

AudioProcessorValueTreeState::ParameterLayout GainLockProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { PLID::role, 1 }, "Role", roleNames(), 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { PLID::mode, 1 }, "Mode", StringArray { "Learn & Hold", "Auto Ride", "Manual" }, 0));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { PLID::trim, 1 }, "Manual Trim", NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f,
        AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction ([] (float v, int) { return (v > 0.05f ? "+" : "") + String (v, 1) + " dB"; })));
    return l;
}

GainLockProcessor::GainLockProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true).withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "GAINLOCK", createLayout())
{
    session->add (&link);
    for (auto& h : histRaw) h = -120.0f;
    for (auto& h : histOut) h = -120.0f;
    syncWithSession();
    startTimerHz (10);
}

GainLockProcessor::~GainLockProcessor()
{
    stopTimer();
    session->remove (&link);
}

bool GainLockProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    return in == out && (out == AudioChannelSet::mono() || out == AudioChannelSet::stereo());
}

void GainLockProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    analyzer.prepare (sampleRate);
    hopCounter = 0;
}

juce::String GainLockProcessor::displayName() const
{
    if (nameOverride.isNotEmpty()) return nameOverride;
    const auto t = hostTrackName();
    return t.isNotEmpty() ? t : String ("Input");
}

void GainLockProcessor::updateTrackProperties (const TrackProperties& props)
{
    {
        const SpinLock::ScopedLockType l (trackLock);
        trackName = props.name;
    }
    if (MessageManager::getInstanceWithoutCreating() != nullptr && MessageManager::getInstance()->isThisTheMessageThread()) syncWithSession();
}

// ------------------------------------------------------------------------------------------------
// Message thread: template lookup, auto role detection, requests from other instances' editors
// ------------------------------------------------------------------------------------------------
void GainLockProcessor::syncWithSession()
{
    auto setParam = [this] (const String& id, float v) { if (auto* prm = apvts.getParameter (id)) { prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 (v)); prm->endChangeGesture(); } };
    const int rr = link.roleRequest.exchange (-1);
    if (rr >= 0) setParam (PLID::role, (float) rr);
    const int mr = link.modeRequest.exchange (-1);
    if (mr >= 0) setParam (PLID::mode, (float) mr);

    link.setName (displayName());
    const int role = (int) p (PLID::role);
    int resolved = role;
    if (role == 0)
    {
        const int d = detectRole (displayName());
        resolved = d >= 0 ? d : roleIndex ("custom");
    }
    const int ver = session->templateVersion();
    if (resolved != lastRole || ver != lastVersion)
    {
        const auto st = session->setting (resolved);
        sMetric.store ((int) st.metric); sTarget.store (st.target); sTol.store (st.tolerance); sRange.store (st.range); sLearnSec.store (st.learnSec);
        link.metric.store ((int) st.metric); link.target.store (st.target); link.tolerance.store (st.tolerance);
        if (lastRole != -99) reevaluate.store (true);
        lastRole = resolved; lastVersion = ver;
    }
    link.role.store (role);
    link.resolvedRole.store (resolved);
    link.mode.store ((int) p (PLID::mode));
}

// ------------------------------------------------------------------------------------------------
// Audio thread
// ------------------------------------------------------------------------------------------------
void GainLockProcessor::decide (float measured)
{
    const float target = sTarget.load(), tol = sTol.load(), range = sRange.load();
    const float err = target - measured;
    if (std::abs (err) <= tol) { autoTarget = 0.0f; status = Status::InWindow; }
    else if (std::abs (err) > range) { autoTarget = jlimit (-range, range, err); status = Status::OutOfRange; }
    else { autoTarget = err; status = Status::Corrected; }
}

void GainLockProcessor::onHop()
{
    const int mode = (int) p (PLID::mode);
    const bool loud = sMetric.load() == 0;

    // history for the UI (raw live level vs result)
    const float liveRaw = loud ? analyzer.momentary : analyzer.lastHopPeakDb;
    const int hw = histWrite.load();
    histRaw[(size_t) hw] = liveRaw;
    histOut[(size_t) hw] = liveRaw > -100.0f ? liveRaw + gainDb : -120.0f;
    histWrite.store ((hw + 1) % kHistory);
    link.live.store (liveRaw);

    if (analyzer.isLearning())
    {
        const int need = juce::jmax (10, (int) (sLearnSec.load() * 10.0f));
        const int hops = analyzer.learnHopCount();
        int usedL = 0, usedP = 0;
        // check every second (sorting hits is cheap, but no need to do it 10x/s)
        if (hops % 10 == 0 || hops >= need)
        {
            const float l = analyzer.learnLoudness (&usedL);
            const float h = analyzer.learnTypicalHit (&usedP);
            const bool enough = loud ? usedL >= 30 : usedP >= 6;
            link.measured.store (loud ? l : h);
            if ((hops >= need && enough) || hops >= juce::jmax (need * 3, 600))
            {
                analyzer.stopLearning();
                validLoud = usedL >= 30; validHit = usedP >= 6;
                if (validLoud) measLoud = l;
                if (validHit) measHit = h;
                if (enough) decide (loud ? l : h);
                else status = Status::NotEnough;
            }
        }
        link.progress.store (jlimit (0.0f, 1.0f, (float) hops / (float) need));
    }
    else if (mode == AutoRide && ++hopCounter >= 10)
    {
        hopCounter = 0;
        int used = 0;
        const float m = loud ? analyzer.rideLoudness (&used) : analyzer.rideTypicalHit (&used);
        const bool enough = loud ? used >= 20 : used >= 4;
        const bool active = loud ? analyzer.sinceActive < 20 : analyzer.sinceHit < 40;
        if (enough && active)
        {
            if (loud) { measLoud = m; validLoud = true; } else { measHit = m; validHit = true; }
            const float target = sTarget.load(), tol = sTol.load(), range = sRange.load();
            if (std::abs (m + autoTarget - target) > tol) autoTarget = jlimit (-range, range, target - m);
            status = std::abs (target - m) > range ? Status::OutOfRange : Status::Riding;
        }
        else status = Status::Waiting;
    }
}

void GainLockProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals nd;
    const int n = buffer.getNumSamples(), numCh = buffer.getNumChannels();
    if (n == 0) return;

    if (restoredPending.exchange (false))
    {
        autoTarget = autoCurrent = restoredAuto.load();
        measLoud = restoredLoud.load(); measHit = restoredHit.load();
        validLoud = (restoredFlags.load() & 1) != 0; validHit = (restoredFlags.load() & 2) != 0;
        status = (Status) restoredStatus.load();
    }
    if (link.resetRequest.exchange (false))
    {
        analyzer.stopLearning(); autoTarget = 0; validLoud = validHit = false; measLoud = measHit = -120.0f; status = Status::Ready;
        link.progress.store (0); link.measuredValid.store (false);
    }
    if (link.learnRequest.exchange (false)) { analyzer.startLearning(); status = Status::Learning; link.progress.store (0); }

    const int mode = (int) p (PLID::mode);
    const bool loud = sMetric.load() == 0;
    if (reevaluate.exchange (false) && ! analyzer.isLearning() && mode == LearnHold)
    {
        if (loud && validLoud) decide (measLoud);
        else if (! loud && validHit) decide (measHit);
        else if (status != Status::Ready) status = Status::NotEnough;
    }

    // analyse the raw input (before any gain)
    float inPk = 0;
    for (int c = 0; c < numCh; ++c) inPk = jmax (inPk, buffer.getMagnitude (c, 0, n));
    analyzer.process (buffer.getArrayOfReadPointers(), numCh, n, [this] { onHop(); });

    // apply gain: auto (unless Manual) + manual trim, glided so corrections are never heard as a jump
    const float target = (mode == Manual ? 0.0f : autoTarget) + p (PLID::trim);
    const float rate = (mode == AutoRide ? 1.5f : 12.0f) / (float) sr;   // dB per sample
    const float startDb = gainDb;
    const float delta = jlimit (-rate * (float) n, rate * (float) n, target - gainDb);
    gainDb += delta;
    const float g0 = Decibels::decibelsToGain (startDb), g1 = Decibels::decibelsToGain (gainDb);
    for (int c = 0; c < numCh; ++c) buffer.applyGainRamp (c, 0, n, g0, g1);
    autoCurrent = mode == Manual ? 0.0f : autoTarget;

    float outPk = 0;
    for (int c = 0; c < numCh; ++c) outPk = jmax (outPk, buffer.getMagnitude (c, 0, n));
    if (inPk > inPeak.load()) inPeak.store (inPk);
    if (outPk > outPeak.load()) outPeak.store (outPk);

    // publish
    const Status shown = mode == Manual && ! analyzer.isLearning() ? Status::Manual : status;
    link.status.store ((int) shown);
    link.applied.store (gainDb);
    link.autoTrim.store (autoCurrent);
    link.peak.store (Decibels::gainToDecibels (inPk, -120.0f));
    if (! analyzer.isLearning())
    {
        const bool v = loud ? validLoud : validHit;
        link.measuredValid.store (v);
        if (v) link.measured.store (loud ? measLoud : measHit);
    }
}

// ------------------------------------------------------------------------------------------------
void GainLockProcessor::getStateInformation (MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("autoTrim", link.autoTrim.load(), nullptr);
    state.setProperty ("measLoud", measLoud, nullptr);
    state.setProperty ("measHit", measHit, nullptr);
    state.setProperty ("valid", (validLoud ? 1 : 0) | (validHit ? 2 : 0), nullptr);
    state.setProperty ("status", link.status.load(), nullptr);
    state.setProperty ("nameOverride", nameOverride, nullptr);
    state.removeChild (state.getChildWithName ("GAINLOCK_TEMPLATE"), nullptr);
    state.appendChild (session->getTemplate().toTree(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void GainLockProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (! xml) return;
    auto state = ValueTree::fromXml (*xml);
    const auto t = state.getChildWithName ("GAINLOCK_TEMPLATE");
    if (t.isValid()) session->adoptIfFirst (Template::fromTree (t));
    restoredAuto.store ((float) state.getProperty ("autoTrim", 0.0f));
    restoredLoud.store ((float) state.getProperty ("measLoud", -120.0f));
    restoredHit.store ((float) state.getProperty ("measHit", -120.0f));
    restoredFlags.store ((int) state.getProperty ("valid", 0));
    int st = (int) state.getProperty ("status", 0);
    if (st == (int) Status::Learning) st = (int) Status::Ready;
    restoredStatus.store (st);
    restoredPending.store (true);
    nameOverride = state.getProperty ("nameOverride").toString();
    state.removeChild (t, nullptr);
    apvts.replaceState (state);
    lastRole = -99;
    syncWithSession();
}

AudioProcessorEditor* GainLockProcessor::createEditor() { return new GainLockEditor (*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new GainLockProcessor(); }
