// Dev probe: renders NAVIG8's layers dry (no FX, no drift) on one note and reports level, harmonicity
// and the onset pitch scoop. Not part of the shipped plugin.
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "Engine.h"

static void writeWav (const juce::File& f, const std::vector<float>& x, double sr)
{
    f.deleteFile();
    juce::AudioBuffer<float> b (1, (int) x.size()); b.copyFrom (0, 0, x.data(), (int) x.size());
    juce::WavAudioFormat fmt;
    std::unique_ptr<juce::AudioFormatWriter> w (fmt.createWriterFor (new juce::FileOutputStream (f), sr, 1, 24, {}, 0));
    if (w) w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const double sr = 48000; const int block = 256, total = (int) (sr * 3);
    juce::File out = argc > 1 ? juce::File (argv[1]) : juce::File::getCurrentWorkingDirectory();
    struct Case { const char* name; float bow, ana, dig; float scoop; };
    const Case cases[] = { { "bow", 1, 0, 0, 0 }, { "analog", 0, 1, 0, 0 }, { "digital", 0, 0, 1, 0 }, { "bow_scoop", 1, 0, 0, 1 } };
    for (auto& cs : cases)
    {
        navig8::Engine e; e.prepare (sr, block);
        navig8::Params p; p.bow = cs.bow; p.analog = cs.ana; p.digital = cs.dig; p.scoop = cs.scoop; p.drift = 0;
        p.phaser = p.chorus = p.tape = p.delay = p.space = 0; p.attack = 0.25f; p.cutoff = 9000; p.envAmt = 0;
        e.setParams (p, 120);
        e.handleMidi (juce::MidiMessage::noteOn (1, 48, 0.9f));
        std::vector<float> L ((size_t) total), R ((size_t) total);
        for (int i = 0; i < total; i += block) e.render (L.data() + i, R.data() + i, juce::jmin (block, total - i));
        std::vector<float> m ((size_t) total); for (int i = 0; i < total; ++i) m[(size_t) i] = 0.5f * (L[(size_t) i] + R[(size_t) i]);
        writeWav (out.getChildFile (juce::String ("probe_") + cs.name + ".wav"), m, sr);
        // harmonicity over 1.0-2.0 s (DFT at harmonics vs total energy)
        const float f0 = 130.81f; const int a = (int) sr, len = (int) sr;
        double tot = 0, harm = 0; for (int i = a; i < a + len; ++i) tot += (double) m[(size_t) i] * m[(size_t) i];
        for (int h = 1; h * f0 < 8000; ++h)
        {
            double re = 0, im = 0;
            for (int i = a; i < a + len; ++i) { const double ph = 2 * juce::MathConstants<double>::pi * h * f0 * (i - a) / sr; re += m[(size_t) i] * std::cos (ph); im += m[(size_t) i] * std::sin (ph); }
            harm += 2.0 * (re * re + im * im) / len;
        }
        const double rms = std::sqrt (tot / len);
        const double hnr = 10 * std::log10 (harm / juce::jmax (1e-12, tot - harm));
        // onset pitch: zero-crossing period over successive 20 ms windows of the first 250 ms (low-passed)
        juce::String traj;
        if (cs.scoop > 0)
        {
            // autocorrelation pitch on 30 ms windows, parabolic peak interpolation
            for (int w0 = (int) (0.01 * sr); w0 < (int) (0.30 * sr); w0 += (int) (0.03 * sr))
            {
                const int W = (int) (0.03 * sr), lo = (int) (sr / 180.0), hi = (int) (sr / 90.0);
                double best = -1e9; int bl = lo; std::vector<double> ac ((size_t) hi + 2);
                for (int lag = lo - 1; lag <= hi + 1; ++lag)
                {
                    double s2 = 0; for (int i = 0; i < W; ++i) s2 += (double) m[(size_t) (w0 + i)] * m[(size_t) (w0 + i + lag)];
                    ac[(size_t) lag] = s2; if (lag >= lo && lag <= hi && s2 > best) { best = s2; bl = lag; }
                }
                const double y0 = ac[(size_t) bl - 1], y1 = ac[(size_t) bl], y2 = ac[(size_t) bl + 1];
                const double off = 0.5 * (y0 - y2) / (y0 - 2 * y1 + y2);
                const double fz = sr / (bl + off);
                traj << juce::String (12.0 * std::log2 (fz / f0), 2) << " ";
            }
        }
        std::printf ("%-10s rms %6.1f dBFS   harmonic-to-noise %5.1f dB   %s%s\n", cs.name, juce::Decibels::gainToDecibels ((float) rms), hnr,
                     cs.scoop > 0 ? "onset pitch (semitones vs target, 30 ms steps): " : "", traj.toRawUTF8());
    }
    // demo: four-chord progression on the default voice with the full FX chain
    {
        navig8::Engine e; e.prepare (sr, block);
        navig8::Params p; p.attack = 0.9f; p.phaser = 0.45f; p.tape = 0.45f;   // "Night Ferry"
        e.setParams (p, 84);
        const int chords[4][4] = { { 48, 55, 59, 64 }, { 45, 52, 55, 60 }, { 41, 48, 52, 57 }, { 43, 50, 55, 59 } };
        const int bar = (int) (sr * 3.2), len = bar * 4 + (int) (sr * 4);
        std::vector<float> L ((size_t) len), R ((size_t) len);
        for (int i = 0; i < len; i += block)
        {
            const int n = juce::jmin (block, len - i);
            for (int c = 0; c < 4; ++c)
            {
                if (i <= c * bar && c * bar < i + n) for (int k : chords[c]) e.handleMidi (juce::MidiMessage::noteOn (1, k, 0.8f));
                if (i <= c * bar + bar - (int) (sr * 0.25) && c * bar + bar - (int) (sr * 0.25) < i + n) for (int k : chords[c]) e.handleMidi (juce::MidiMessage::noteOff (1, k));
            }
            e.render (L.data() + i, R.data() + i, n);
        }
        float pk = 1e-6f; for (int i = 0; i < len; ++i) pk = juce::jmax (pk, std::abs (L[(size_t) i]), std::abs (R[(size_t) i]));
        const float gn = 0.7f / pk;
        juce::AudioBuffer<float> b (2, len); for (int i = 0; i < len; ++i) { b.setSample (0, i, L[(size_t) i] * gn); b.setSample (1, i, R[(size_t) i] * gn); }
        auto f = out.getChildFile ("NAVIG8_demo_NightFerry.wav"); f.deleteFile();
        juce::WavAudioFormat fmt;
        std::unique_ptr<juce::AudioFormatWriter> w (fmt.createWriterFor (new juce::FileOutputStream (f), sr, 2, 24, {}, 0));
        if (w) w->writeFromAudioSampleBuffer (b, 0, len);
        std::printf ("demo written: %s\n", f.getFullPathName().toRawUTF8());
    }
    return 0;
}
