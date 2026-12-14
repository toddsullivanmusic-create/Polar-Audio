#pragma once
#include <juce_core/juce_core.h>
#include <juce_data_structures/juce_data_structures.h>
#include <vector>

// The "blocks" of the broadcast template: one role per kind of input on a church stage.
// Sustained sources are measured as gated loudness (LUFS, ITU-R BS.1770); drums and click are measured
// as their typical hit peak, because an average on a drum mostly measures how busy the player is.
namespace trimadapt
{
enum class Metric { Loudness = 0, Peak = 1 };

struct RoleDef
{
    const char* id;
    const char* name;
    const char* group;
    Metric metric;
    float target;      // LUFS (loudness) or dBFS (typical hit peak)
    float tolerance;   // +/- dB window in which no correction is made
    float range;       // maximum correction, +/- dB
    float learnSec;    // how long Learn listens for
    std::vector<const char*> keywords;   // track-name phrases for auto-detection (longest match wins)
};

inline const std::vector<RoleDef>& roles()
{
    using M = Metric;
    static const std::vector<RoleDef> r {
        { "auto",        "Auto (from track name)", "",          M::Loudness, -20, 1.5f, 18, 20, {} },
        { "leadvox",     "Lead Vocal",             "Vocals",    M::Loudness, -18, 1.5f, 18, 20, { "lead vocal", "lead vox", "ld vox", "ld vocal", "leadvox", "lv", "lv1", "lv2", "lead", "wl", "worship leader" } },
        { "vox",         "Vocal (BGV / Spoken)",   "Vocals",    M::Loudness, -20, 1.5f, 18, 20, { "bgv", "bgvs", "bv", "bvs", "vox", "vocal", "vocals", "choir", "pastor", "speaker", "host", "pulpit", "lapel", "handheld", "hh mic", "mc", "preach", "announce" } },
        { "eg",          "Electric Guitar",        "Guitars",   M::Loudness, -20, 1.5f, 18, 20, { "eg", "eg1", "eg2", "elec", "electric", "elec gtr", "electric guitar", "gtr", "guitar", "lead gtr", "kemper", "helix", "axe", "qc" } },
        { "ag",          "Acoustic Guitar",        "Guitars",   M::Loudness, -20, 1.5f, 18, 20, { "ag", "ag1", "ag2", "acoustic", "acou", "ac gtr", "acoustic guitar", "nylon" } },
        { "keys",        "Keys",                   "Keys",      M::Loudness, -20, 1.5f, 18, 20, { "keys", "key", "piano", "pno", "rhodes", "wurli", "organ", "b3", "nord", "kbd", "keys 1" } },
        { "auxkeys",     "Aux Keys",               "Keys",      M::Loudness, -22, 1.5f, 18, 20, { "aux keys", "aux key", "auxkeys", "keys 2", "key 2", "keys2" } },
        { "synth",       "Synth",                  "Keys",      M::Loudness, -22, 1.5f, 18, 20, { "synth", "syn", "moog", "prophet", "juno", "mainstage", "ms" } },
        { "bass",        "Bass",                   "Bass",      M::Loudness, -18, 1.5f, 18, 20, { "bass", "bs", "bass di", "bass amp", "bass mic", "bgtr" } },
        { "synthbass",   "Synth Bass",             "Bass",      M::Loudness, -18, 1.5f, 18, 20, { "synth bass", "syn bass", "synbass", "bass synth", "sub", "sub bass", "keys bass", "moog bass" } },
        { "trkrhy",      "Tracks: Rhythmic",       "Tracks",    M::Loudness, -20, 1.5f, 18, 20, { "rhythm", "rhythmic", "perc", "percussion", "loop", "loops", "trk perc", "perc trk", "drum trk", "trk drums" } },
        { "trkmel",      "Tracks: Melodic",        "Tracks",    M::Loudness, -22, 1.5f, 18, 20, { "tracks", "track", "trk", "trks", "mt", "multitrack", "multitracks", "stems", "backing", "melodic", "bgv trk", "playback trk" } },
        { "drone",       "Drone / Pad",            "Tracks",    M::Loudness, -24, 2.0f, 18, 20, { "pad", "pads", "drone", "drones", "ambient pad", "swell" } },
        { "kickin",      "Kick In",                "Drums",     M::Peak,      -8, 2.0f, 18, 20, { "kick in", "kik in", "kick inside", "bd in", "kick", "kik", "bd" } },
        { "kickout",     "Kick Out",               "Drums",     M::Peak,      -8, 2.0f, 18, 20, { "kick out", "kik out", "bd out", "kick sub", "subkick", "sub kick", "kick 2" } },
        { "snaretop",    "Snare Top",              "Drums",     M::Peak,      -8, 2.0f, 18, 20, { "snare top", "snr top", "sn top", "snare", "snr", "sn", "snare 1" } },
        { "snarebot",    "Snare Bottom",           "Drums",     M::Peak,     -12, 2.0f, 18, 20, { "snare bot", "snare bottom", "snr bot", "sn bot", "snare btm", "snr btm", "snare under" } },
        { "tom1",        "Rack Tom 1",             "Drums",     M::Peak,     -10, 2.0f, 18, 20, { "tom 1", "tom1", "rack 1", "rack1", "rt1", "hi tom", "high tom", "rack tom", "rack" } },
        { "tom2",        "Rack Tom 2",             "Drums",     M::Peak,     -10, 2.0f, 18, 20, { "tom 2", "tom2", "rack 2", "rack2", "rt2", "mid tom" } },
        { "tom3",        "Floor Tom",              "Drums",     M::Peak,     -10, 2.0f, 18, 20, { "tom 3", "tom3", "floor", "floor tom", "ft", "ft1", "fl tom", "low tom" } },
        { "oh",          "Overheads",              "Drums",     M::Loudness, -24, 2.0f, 18, 20, { "oh", "ohs", "oh l", "oh r", "overhead", "overheads", "cymbals" } },
        { "drumacc",     "Drum Accessory",         "Drums",     M::Loudness, -26, 2.0f, 18, 20, { "hat", "hats", "hh", "hihat", "hi hat", "ride", "room", "rooms", "crush", "china", "trash", "perc mic", "cajon" } },
        { "pres",        "Presentation Feed",      "Playback",  M::Loudness, -20, 2.0f, 18, 20, { "propres", "pro pres", "propresenter", "laptop", "video", "playback", "pres", "computer", "mac", "pp", "walk in", "countdown" } },
        { "tbdrums",     "Talkback: Drums",        "Comms",     M::Loudness, -24, 2.0f, 18, 15, { "drum tb", "drums tb", "tb drum", "tb drums", "drummer tb", "drum talk", "drum talkback" } },
        { "tbmd",        "Talkback: MD",           "Comms",     M::Loudness, -24, 2.0f, 18, 15, { "md tb", "tb md", "md talk", "md talkback", "md" } },
        { "tbkeys",      "Talkback: Keys",         "Comms",     M::Loudness, -24, 2.0f, 18, 15, { "keys tb", "tb keys", "key tb", "keys talk", "keys talkback" } },
        { "tbfoh",       "Talkback: FOH",          "Comms",     M::Loudness, -24, 2.0f, 18, 15, { "foh tb", "tb foh", "foh talk", "foh talkback", "talkback", "tb", "comms", "com" } },
        { "click",       "Click",                  "Monitor",   M::Peak,     -12, 2.0f, 18, 10, { "click", "clk", "metronome", "met" } },
        { "guide",       "Guide",                  "Monitor",   M::Loudness, -20, 2.0f, 18, 15, { "guide", "guides", "cue", "cues", "guide trk", "guide track" } },
        { "custom",      "Custom / Other",         "Other",     M::Loudness, -20, 1.5f, 18, 20, { "other", "misc", "custom", "spare" } },
    };
    return r;
}

inline int numRoles() { return (int) roles().size(); }
inline juce::StringArray roleNames() { juce::StringArray s; for (auto& r : roles()) s.add (r.name); return s; }
inline int roleIndex (const juce::String& id) { for (int i = 0; i < numRoles(); ++i) if (id == roles()[(size_t) i].id) return i; return -1; }

// Track name -> role. The track name is normalised ("Snr_Top-2" -> " snr top 2 "), then the longest
// keyword phrase found as whole words wins; ties go to the more specific (earlier-listed) role.
inline int detectRole (const juce::String& trackName)
{
    juce::String n;
    for (auto c : trackName.toLowerCase())
        n << (juce::CharacterFunctions::isLetterOrDigit (c) ? juce::String::charToString (c) : juce::String (" "));
    // split letters from digits ("tom1" stays as a keyword too, but "tom 1" also matches)
    juce::String spaced;
    for (int i = 0; i < n.length(); ++i)
    {
        const auto c = n[i];
        if (i > 0 && juce::CharacterFunctions::isDigit (c) && juce::CharacterFunctions::isLetter (n[i - 1])) spaced << " ";
        spaced << juce::String::charToString (c);
    }
    auto norm = [] (juce::String s) { while (s.contains ("  ")) s = s.replace ("  ", " "); return " " + s.trim() + " "; };
    const juce::String a = norm (n), b = norm (spaced);
    int best = -1, bestLen = 0;
    for (int i = 1; i < numRoles(); ++i)
        for (auto* kw : roles()[(size_t) i].keywords)
        {
            const juce::String k = " " + juce::String (kw) + " ";
            if ((a.contains (k) || b.contains (k)) && k.length() > bestLen) { best = i; bestLen = k.length(); }
        }
    return best;   // -1 = no idea
}

// ------------------------------------------------------------------------------------------------
// The template ("preference sheet"): one setting per role, shared by every instance in the session
// ------------------------------------------------------------------------------------------------
struct RoleSetting { Metric metric = Metric::Loudness; float target = -20, tolerance = 1.5f, range = 18, learnSec = 20; };

struct Template
{
    juce::String name = "Broadcast";
    std::vector<RoleSetting> settings;

    static Template defaults()
    {
        Template t;
        for (auto& r : roles()) t.settings.push_back ({ r.metric, r.target, r.tolerance, r.range, r.learnSec });
        return t;
    }

    juce::ValueTree toTree() const
    {
        juce::ValueTree v ("TRIMADAPT_TEMPLATE");
        v.setProperty ("name", name, nullptr);
        for (int i = 0; i < (int) settings.size() && i < numRoles(); ++i)
        {
            juce::ValueTree r ("ROLE");
            const auto& s = settings[(size_t) i];
            r.setProperty ("id", roles()[(size_t) i].id, nullptr);
            r.setProperty ("metric", s.metric == Metric::Peak ? "peak" : "loudness", nullptr);
            r.setProperty ("target", s.target, nullptr);
            r.setProperty ("tolerance", s.tolerance, nullptr);
            r.setProperty ("range", s.range, nullptr);
            r.setProperty ("learnSec", s.learnSec, nullptr);
            v.appendChild (r, nullptr);
        }
        return v;
    }

    static Template fromTree (const juce::ValueTree& v)
    {
        Template t = defaults();
        if (! v.hasType ("TRIMADAPT_TEMPLATE") && ! v.hasType ("GAINLOCK_TEMPLATE")) return t;   // GAINLOCK = previous name
        t.name = v.getProperty ("name", "Broadcast").toString();
        for (auto r : v)
        {
            const int i = roleIndex (r.getProperty ("id").toString());
            if (i < 0) continue;
            auto& s = t.settings[(size_t) i];
            s.metric = r.getProperty ("metric").toString() == "peak" ? Metric::Peak : Metric::Loudness;
            s.target = juce::jlimit (-60.0f, 0.0f, (float) r.getProperty ("target", s.target));
            s.tolerance = juce::jlimit (0.0f, 12.0f, (float) r.getProperty ("tolerance", s.tolerance));
            s.range = juce::jlimit (0.0f, 36.0f, (float) r.getProperty ("range", s.range));
            s.learnSec = juce::jlimit (3.0f, 300.0f, (float) r.getProperty ("learnSec", s.learnSec));
        }
        return t;
    }

    static juce::File folder()
    {
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                   .getChildFile ("Polar Audio").getChildFile ("TRIMADAPT").getChildFile ("Templates");
    }
    bool save (const juce::File& f) const { f.getParentDirectory().createDirectory(); if (auto x = toTree().createXml()) return x->writeTo (f); return false; }
    static bool load (const juce::File& f, Template& out)
    {
        if (auto x = juce::XmlDocument::parse (f)) { out = fromTree (juce::ValueTree::fromXml (*x)); return true; }
        return false;
    }
};
} // namespace trimadapt
