// Dev tool: drives several linked TrimAdapt instances with realistic stage signals and renders the real
// editor (Channel / Session / Template, light + dark) to PNGs for docs and marketing.
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginEditor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();
static constexpr double kSr = 48000; static constexpr int kBlock = 512;

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    juce::File out = argc > 1 ? juce::File (argv[1]) : juce::File::getCurrentWorkingDirectory();
    using namespace trimadapt;
    struct Src { const char* name; int ch; std::function<float (double)> gen; float learnFor; };
    juce::Random rnd (3);
    auto sine = [] (float db, double hz) { const float a = juce::Decibels::decibelsToGain (db); return [a, hz] (double t) { return a * (float) std::sin (2 * juce::MathConstants<double>::pi * hz * t); }; };
    auto vox = [&] (float db, double hz) { const float a = juce::Decibels::decibelsToGain (db); return [a, hz, &rnd] (double t)
        { const double phr = std::fmod (t, 4.0) < 3.2 ? 1.0 : 0.05; const double vib = 1 + 0.004 * std::sin (2 * juce::MathConstants<double>::pi * 5.5 * t);
          double s = 0; for (int h = 1; h <= 6; ++h) s += std::sin (2 * juce::MathConstants<double>::pi * hz * h * vib * t) / h;
          return a * (float) (phr * s * (0.85 + 0.15 * std::sin (t * 1.7))) + (rnd.nextFloat() - 0.5f) * 0.0005f; }; };
    auto drum = [] (float db, double hz, double every, double dec) { const float a = juce::Decibels::decibelsToGain (db); return [a, hz, every, dec] (double t)
        { const double ph = std::fmod (t, every); return a * (float) (std::exp (-ph * dec) * std::sin (2 * juce::MathConstants<double>::pi * hz * ph + 1.57)); }; };
    std::vector<Src> srcs {
        { "LV1", 1, vox (-24.0f, 220.0), 22 }, { "BGV 2", 1, vox (-21.5f, 330.0), 22 }, { "Kick In", 1, drum (-16.0f, 58, 0.5, 16), 22 },
        { "Snr Top", 1, drum (-9.0f, 190, 1.0, 30), 22 }, { "EG L", 2, [] (double t) { return 1.05f * (float) std::sin (2 * juce::MathConstants<double>::pi * 110 * t); }, 22 },
        { "Bass DI", 1, sine (-31.0f, 55.0), 22 }, { "ProPres", 2, vox (-19.0f, 180.0), 22 }, { "Tracks L", 2, vox (-23.0f, 262.0), 8 } };
    std::vector<std::unique_ptr<TrimAdaptProcessor>> procs;
    for (auto& s : srcs)
    {
        procs.emplace_back (dynamic_cast<TrimAdaptProcessor*> (createPluginFilter()));
        auto& p = *procs.back();
        juce::AudioProcessor::BusesLayout lay; const auto set = s.ch == 1 ? juce::AudioChannelSet::mono() : juce::AudioChannelSet::stereo();
        lay.inputBuses.add (set); lay.outputBuses.add (set); p.setBusesLayout (lay);
        p.setPlayConfigDetails (s.ch, s.ch, kSr, kBlock); p.prepareToPlay (kSr, kBlock);
        juce::AudioProcessor::TrackProperties tp; tp.name = juce::String (s.name); p.updateTrackProperties (tp); p.syncWithSession();
    }
    procs[0]->session->learnAll();
    double t = 0;
    const int total = (int) (60.0 * kSr / kBlock);
    for (int b = 0; b < total; ++b)
    {
        for (size_t i = 0; i < procs.size(); ++i)
        {
            auto& p = *procs[i];
            if (i == 7 && b == (int) (52.0 * kSr / kBlock)) p.learn();   // still listening when we take the shot
            juce::AudioBuffer<float> buf (srcs[i].ch, kBlock); juce::MidiBuffer midi;
            for (int k = 0; k < kBlock; ++k) { const float v = srcs[i].gen (t + k / kSr); for (int c = 0; c < srcs[i].ch; ++c) buf.setSample (c, k, v); }
            p.processBlock (buf, midi);
            if (b % 9 == 0) p.syncWithSession();
        }
        t += kBlock / kSr;
    }
    std::unique_ptr<TrimAdaptEditor> ed (dynamic_cast<TrimAdaptEditor*> (procs[0]->createEditor()));
    auto shot = [&] (int page, int appearance, const char* name)
    {
        ed->setAppearance (appearance);
        for (int i = 0; i < 40; ++i) ed->showPage (page, false);
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        juce::PNGImageFormat png; juce::FileOutputStream os (out.getChildFile (name)); os.setPosition (0); os.truncate(); png.writeImageToStream (img, os);
        std::printf ("wrote %s\n", name);
    };
    shot (0, 1, "TrimAdapt-Channel-Light.png");
    shot (0, 2, "TrimAdapt-Channel-Dark.png");
    shot (1, 1, "TrimAdapt-Session-Light.png");
    shot (1, 2, "TrimAdapt-Session-Dark.png");
    shot (2, 1, "TrimAdapt-Template-Light.png");
    ed.reset();
    return 0;
}
