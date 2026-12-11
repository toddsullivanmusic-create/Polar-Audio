#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;
using APF = AudioParameterFloat;

static const StringArray kWaves { "Glass", "Choir", "Organ", "Air", "Brass", "Vox" };

AudioProcessorValueTreeState::ParameterLayout Navig8Processor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    auto pct = [&] (const String& id, const String& name, float def)
    {
        l.add (std::make_unique<APF> (ParameterID { id, 1 }, name, NormalisableRange<float> (0.0f, 1.0f, 0.001f), def,
            AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100.0f)) + " %"; })
                                           .withValueFromStringFunction ([] (const String& s) { return s.getFloatValue() / 100.0f; })));
    };
    auto secs = [&] (const String& id, const String& name, float lo, float hi, float def)
    {
        l.add (std::make_unique<APF> (ParameterID { id, 1 }, name, NormalisableRange<float> (lo, hi, 0.001f, 0.4f), def,
            AudioParameterFloatAttributes().withLabel ("s").withStringFromValueFunction ([] (float v, int) { return v < 1.0f ? String (roundToInt (v * 1000.0f)) + " ms" : String (v, 2) + " s"; })));
    };
    pct (NID::bow, "Bow", 0.8f); pct (NID::analog, "Analog", 0.35f); pct (NID::digital, "Digital", 0.25f);
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { NID::wave, 1 }, "Digital Wave", kWaves, 0));
    pct (NID::spread, "Spread", 0.3f);
    secs (NID::attack, "Attack", 0.002f, 6.0f, 0.6f);
    pct (NID::pressure, "Pressure", 0.5f); pct (NID::drift, "Drift", 0.4f); pct (NID::scoop, "Scoop", 0.4f);
    l.add (std::make_unique<APF> (ParameterID { NID::cutoff, 1 }, "Tone", NormalisableRange<float> (120.0f, 18000.0f, 1.0f, 0.3f), 3500.0f,
        AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction ([] (float v, int) { return v >= 1000.0f ? String (v / 1000.0f, 1) + " kHz" : String (roundToInt (v)) + " Hz"; })));
    pct (NID::reso, "Resonance", 0.15f); pct (NID::envAmt, "Env", 0.3f);
    secs (NID::release, "Release", 0.02f, 10.0f, 1.6f);
    pct (NID::phaser, "Phaser", 0.35f); pct (NID::chorus, "Chorus", 0.35f); pct (NID::tape, "Tape", 0.35f);
    pct (NID::delay, "Delay", 0.18f); pct (NID::space, "Space", 0.4f);
    l.add (std::make_unique<APF> (ParameterID { NID::width, 1 }, "Width", NormalisableRange<float> (0.0f, 2.0f, 0.001f), 1.0f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return v < 0.01f ? String ("Mono") : String (roundToInt (v * 100.0f)) + " %"; })));
    l.add (std::make_unique<APF> (ParameterID { NID::volume, 1 }, "Volume", NormalisableRange<float> (-36.0f, 6.0f, 0.1f), -4.0f,
        AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction ([] (float v, int) { return (v > 0.05f ? "+" : "") + String (v, 1) + " dB"; })));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { NID::mono, 1 }, "Mono", false));
    secs (NID::glide, "Glide", 0.0f, 1.0f, 0.08f);
    return l;
}

// 48 original presets. Every preset sets every parameter; `v` lists the overrides.
std::vector<polar::Preset> Navig8Processor::factoryPresets()
{
    using M = std::map<String, float>;
    auto make = [] (const char* name, M v)
    {
        M d { { NID::bow, .8f }, { NID::analog, .35f }, { NID::digital, .25f }, { NID::wave, 0 }, { NID::spread, .3f },
              { NID::attack, .6f }, { NID::pressure, .5f }, { NID::drift, .4f }, { NID::scoop, .4f },
              { NID::cutoff, 3500 }, { NID::reso, .15f }, { NID::envAmt, .3f }, { NID::release, 1.6f },
              { NID::phaser, .35f }, { NID::chorus, .35f }, { NID::tape, .35f }, { NID::delay, .18f }, { NID::space, .4f },
              { NID::width, 1 }, { NID::volume, -4 }, { NID::mono, 0 }, { NID::glide, .08f } };
        for (auto& kv : v) d[kv.first] = kv.second;
        return polar::Preset { name, d };
    };
    enum { Glass, Choir, Organ, Air, Brass, Vox };
    return {
        // ---- bowed pads: the heart of the instrument
        make ("Night Ferry",          { { NID::attack, .9f }, { NID::phaser, .45f }, { NID::tape, .45f } }),
        make ("Bowed Horizon",        { { NID::attack, 1.4f }, { NID::analog, .2f }, { NID::space, .6f }, { NID::release, 3 } }),
        make ("Harbour Lights",       { { NID::digital, .4f }, { NID::wave, Glass }, { NID::attack, .7f }, { NID::delay, .3f } }),
        make ("Slow Compass",         { { NID::attack, 2.2f }, { NID::drift, .6f }, { NID::phaser, .6f }, { NID::release, 4 } }),
        make ("Fog Signal",           { { NID::cutoff, 1600 }, { NID::tape, .7f }, { NID::pressure, .7f }, { NID::space, .55f } }),
        make ("Northern Drift",       { { NID::drift, .85f }, { NID::chorus, .55f }, { NID::attack, 1.1f } }),
        make ("Lantern Pad",          { { NID::analog, .55f }, { NID::spread, .5f }, { NID::cutoff, 2600 }, { NID::envAmt, .45f } }),
        make ("Glass Meridian",       { { NID::digital, .55f }, { NID::wave, Glass }, { NID::bow, .6f }, { NID::space, .65f }, { NID::delay, .25f } }),
        make ("Tidal Bow",            { { NID::attack, 1.8f }, { NID::pressure, .8f }, { NID::phaser, .5f }, { NID::tape, .5f } }),
        make ("Soft Bearing",         { { NID::cutoff, 2200 }, { NID::phaser, .2f }, { NID::chorus, .5f }, { NID::tape, .25f } }),
        make ("Overpass Bloom",       { { NID::attack, 2.8f }, { NID::space, .8f }, { NID::release, 5 }, { NID::delay, .3f } }),
        make ("Dashboard Glow",       { { NID::tape, .65f }, { NID::phaser, .55f }, { NID::cutoff, 2400 }, { NID::drift, .55f } }),
        make ("Late Train",           { { NID::attack, 1.2f }, { NID::tape, .8f }, { NID::cutoff, 1900 }, { NID::space, .5f } }),
        make ("Midnight Radar",       { { NID::digital, .35f }, { NID::wave, Vox }, { NID::phaser, .7f }, { NID::delay, .35f } }),
        make ("Long Exposure",        { { NID::attack, 4.0f }, { NID::release, 7 }, { NID::space, .9f }, { NID::drift, .5f } }),
        make ("Dream Navigation",     { { NID::digital, .3f }, { NID::wave, Choir }, { NID::attack, 1.5f }, { NID::phaser, .5f }, { NID::space, .7f } }),
        // ---- guitar-synth leads & mono lines
        make ("Scooped Lead",         { { NID::mono, 1 }, { NID::scoop, .75f }, { NID::attack, .08f }, { NID::glide, .09f }, { NID::delay, .32f }, { NID::cutoff, 4200 } }),
        make ("Bent Signal",          { { NID::mono, 1 }, { NID::scoop, 1.0f }, { NID::attack, .12f }, { NID::pressure, .7f }, { NID::phaser, .5f } }),
        make ("Pilot Lead",           { { NID::mono, 1 }, { NID::analog, .5f }, { NID::attack, .03f }, { NID::glide, .14f }, { NID::envAmt, .5f }, { NID::cutoff, 2800 } }),
        make ("Cassette Pilot",       { { NID::mono, 1 }, { NID::tape, .85f }, { NID::scoop, .6f }, { NID::attack, .15f }, { NID::cutoff, 2400 } }),
        make ("Radio Mast",           { { NID::mono, 1 }, { NID::digital, .45f }, { NID::wave, Vox }, { NID::attack, .05f }, { NID::delay, .4f } }),
        make ("Waypoint",             { { NID::mono, 1 }, { NID::attack, .35f }, { NID::scoop, .55f }, { NID::space, .55f }, { NID::glide, .2f } }),
        // ---- analog palette
        make ("Analog Atlas",         { { NID::bow, .3f }, { NID::analog, .85f }, { NID::digital, 0 }, { NID::spread, .55f }, { NID::envAmt, .4f } }),
        make ("Warm Cartography",     { { NID::bow, .45f }, { NID::analog, .75f }, { NID::cutoff, 1900 }, { NID::attack, .9f }, { NID::tape, .45f } }),
        make ("Lowland Bass",         { { NID::mono, 1 }, { NID::bow, .4f }, { NID::analog, .9f }, { NID::digital, 0 }, { NID::attack, .005f }, { NID::cutoff, 700 }, { NID::envAmt, .55f }, { NID::release, .25f }, { NID::space, .08f }, { NID::delay, 0 }, { NID::scoop, .15f } }),
        make ("Sub Coast",            { { NID::mono, 1 }, { NID::bow, .2f }, { NID::analog, 1.0f }, { NID::attack, .01f }, { NID::cutoff, 420 }, { NID::reso, .35f }, { NID::release, .3f }, { NID::space, .05f }, { NID::delay, 0 }, { NID::phaser, 0 } }),
        make ("Brass Beacon",         { { NID::bow, .5f }, { NID::analog, .5f }, { NID::digital, .45f }, { NID::wave, Brass }, { NID::attack, .15f }, { NID::envAmt, .55f } }),
        make ("Polysynth Coastline",  { { NID::bow, .35f }, { NID::analog, .8f }, { NID::spread, .7f }, { NID::chorus, .6f }, { NID::attack, .25f } }),
        // ---- digital palette
        make ("Glass Atlas",          { { NID::bow, .35f }, { NID::digital, .85f }, { NID::wave, Glass }, { NID::attack, .02f }, { NID::release, 2.2f }, { NID::envAmt, .2f } }),
        make ("Choir of Satellites",  { { NID::bow, .5f }, { NID::digital, .75f }, { NID::wave, Choir }, { NID::attack, 1.0f }, { NID::space, .7f } }),
        make ("Organ Lighthouse",     { { NID::bow, .25f }, { NID::digital, .85f }, { NID::wave, Organ }, { NID::attack, .03f }, { NID::phaser, .55f }, { NID::scoop, .1f } }),
        make ("Digital Shoreline",    { { NID::bow, .45f }, { NID::digital, .7f }, { NID::wave, Air }, { NID::attack, .8f }, { NID::delay, .35f } }),
        make ("Vox Buoy",             { { NID::bow, .4f }, { NID::digital, .75f }, { NID::wave, Vox }, { NID::attack, .4f }, { NID::chorus, .55f } }),
        make ("Air Corridor",         { { NID::bow, .6f }, { NID::digital, .6f }, { NID::wave, Air }, { NID::attack, 2.0f }, { NID::space, .8f } }),
        // ---- keys & plucks
        make ("Bowed Keys",           { { NID::attack, .015f }, { NID::release, 1.2f }, { NID::envAmt, .45f }, { NID::digital, .35f }, { NID::wave, Glass } }),
        make ("Tide Pluck",           { { NID::attack, .004f }, { NID::release, .7f }, { NID::envAmt, .7f }, { NID::cutoff, 1500 }, { NID::delay, .35f }, { NID::scoop, .2f } }),
        make ("Paper Map Keys",       { { NID::attack, .01f }, { NID::analog, .45f }, { NID::release, .9f }, { NID::tape, .55f }, { NID::cutoff, 2400 } }),
        make ("Lighthouse EP",        { { NID::bow, .5f }, { NID::digital, .6f }, { NID::wave, Organ }, { NID::attack, .006f }, { NID::release, 1.4f }, { NID::chorus, .5f }, { NID::tape, .4f } }),
        // ---- textures
        make ("Static Weather",       { { NID::pressure, 1.0f }, { NID::tape, .9f }, { NID::attack, 1.5f }, { NID::cutoff, 3000 }, { NID::space, .6f } }),
        make ("Deep Sonar",           { { NID::cutoff, 900 }, { NID::reso, .45f }, { NID::attack, 2.5f }, { NID::delay, .45f }, { NID::space, .75f } }),
        make ("Underwater Signal",    { { NID::cutoff, 1100 }, { NID::tape, .75f }, { NID::chorus, .6f }, { NID::drift, .7f }, { NID::attack, 1.0f } }),
        make ("Ghost Harbour",        { { NID::bow, .9f }, { NID::analog, .1f }, { NID::attack, 3.0f }, { NID::release, 6 }, { NID::space, .85f }, { NID::phaser, .5f } }),
        make ("Low Orbit",            { { NID::cutoff, 1400 }, { NID::analog, .55f }, { NID::drift, .75f }, { NID::attack, 2.0f }, { NID::width, 1.6f } }),
        make ("Sea Glass",            { { NID::digital, .5f }, { NID::wave, Glass }, { NID::tape, .55f }, { NID::delay, .3f }, { NID::attack, .5f } }),
        make ("Morning Fog",          { { NID::attack, 2.4f }, { NID::cutoff, 2000 }, { NID::chorus, .55f }, { NID::space, .7f } }),
        make ("Cloud Bearing",        { { NID::digital, .4f }, { NID::wave, Air }, { NID::drift, .6f }, { NID::attack, 1.6f }, { NID::phaser, .4f }, { NID::space, .75f } }),
        make ("Slow Rotation",        { { NID::phaser, .85f }, { NID::chorus, .2f }, { NID::attack, 1.2f }, { NID::drift, .5f } }),
        make ("Tape Horizon",         { { NID::tape, 1.0f }, { NID::attack, .8f }, { NID::cutoff, 2200 }, { NID::delay, .25f }, { NID::space, .5f } }),
    };
}

Navig8Processor::Navig8Processor()
    : AudioProcessor (BusesProperties().withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "NAVIG8", createLayout()),
      presets (apvts, "NAVIG8", factoryPresets())
{
    for (auto& a : uiLevel) a.store (0); for (auto& a : uiNote) a.store (60); for (auto& a : uiDrift) a.store (0);
}

void Navig8Processor::prepareToPlay (double sr, int block) { engine.prepare (sr, block); vol.reset (sr, 0.02); }

void Navig8Processor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals nd;
    const int n = buffer.getNumSamples();
    keyboardState.processNextMidiBuffer (midi, 0, n, true);
    auto g = [this] (const String& id) { return apvts.getRawParameterValue (id)->load(); };
    navig8::Params p;
    p.bow = g (NID::bow); p.analog = g (NID::analog); p.digital = g (NID::digital); p.wave = (int) g (NID::wave); p.spread = g (NID::spread);
    p.attack = g (NID::attack); p.pressure = g (NID::pressure); p.drift = g (NID::drift); p.scoop = g (NID::scoop);
    p.cutoff = g (NID::cutoff); p.reso = g (NID::reso); p.envAmt = g (NID::envAmt); p.release = g (NID::release);
    p.phaser = g (NID::phaser); p.chorus = g (NID::chorus); p.tape = g (NID::tape); p.delay = g (NID::delay); p.space = g (NID::space);
    p.width = g (NID::width); p.mono = g (NID::mono) > 0.5f; p.glide = g (NID::glide);
    double bpm = 120.0;
    if (auto* ph = getPlayHead()) if (auto pos = ph->getPosition()) if (auto b = pos->getBpm()) bpm = *b;
    engine.setParams (p, bpm);

    buffer.clear();
    float* L = buffer.getWritePointer (0); float* R = buffer.getWritePointer (1);
    int pos = 0;
    for (const auto meta : midi)
    {
        const int at = jlimit (0, n, meta.samplePosition);
        if (at > pos) { engine.render (L + pos, R + pos, at - pos); pos = at; }
        const auto m = meta.getMessage();
        if (m.isNoteOn()) lastNote.store (m.getNoteNumber());
        engine.handleMidi (m);
    }
    if (pos < n) engine.render (L + pos, R + pos, n - pos);

    vol.setTargetValue (Decibels::decibelsToGain (g (NID::volume)));
    float pl = 0, pr = 0;
    for (int i = 0; i < n; ++i)
    {
        const float v = vol.getNextValue();
        L[i] *= v; R[i] *= v;
        // gentle safety soft-clip above -1 dBFS
        auto soft = [] (float x) { const float a = std::abs (x); return a < 0.89f ? x : std::copysign (0.89f + 0.11f * prism::fastTanh ((a - 0.89f) / 0.11f), x); };
        L[i] = soft (L[i]); R[i] = soft (R[i]);
        pl = jmax (pl, std::abs (L[i])); pr = jmax (pr, std::abs (R[i]));
    }
    if (pl > meterL.load()) meterL.store (pl);
    if (pr > meterR.load()) meterR.store (pr);
    for (int i = 0; i < navig8::Engine::kVoices; ++i)
    {
        const auto& v = engine.voices[(size_t) i];
        uiLevel[(size_t) i].store (v.uiLevel());
        uiNote[(size_t) i].store ((float) v.getNote());
        uiDrift[(size_t) i].store (v.uiDriftCents());
    }
}

void Navig8Processor::getStateInformation (MemoryBlock& dest) { if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, dest); }
void Navig8Processor::setStateInformation (const void* data, int size) { if (auto xml = getXmlFromBinary (data, size)) apvts.replaceState (ValueTree::fromXml (*xml)); }
AudioProcessorEditor* Navig8Processor::createEditor() { return new Navig8Editor (*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Navig8Processor(); }
