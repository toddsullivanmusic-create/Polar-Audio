#pragma once
#include "DSP/Primitives.h"   // PRISM's Hermite delay, TPT filter, noise, pitch shifter
#include "ReverbEngine.h"     // AURA's FDN reverb
#include <juce_audio_basics/juce_audio_basics.h>

// NAVIG8 — a bowed guitar-synth engine. Everything is synthesised; there are no samples.
//
// Per voice:
//   BOW      a continuously-excited waveguide string: a band-limited saw plus band-passed "rosin" noise
//            drives a tuned delay loop with a damping filter, which is what gives a bowed string its
//            harmonic richness and breathy edge. The amp envelope swells like a bow stroke.
//   ANALOG   two detuned PolyBLEP saws and a sub square (warm poly-synth layer)
//   DIGITAL  band-limited single-cycle wavetables (glass, choir, organ, air, brass, vox) for the crisp
//            late-80s digital colour
//   Guitar-synth behaviour: every note starts slightly flat and scoops up to pitch (the way a pitch
//   tracker catches a string), and every voice drifts slowly on its own.
// Global FX in the classic order: phaser -> chorus -> cassette tape -> delay -> space.
namespace navig8
{
using namespace prism;

struct Params
{
    float bow = 0.8f, analog = 0.35f, digital = 0.25f; int wave = 0; float spread = 0.3f;
    float attack = 0.6f, pressure = 0.5f, drift = 0.4f, scoop = 0.4f;
    float cutoff = 3500.0f, reso = 0.15f, envAmt = 0.3f, release = 1.6f;
    float phaser = 0.35f, chorus = 0.35f, tape = 0.35f, delay = 0.18f, space = 0.4f, width = 1.0f;
    bool mono = false; float glide = 0.08f;
};

// ------------------------------------------------------------------------------------------------
// Band-limited wavetables: one table per octave, harmonics capped below Nyquist
// ------------------------------------------------------------------------------------------------
class WaveBank
{
public:
    static constexpr int kWaves = 6, kTables = 11, N = 2048;

    void build (double sr)
    {
        for (int w = 0; w < kWaves; ++w)
            for (int k = 0; k < kTables; ++k)
            {
                auto& t = tables[w][k];
                t.assign (N + 1, 0.0f);
                const float maxF = 20.0f * std::pow (2.0f, (float) (k + 1));
                const int nh = juce::jlimit (1, 200, (int) (sr * 0.45 / maxF));
                for (int h = 1; h <= nh; ++h)
                {
                    const float a = amp (w, h);
                    if (a < 1.0e-4f) continue;
                    for (int i = 0; i < N; ++i) t[(size_t) i] += a * std::sin (2.0f * kPi * (float) h * (float) i / (float) N);
                }
                float pk = 1.0e-6f; for (int i = 0; i < N; ++i) pk = juce::jmax (pk, std::abs (t[(size_t) i]));
                for (auto& v : t) v /= pk;
                t[N] = t[0];
            }
    }

    static int tableFor (float freq)
    {
        const int k = (int) std::ceil (std::log2 (juce::jmax (20.0f, freq) / 20.0f)) - 1;
        return juce::jlimit (0, kTables - 1, k);
    }

    inline float read (int wave, int table, float phase) const
    {
        const auto& t = tables[wave][table];
        const float p = phase * (float) N;
        const int i = (int) p; const float f = p - (float) i;
        return t[(size_t) i] + f * (t[(size_t) i + 1] - t[(size_t) i]);
    }

    static float amp (int w, int h)
    {
        const float fh = (float) h;
        auto g = [] (float x, float c, float s) { return std::exp (-0.5f * (x - c) * (x - c) / (s * s)); };
        switch (w)
        {
            case 0: { // Glass: sparse, bright, bell-like partial set
                static const float a[17] = { 0, 1.0f, 0.45f, 0.05f, 0.6f, 0.08f, 0.3f, 0.0f, 0.45f, 0.0f, 0.1f, 0.0f, 0.22f, 0.0f, 0.0f, 0.0f, 0.25f };
                return h <= 16 ? a[h] : 0.015f / fh; }
            case 1:   // Choir: "aah" formants (F1 ~700, F2 ~1200, F3 ~2600 Hz at 220 Hz)
                return std::pow (fh, -0.9f) * (0.25f + 1.2f * g (fh, 3.2f, 1.2f) + 0.8f * g (fh, 5.5f, 1.6f) + 0.45f * g (fh, 11.8f, 2.5f));
            case 2: { // Organ: drawbar registration 8' 4' 2 2/3' 2' 1 3/5' 1'
                switch (h) { case 1: return 1.0f; case 2: return 0.75f; case 3: return 0.55f; case 4: return 0.45f; case 5: return 0.18f; case 6: return 0.22f; case 8: return 0.2f; default: return 0.0f; } }
            case 3:   // Air: soft, mostly fundamental
                return h == 1 ? 1.0f : (h == 2 ? 0.22f : (h == 3 ? 0.07f : 0.01f / (fh * fh)));
            case 4:   // Brass: saw with a formant bump
                return (1.0f / fh) * (0.7f + 0.9f * g (fh, 6.0f, 2.5f));
            default:  // Vox pulse: 25 % pulse spectrum
                return std::abs (std::sin (kPi * fh * 0.25f)) / fh;
        }
    }

private:
    std::vector<float> tables[kWaves][kTables];
};

// ------------------------------------------------------------------------------------------------
struct Env
{
    enum Stage { Idle, Attack, Decay, Sustain, Release } stage = Idle;
    float v = 0, a = 0.5f, d = 1.0f, s = 0.8f, r = 1.0f; double sr = 44100;
    void on() { stage = Attack; }
    void off() { if (stage != Idle) stage = Release; }
    inline float next()
    {
        auto c = [this] (float secs) { return 1.0f - std::exp (-1.0f / (juce::jmax (0.001f, secs) * (float) sr)); };
        switch (stage)
        {
            case Attack:  v += c (a * 0.5f) * (1.15f - v); if (v >= 1.0f) { v = 1.0f; stage = Decay; } break;
            case Decay:   v += c (d) * (s - v); if (std::abs (v - s) < 1.0e-3f) stage = Sustain; break;
            case Sustain: v = s; break;
            case Release: v += c (r * 0.4f) * (0.0f - v); if (v < 1.0e-4f) { v = 0; stage = Idle; } break;
            default: break;
        }
        return v;
    }
};

inline float polyblep (float t, float dt)
{
    if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}

// ------------------------------------------------------------------------------------------------
class Voice
{
public:
    void prepare (double rate, const WaveBank* bank)
    {
        sr = rate; waves = bank;
        string.prepare ((int) (rate / 25.0) + 16);
        amp.sr = rate; fenv.sr = rate;
        rnd.s = (juce::uint32) (reinterpret_cast<std::uintptr_t> (this) & 0xffffffff) | 1u;
    }

    void start (int midiNote, float velocity, const Params& p, float fromFreq)
    {
        note = midiNote; vel = velocity; active = true;
        target = (float) juce::MidiMessage::getMidiNoteInHertz (midiNote);
        cur = (p.mono && fromFreq > 0) ? fromFreq : target;
        // guitar-synth pitch catch: start flat and scoop up
        scoopSemis = p.scoop * (1.1f + 0.5f * rnd.uni());
        scoopLen = (0.035f + p.scoop * 0.16f) * (float) sr; scoopT = 0;
        amp.a = p.attack * (0.85f + 0.3f * (1.0f - velocity)); amp.d = 1.2f; amp.s = 0.88f; amp.r = p.release;
        fenv.a = juce::jmax (0.01f, p.attack * 0.8f); fenv.d = 1.4f + p.attack; fenv.s = 0.45f; fenv.r = p.release;
        if (amp.stage == Env::Idle || ! p.mono) { amp.v = 0; fenv.v = 0; string.clear(); dampZ = 0; }
        amp.on(); fenv.on();
        pan = (rnd.uni() - 0.5f) * 0.6f;
        for (auto& ph : anaPh) ph = rnd.uni();
    }
    void release() { amp.off(); fenv.off(); }
    bool isActive() const { return active; }
    bool isReleasing() const { return amp.stage == Env::Release; }
    int getNote() const { return note; }
    float currentFreq() const { return cur; }
    juce::uint32 age = 0;

    // UI snapshot
    float uiLevel() const { return active ? amp.v * (0.4f + 0.6f * vel) : 0.0f; }
    float uiDriftCents() const { return driftCents; }

    inline void render (const Params& p, float bend, float commonDrift, float& outL, float& outR)
    {
        if (! active) return;
        ++age;
        // pitch: glide, scoop, drift, bend
        cur += (target - cur) * (p.mono && p.glide > 0.001f ? 1.0f - std::exp (-1.0f / (p.glide * (float) sr)) : 1.0f);
        float scoop = 0.0f;
        if (scoopT < scoopLen) { const float t = scoopT / scoopLen; scoop = -scoopSemis * (1.0f - t) * (1.0f - t); scoopT += 1.0f; }
        if (rnd.uni() < 1.2f / (float) sr) driftTarget = rnd.next();
        driftWalk += 0.00002f * (driftTarget - driftWalk) * 48000.0f / (float) sr;
        driftCents = p.drift * (16.0f * driftWalk + 5.0f * commonDrift);
        const float f = cur * std::pow (2.0f, (scoop + bend) / 12.0f + driftCents / 1200.0f);
        const float dt = f / (float) sr;

        // BOW: saw + rosin noise exciting a tuned waveguide string
        bowPh += dt; if (bowPh >= 1.0f) bowPh -= 1.0f;
        const float saw = (2.0f * bowPh - 1.0f) - polyblep (bowPh, dt);
        float n = rnd.next();
        noiseLP += (n - noiseLP) * juce::jmin (1.0f, f * (6.0f + p.pressure * 10.0f) * 6.2832f / (float) sr);
        noiseHP += (noiseLP - noiseHP) * juce::jmin (1.0f, f * 0.8f * 6.2832f / (float) sr);
        const float rosin = (noiseLP - noiseHP) * (0.6f + 1.6f * p.pressure);
        const float exc = (saw * 0.55f + rosin) * 0.22f;
        const float period = juce::jlimit (3.0f, string.maxDelay(), (float) sr / f - 0.6f);
        const float damp = juce::jmin (0.98f, f * (3.0f + p.pressure * 16.0f) * 6.2832f / (float) sr);
        const float g = 0.985f - 0.02f * (1.0f - p.pressure);
        dampZ += (string.read (period) - dampZ) * damp;
        const float y = exc + g * dampZ;
        string.push (fastTanh (y));
        const float bowOut = y * (1.0f - g) * 21.0f;   // level-matched to the analog and digital layers

        // ANALOG: two detuned saws + sub square
        const float det = p.spread * 0.012f;
        float ana = 0.0f;
        const float ratios[3] = { 1.0f + det, 1.0f - det, 0.5f };
        for (int k = 0; k < 3; ++k)
        {
            const float d2 = dt * ratios[k];
            anaPh[k] += d2; if (anaPh[k] >= 1.0f) anaPh[k] -= 1.0f;
            if (k < 2) ana += (2.0f * anaPh[k] - 1.0f) - polyblep (anaPh[k], d2);
            else { float sq = anaPh[k] < 0.5f ? 1.0f : -1.0f; sq += polyblep (anaPh[k], d2); float t2 = anaPh[k] + 0.5f; if (t2 >= 1.0f) t2 -= 1.0f; sq -= polyblep (t2, d2); ana += sq * 0.45f; }
        }

        // DIGITAL: band-limited wavetable
        digPh += dt; if (digPh >= 1.0f) digPh -= 1.0f;
        const float dig = waves->read (juce::jlimit (0, WaveBank::kWaves - 1, p.wave), WaveBank::tableFor (f), digPh);

        float x = bowOut * p.bow + ana * p.analog * 0.32f + dig * p.digital * 0.55f;

        // filter with envelope + key tracking
        const float fe = fenv.next();
        const float fc = p.cutoff * std::pow (2.0f, fe * p.envAmt * 4.5f) * std::pow (2.0f, (float) (note - 60) / 24.0f) * (0.75f + 0.35f * vel);
        filt.set (juce::jmin (fc, (float) sr * 0.45f), 0.6f + p.reso * 7.5f, sr);
        x = filt.lp (x);

        const float a = amp.next();
        if (amp.stage == Env::Idle) { active = false; return; }
        const float o = x * a * (0.35f + 0.65f * vel);
        outL += o * (0.5f - pan * 0.5f) * 1.4142f;
        outR += o * (0.5f + pan * 0.5f) * 1.4142f;
    }

private:
    double sr = 44100; const WaveBank* waves = nullptr;
    bool active = false; int note = 60; float vel = 1.0f;
    float target = 440, cur = 440, scoopSemis = 0, scoopLen = 1, scoopT = 0;
    float driftWalk = 0, driftTarget = 0, driftCents = 0;
    float bowPh = 0, noiseLP = 0, noiseHP = 0, dampZ = 0, digPh = 0, anaPh[3] {}, pan = 0;
    HDelay string; SVF filt; Env amp, fenv; Noise rnd;
};

// ------------------------------------------------------------------------------------------------
class Engine
{
public:
    static constexpr int kVoices = 12;

    void prepare (double rate, int maxBlock)
    {
        sr = rate;
        bank.build (rate);
        for (auto& v : voices) v.prepare (rate, &bank);
        juce::dsp::ProcessSpec spec { rate, (juce::uint32) maxBlock, 2 };
        chorus.prepare (spec); chorus.setRate (0.42f); chorus.setDepth (0.35f); chorus.setCentreDelay (11.0f); chorus.setFeedback (0.0f);
        for (int c = 0; c < 2; ++c) { tapeD[c].prepare ((int) (rate * 0.05)); delayD[c].prepare ((int) (rate * 2.1)); }
        reverb.prepare (rate, maxBlock);
        wet.setSize (2, maxBlock);
        for (int c = 0; c < 2; ++c) { tapeLP[c].setLowpass (14000.0f, rate); delayLP[c].setLowpass (4200.0f, rate); hp[c].setLowpass (28.0f, rate); }
    }

    void setParams (const Params& np, double bpm)
    {
        p = np; hostBpm = bpm;
        chorus.setMix (p.chorus * 0.55f); chorus.setDepth (0.2f + 0.35f * p.chorus);
        aura::ReverbEngine::Params rp;
        rp.size = 0.82f; rp.decaySec = 2.0f + 8.0f * p.space; rp.damp = 0.45f; rp.lowcutHz = 140; rp.diffusion = 0.85f;
        rp.modRate = 0.25f; rp.modDepth = 0.45f; rp.shimmer = 0.0f; rp.predelayMs = 22.0f; rp.colour = aura::ReverbEngine::Vintage;
        reverb.setParams (rp);
        for (int c = 0; c < 2; ++c) tapeLP[c].setLowpass (16000.0f * std::pow (0.22f, p.tape), sr);
    }

    void handleMidi (const juce::MidiMessage& m)
    {
        if (m.isNoteOn())
        {
            Voice* v = nullptr;
            const float from = lastFreq;
            if (p.mono)
            {
                v = &voices[0];
                held.push_back (m.getNoteNumber());
            }
            else
            {
                for (auto& o : voices) if (! o.isActive()) { v = &o; break; }
                if (! v) { v = &voices[0]; for (auto& o : voices) if (o.age > v->age && (o.isReleasing() || ! v->isReleasing())) v = &o; }
            }
            v->age = 0;
            v->start (m.getNoteNumber(), m.getFloatVelocity(), p, from);
            keysDown.push_back (m.getNoteNumber());
            sustainedNotes.erase (std::remove (sustainedNotes.begin(), sustainedNotes.end(), m.getNoteNumber()), sustainedNotes.end());
            lastFreq = (float) juce::MidiMessage::getMidiNoteInHertz (m.getNoteNumber());
        }
        else if (m.isNoteOff())
        {
            if (p.mono)
            {
                held.erase (std::remove (held.begin(), held.end(), m.getNoteNumber()), held.end());
                if (! held.empty()) { voices[0].start (held.back(), 0.8f, p, lastFreq); lastFreq = (float) juce::MidiMessage::getMidiNoteInHertz (held.back()); }
                else voices[0].release();
                return;
            }
            keysDown.erase (std::remove (keysDown.begin(), keysDown.end(), m.getNoteNumber()), keysDown.end());
            if (pedal) { sustainedNotes.push_back (m.getNoteNumber()); return; }
            for (auto& v : voices) if (v.isActive() && v.getNote() == m.getNoteNumber()) v.release();
        }
        else if (m.isSustainPedalOn()) pedal = true;
        else if (m.isSustainPedalOff())
        {
            pedal = false;
            for (int nn : sustainedNotes)
                if (std::find (keysDown.begin(), keysDown.end(), nn) == keysDown.end())
                    for (auto& v : voices) if (v.isActive() && v.getNote() == nn) v.release();
            sustainedNotes.clear();
        }
        else if (m.isAllNotesOff() || m.isAllSoundOff()) { for (auto& v : voices) v.release(); held.clear(); keysDown.clear(); sustainedNotes.clear(); }
        else if (m.isPitchWheel()) bend = (float) (m.getPitchWheelValue() - 8192) / 8192.0f * 2.0f;
    }

    void render (float* L, float* R, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            driftPh += 0.07f / (float) sr; if (driftPh >= 1.0f) driftPh -= 1.0f;
            const float common = std::sin (driftPh * 2.0f * kPi);
            float l = 0, r = 0;
            for (auto& v : voices) v.render (p, bend, common, l, r);
            L[i] = l; R[i] = r;
        }
        fx (L, R, n);
    }

    std::array<Voice, kVoices> voices;
    double currentBpm() const { return hostBpm; }

private:
    void fx (float* L, float* R, int n)
    {
        // phaser: 4 stages, slow and deep
        if (p.phaser > 0.001f)
        {
            for (int i = 0; i < n; ++i)
            {
                phPh += 0.18f / (float) sr; if (phPh >= 1.0f) phPh -= 1.0f;
                float* ch[2] = { L, R };
                for (int c = 0; c < 2; ++c)
                {
                    const float lfo = 0.5f + 0.5f * std::sin ((phPh + (c ? 0.22f : 0.0f)) * 2.0f * kPi);
                    const float fq = 220.0f * std::pow (2.0f, lfo * 3.6f);
                    const float t = std::tan (kPi * juce::jmin (fq, (float) sr * 0.45f) / (float) sr), a = (t - 1.0f) / (t + 1.0f);
                    const float x = ch[c][i];
                    float y = x + phFb[c] * 0.45f;
                    for (int s = 0; s < 4; ++s) { const float o = a * y + apZ[c][s]; apZ[c][s] = y - a * o; y = o; }
                    phFb[c] = fastTanh (y);
                    ch[c][i] = x + (((x + y) * 0.6f) - x) * p.phaser;
                }
            }
        }
        float* chans[2] = { L, R };
        juce::dsp::AudioBlock<float> blk (chans, 2, (size_t) n);
        if (p.chorus > 0.001f) chorus.process (juce::dsp::ProcessContextReplacing<float> (blk));

        // cassette: wow & flutter, tape saturation, narrowing bandwidth, hiss
        if (p.tape > 0.001f)
        {
            const float ms = (float) sr * 0.001f, depth = p.tape * 2.6f * ms;
            for (int i = 0; i < n; ++i)
            {
                wow += 0.55f / (float) sr; if (wow >= 1.0f) wow -= 1.0f;
                flut += 6.7f / (float) sr; if (flut >= 1.0f) flut -= 1.0f;
                walk = walk * 0.9999f + noise.next() * 0.002f; walk = juce::jlimit (-1.0f, 1.0f, walk);
                const float d = 3.0f * ms + depth * (1.0f + 0.65f * std::sin (wow * 2.0f * kPi) + 0.4f * walk + 0.12f * std::sin (flut * 2.0f * kPi));
                const float hiss = noise.next() * p.tape * p.tape * 0.0025f;
                float* ch[2] = { L, R };
                for (int c = 0; c < 2; ++c)
                {
                    tapeD[c].push (ch[c][i]);
                    float y = tapeD[c].read (d);
                    const float drv = 1.0f + p.tape * 1.8f;
                    y = fastTanh (y * drv) / std::pow (drv, 0.75f);
                    ch[c][i] = tapeLP[c].lp (y) + hiss;
                }
            }
        }

        // delay: dotted-eighth, cross-fed, darkening repeats
        if (p.delay > 0.001f)
        {
            const float dS = juce::jlimit (100.0f, (float) sr * 2.0f, (float) (0.75 * 60.0 / juce::jmax (40.0, hostBpm) * sr));
            for (int i = 0; i < n; ++i)
            {
                const float dl = delayD[0].read (dS), dr = delayD[1].read (dS * 1.02f);
                delayD[0].push (L[i] + delayLP[1].lp (dr) * 0.42f);
                delayD[1].push (R[i] + delayLP[0].lp (dl) * 0.42f);
                L[i] += dl * p.delay * 0.6f; R[i] += dr * p.delay * 0.6f;
            }
        }

        // space
        if (p.space > 0.001f)
        {
            wet.setSize (2, n, false, false, true);
            reverb.process (L, R, wet.getWritePointer (0), wet.getWritePointer (1), n);
            const float* wl = wet.getReadPointer (0); const float* wr = wet.getReadPointer (1);
            const float m = p.space * 0.42f;
            for (int i = 0; i < n; ++i) { L[i] += wl[i] * m; R[i] += wr[i] * m; }
        }

        for (int i = 0; i < n; ++i)
        {
            float l = hp[0].hp (L[i]), r = hp[1].hp (R[i]);
            const float mid = (l + r) * 0.5f, side = (l - r) * 0.5f * p.width;
            L[i] = mid + side; R[i] = mid - side;
        }
    }

    double sr = 44100, hostBpm = 120;
    Params p;
    WaveBank bank;
    float bend = 0, lastFreq = 0, driftPh = 0;
    bool pedal = false; std::vector<int> held, keysDown, sustainedNotes;
    float phPh = 0, phFb[2] {}, apZ[2][4] {};
    juce::dsp::Chorus<float> chorus;
    HDelay tapeD[2], delayD[2]; OnePole tapeLP[2], delayLP[2], hp[2];
    float wow = 0, flut = 0, walk = 0; Noise noise;
    aura::ReverbEngine reverb; juce::AudioBuffer<float> wet;
};
} // namespace navig8
