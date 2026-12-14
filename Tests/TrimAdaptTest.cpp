// TRIMADAPT verification: measurement accuracy, learn decisions, ride behaviour, role detection, and
// instance linking. Prints PASS/FAIL per check and exits non-zero on any failure.
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();

static int failures = 0;
static void check (bool ok, const juce::String& what, const juce::String& detail)
{
    std::printf ("  %s  %-58s %s\n", ok ? "PASS" : "FAIL", what.toRawUTF8(), detail.toRawUTF8());
    if (! ok) ++failures;
}

static constexpr double kSr = 48000.0;
static constexpr int kBlock = 512;

static std::unique_ptr<TrimAdaptProcessor> make (int channels)
{
    std::unique_ptr<TrimAdaptProcessor> p (dynamic_cast<TrimAdaptProcessor*> (createPluginFilter()));
    juce::AudioProcessor::BusesLayout layout;
    const auto set = channels == 1 ? juce::AudioChannelSet::mono() : juce::AudioChannelSet::stereo();
    layout.inputBuses.add (set); layout.outputBuses.add (set);
    p->setBusesLayout (layout);
    p->setPlayConfigDetails (channels, channels, kSr, kBlock);
    p->prepareToPlay (kSr, kBlock);
    return p;
}
static void setParam (TrimAdaptProcessor& p, const juce::String& id, float v) { auto* prm = p.apvts.getParameter (id); prm->setValueNotifyingHost (prm->convertTo0to1 (v)); }

// feeds `seconds` of signal from gen(t) -> sample; returns max sample-to-sample output step
template <typename Gen>
static float run (TrimAdaptProcessor& p, double seconds, Gen&& gen, double& t)
{
    juce::AudioBuffer<float> buf (p.getTotalNumInputChannels(), kBlock);
    juce::MidiBuffer midi;
    float maxStep = 0, last = 0;
    const int blocks = (int) (seconds * kSr / kBlock);
    for (int b = 0; b < blocks; ++b)
    {
        for (int i = 0; i < kBlock; ++i)
        {
            const float v = gen (t); t += 1.0 / kSr;
            for (int c = 0; c < buf.getNumChannels(); ++c) buf.setSample (c, i, v);
        }
        p.processBlock (buf, midi);
        for (int i = 0; i < kBlock; ++i) { const float o = buf.getSample (0, i); maxStep = juce::jmax (maxStep, std::abs (o - last)); last = o; }
        if (b % 9 == 0) p.syncWithSession();   // the message-thread timer, roughly 10 Hz
    }
    return maxStep;
}

static auto sine (float dbfs, double hz = 997.0)
{
    const float a = juce::Decibels::decibelsToGain (dbfs);
    return [a, hz] (double t) { return a * (float) std::sin (2.0 * juce::MathConstants<double>::pi * hz * t); };
}

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    using namespace trimadapt;
    const int leadVox = roleIndex ("leadvox"), kickIn = roleIndex ("kickin");

    std::printf ("[TRIMADAPT] measurement\n");
    {
        // BS.1770 reference: a 997 Hz sine at 0 dBFS in one channel reads -3.01 LUFS
        Analyzer a; a.prepare (kSr);
        std::vector<float> x ((size_t) kSr * 5);
        for (size_t i = 0; i < x.size(); ++i) x[i] = (float) std::sin (2.0 * juce::MathConstants<double>::pi * 997.0 * (double) i / kSr);
        const float* ch[1] = { x.data() };
        a.startLearning();
        a.process (ch, 1, (int) x.size(), [] {});
        const float l = a.learnLoudness();
        check (std::abs (l - -3.01f) < 0.1f, "K-weighted loudness, 997 Hz sine @ 0 dBFS (ref -3.01 LUFS)", juce::String (l, 2) + " LUFS");
    }

    std::printf ("[TRIMADAPT] learn & hold\n");
    {
        auto p = make (1); setParam (*p, PLID::role, (float) leadVox); p->syncWithSession(); double t = 0;
        p->learn(); run (*p, 24.0, sine (-30.0f), t);
        const float trim = p->link.autoTrim.load();
        check (std::abs (trim - 15.0f) < 0.3f && (Status) p->link.status.load() == Status::Corrected,
               "lead vocal at -33 LUFS -> +15 dB to reach -18", juce::String (trim, 2) + " dB, " + statusText ((Status) p->link.status.load()));
        run (*p, 3.0, sine (-30.0f), t);
        check (std::abs (p->link.applied.load() - 15.0f) < 0.3f, "gain actually applied to the audio", juce::String (p->link.applied.load(), 2) + " dB");
    }
    {
        auto p = make (1); setParam (*p, PLID::role, (float) leadVox); p->syncWithSession(); double t = 0;
        p->learn(); run (*p, 24.0, sine (-15.5f), t);
        check (std::abs (p->link.autoTrim.load()) < 0.01f && (Status) p->link.status.load() == Status::InWindow,
               "lead vocal at -18.5 LUFS is inside +/-1.5 -> no change", juce::String (p->link.autoTrim.load(), 2) + " dB, " + statusText ((Status) p->link.status.load()));
    }
    {
        auto p = make (2); setParam (*p, PLID::role, (float) leadVox); p->syncWithSession(); double t = 0;
        p->learn(); run (*p, 24.0, sine (-30.0f), t);
        check (std::abs (p->link.autoTrim.load() - 12.0f) < 0.3f, "stereo input sums channels (-30 dBFS both sides = -30 LUFS)", juce::String (p->link.autoTrim.load(), 2) + " dB");
    }
    {
        auto p = make (1); setParam (*p, PLID::role, (float) leadVox); p->syncWithSession(); double t = 0;
        p->learn(); run (*p, 24.0, sine (-45.0f), t);
        check (std::abs (p->link.autoTrim.load() - 18.0f) < 0.01f && (Status) p->link.status.load() == Status::OutOfRange,
               "30 dB too quiet -> capped at +18, flagged OUT OF RANGE", juce::String (p->link.autoTrim.load(), 2) + " dB, " + statusText ((Status) p->link.status.load()));
    }
    {
        auto p = make (1); setParam (*p, PLID::role, (float) leadVox); p->syncWithSession(); double t = 0;
        p->learn(); run (*p, 62.0, [] (double) { return 0.0f; }, t);
        check (std::abs (p->link.autoTrim.load()) < 0.01f && (Status) p->link.status.load() == Status::NotEnough,
               "learning on silence never adds gain", juce::String (p->link.autoTrim.load(), 2) + " dB, " + statusText ((Status) p->link.status.load()));
    }

    std::printf ("[TRIMADAPT] drums: typical hit peak with bleed\n");
    {
        auto p = make (1); setParam (*p, PLID::role, (float) kickIn); p->syncWithSession(); double t = 0;
        juce::Random rnd (7);
        const float main = juce::Decibels::decibelsToGain (-20.0f), bleed = juce::Decibels::decibelsToGain (-40.0f);
        auto kick = [&] (double tt)
        {
            const double ph = std::fmod (tt, 0.5);                     // main kick every 500 ms
            const double pb = std::fmod (tt + 0.19, 0.37);             // bleed from other drums
            const float k = main * (float) (std::exp (-ph * 18.0) * std::sin (2.0 * juce::MathConstants<double>::pi * 58.0 * ph + 1.5707963));
            const float b = bleed * (float) (std::exp (-pb * 40.0) * std::sin (2.0 * juce::MathConstants<double>::pi * 190.0 * pb));
            return k + b + (rnd.nextFloat() - 0.5f) * 0.0004f;
        };
        p->learn(); run (*p, 24.0, kick, t);
        const float meas = p->link.measured.load(), trim = p->link.autoTrim.load();
        check (std::abs (meas - -20.0f) < 0.6f, "kick hits peaking -20 dBFS (with -40 dB bleed) measured", juce::String (meas, 2) + " dBFS");
        check (std::abs (trim - 12.0f) < 0.6f, "kick in -> +12 dB to reach -8 dBFS typical hit", juce::String (trim, 2) + " dB");
    }

    std::printf ("[TRIMADAPT] auto ride\n");
    {
        auto p = make (1); setParam (*p, PLID::role, (float) leadVox); setParam (*p, PLID::mode, 1.0f); p->syncWithSession(); double t = 0;
        run (*p, 40.0, sine (-30.0f), t);
        const float a1 = p->link.applied.load();
        const float step = run (*p, 45.0, sine (-24.0f), t);
        const float a2 = p->link.applied.load();
        check (std::abs (a1 - 15.0f) < 0.5f, "ride settles a -33 LUFS vocal to target", juce::String (a1, 2) + " dB");
        check (std::abs (a2 - 9.0f) < 1.6f, "singer gets 6 dB louder -> ride pulls back (within window)", juce::String (a2, 2) + " dB");
        check (step < 0.05f, "no clicks while the gain moves (max sample step)", juce::String (step, 4));
        run (*p, 30.0, [] (double) { return 0.0f; }, t);
        check (std::abs (p->link.applied.load() - a2) < 0.01f && (Status) p->link.status.load() == Status::Waiting, "ride holds still during silence", juce::String (p->link.applied.load(), 2) + " dB");
    }

    std::printf ("[TRIMADAPT] role detection from Logic track names\n");
    {
        const std::pair<const char*, const char*> cases[] = {
            { "Kick In", "kickin" }, { "KICK OUT", "kickout" }, { "Snr Top", "snaretop" }, { "Snare Bot", "snarebot" }, { "Tom 1", "tom1" },
            { "Rack 2", "tom2" }, { "Floor Tom", "tom3" }, { "OH L", "oh" }, { "Hat", "drumacc" }, { "LV1", "leadvox" }, { "Lead Vox 2", "leadvox" },
            { "BGV 3", "vox" }, { "Pastor Lapel", "vox" }, { "EG L", "eg" }, { "AG", "ag" }, { "Keys 1", "keys" }, { "Aux Keys", "auxkeys" },
            { "Synth", "synth" }, { "Bass DI", "bass" }, { "Synth Bass", "synthbass" }, { "Tracks L", "trkmel" }, { "Perc Trk", "trkrhy" },
            { "Pad", "drone" }, { "ProPres", "pres" }, { "Drum TB", "tbdrums" }, { "MD TB", "tbmd" }, { "Keys TB", "tbkeys" }, { "FOH TB", "tbfoh" },
            { "Click", "click" }, { "Guide", "guide" } };
        int ok = 0;
        for (auto& [name, id] : cases)
        {
            const int r = detectRole (name);
            const bool good = r >= 0 && juce::String (roles()[(size_t) r].id) == id;
            if (good) ++ok; else std::printf ("        '%s' -> %s (expected %s)\n", name, r >= 0 ? roles()[(size_t) r].id : "none", id);
        }
        check (ok == (int) std::size (cases), "track names mapped to the right block", juce::String (ok) + "/" + juce::String ((int) std::size (cases)));
    }

    std::printf ("[TRIMADAPT] linked instances\n");
    {
        auto a = make (1), b = make (2), c = make (1);
        check (a->session->count() == 3, "three instances see each other in one session", juce::String (a->session->count()) + " linked");
        juce::AudioProcessor::TrackProperties tp; tp.name = juce::String ("Snr Top");
        b->updateTrackProperties (tp); b->syncWithSession();
        check (juce::String (roles()[(size_t) b->link.resolvedRole.load()].id) == "snaretop", "Logic track name drives Auto role", b->link.getName());
        a->session->learnAll();
        double t = 0;
        for (auto* p : { a.get(), b.get(), c.get() }) run (*p, 0.2, sine (-30.0f), t);
        bool all = true; for (auto* p : { a.get(), b.get(), c.get() }) all &= (Status) p->link.status.load() == Status::Learning;
        check (all, "LEARN ALL from one instance starts every instance", "");
        // template edit from one instance re-targets the others
        auto tm = a->session->getTemplate(); tm.settings[(size_t) roleIndex ("snaretop")].target = -10.0f; a->session->setTemplate (tm);
        b->syncWithSession();
        check (std::abs (b->link.target.load() - -10.0f) < 0.01f, "template edit propagates to linked instances", juce::String (b->link.target.load(), 1));
        const auto csv = a->session->gainSheetCSV();
        check (juce::StringArray::fromLines (csv.trim()).size() == 4, "gain sheet lists every input", juce::String (juce::StringArray::fromLines (csv.trim()).size() - 1) + " rows");
    }

    std::printf ("[TRIMADAPT] service features\n");
    {
        auto p = make (1); setParam (*p, PLID::role, (float) leadVox); p->syncWithSession(); double t = 0;
        p->session->armAll (true);
        run (*p, 3.0, [] (double) { return 0.0f; }, t);
        check ((Status) p->link.status.load() == Status::Armed, "Auto-Learn waits in silence (armed)", statusText ((Status) p->link.status.load()));
        run (*p, 24.0, sine (-30.0f), t);
        check (std::abs (p->link.autoTrim.load() - 15.0f) < 0.3f && ! p->link.armed.load(), "Auto-Learn starts on first signal and locks the trim", juce::String (p->link.autoTrim.load(), 2) + " dB");

        setParam (*p, PLID::compare, 1.0f);
        run (*p, 0.5, sine (-30.0f), t);
        check (std::abs (p->link.applied.load()) < 0.05f, "Compare plays the raw board gain", juce::String (p->link.applied.load(), 2) + " dB");
        setParam (*p, PLID::compare, 0.0f);
        run (*p, 0.5, sine (-30.0f), t);
        check (std::abs (p->link.applied.load() - 15.0f) < 0.3f, "Compare off returns to the locked gain", juce::String (p->link.applied.load(), 2) + " dB");

        p->session->setLocked (true);
        setParam (*p, PLID::mode, 2.0f); setParam (*p, PLID::trim, 6.0f); p->learn(); p->resetLearning();
        run (*p, 3.0, sine (-20.0f), t);
        check (std::abs (p->link.applied.load() - 15.0f) < 0.3f, "Service lock: mode, trim, learn and reset cannot move the gain", juce::String (p->link.applied.load(), 2) + " dB");
        p->session->setLocked (false);
        setParam (*p, PLID::mode, 0.0f); setParam (*p, PLID::trim, 0.0f);

        run (*p, 0.2, [] (double tt) { return (float) std::sin (2.0 * juce::MathConstants<double>::pi * 100.0 * tt); }, t);
        check (p->link.clippedRecently(), "a clipping preamp is flagged", "");
    }

    std::printf ("[TRIMADAPT] %s (%d failure%s)\n", failures == 0 ? "ALL GOOD" : "PROBLEMS", failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
