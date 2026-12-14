#pragma once
#include "Roles.h"
#include <atomic>
#include <mutex>

// Every TRIMADAPT instance in a Logic project lives in the same process and the same loaded plugin
// binary, so they can share one Session object. Each instance publishes a ChannelLink (its name, role,
// readings, trim, status); any instance's editor can show and command all of them, and the template
// is shared so editing it anywhere re-targets every input at once.
namespace trimadapt
{
enum class Status { Ready = 0, Learning, InWindow, Corrected, OutOfRange, Riding, Waiting, NotEnough, Manual, Armed };

inline const char* statusText (Status s)
{
    switch (s)
    {
        case Status::Ready:      return "READY";
        case Status::Learning:   return "LEARNING";
        case Status::InWindow:   return "IN WINDOW";
        case Status::Corrected:  return "CORRECTED";
        case Status::OutOfRange: return "OUT OF RANGE";
        case Status::Riding:     return "RIDING";
        case Status::Waiting:    return "WAITING";
        case Status::NotEnough:  return "NO SIGNAL";
        case Status::Armed:      return "ARMED";
        default:                 return "MANUAL";
    }
}

struct ChannelLink
{
    int uid = 0;
    std::atomic<int> role { 0 }, resolvedRole { 0 }, mode { 0 }, status { 0 }, metric { 0 };
    std::atomic<float> measured { -120.0f }, live { -120.0f }, target { -20.0f }, tolerance { 1.5f }, applied { 0.0f },
                       autoTrim { 0.0f }, progress { 0.0f }, peak { -120.0f };
    std::atomic<bool> measuredValid { false };
    // requests from other editors, applied by the owning instance on its message-thread timer
    std::atomic<int> roleRequest { -1 }, modeRequest { -1 };
    std::atomic<bool> learnRequest { false }, resetRequest { false };
    std::atomic<bool> armed { false };                 // Auto-Learn: start learning when this source first plays
    std::atomic<juce::uint32> clipTime { 0 };          // ms counter of the last input sample at or above -0.1 dBFS
    bool clippedRecently (juce::uint32 windowMs = 5000) const
    {
        const auto t = clipTime.load();
        return t != 0 && juce::Time::getMillisecondCounter() - t < windowMs;
    }

    juce::String getName() const { const juce::SpinLock::ScopedLockType l (nameLock); return name; }
    void setName (const juce::String& n) { const juce::SpinLock::ScopedLockType l (nameLock); name = n; }
private:
    juce::String name;
    mutable juce::SpinLock nameLock;
};

class Session
{
public:
    void add (ChannelLink* l) { std::lock_guard<std::mutex> g (m); l->uid = nextUid++; links.push_back (l); }
    void remove (ChannelLink* l) { std::lock_guard<std::mutex> g (m); links.erase (std::remove (links.begin(), links.end(), l), links.end()); }

    // Snapshot for the message thread. Instances are created and destroyed on the message thread too,
    // so the pointers stay valid for the duration of one message-thread callback.
    std::vector<ChannelLink*> snapshot() { std::lock_guard<std::mutex> g (m); return links; }
    int count() { std::lock_guard<std::mutex> g (m); return (int) links.size(); }

    Template getTemplate() { std::lock_guard<std::mutex> g (m); return tmpl; }
    RoleSetting setting (int role)
    {
        std::lock_guard<std::mutex> g (m);
        return (role >= 0 && role < (int) tmpl.settings.size()) ? tmpl.settings[(size_t) role] : RoleSetting {};
    }
    void setTemplate (const Template& t) { { std::lock_guard<std::mutex> g (m); tmpl = t; adopted = true; } version.fetch_add (1); }
    // The first instance restored from a saved project hands its template to the session.
    void adoptIfFirst (const Template& t) { bool doIt; { std::lock_guard<std::mutex> g (m); doIt = ! adopted; } if (doIt) setTemplate (t); }
    int templateVersion() const { return version.load(); }

    void learnAll()            { for (auto* l : snapshot()) l->learnRequest.store (true); }
    void resetAll()            { for (auto* l : snapshot()) l->resetRequest.store (true); }
    void setModeAll (int mode) { for (auto* l : snapshot()) l->modeRequest.store (mode); }
    void armAll (bool on)      { for (auto* l : snapshot()) l->armed.store (on); }
    bool anyArmed()            { for (auto* l : snapshot()) if (l->armed.load()) return true; return false; }

    // Service lock: freezes every trim (no learn, reset, ride or template re-evaluation) until unlocked
    void setLocked (bool on) { locked.store (on); }
    bool isLocked() const { return locked.load(); }

    // Gain sheet: what to change on the board, per input. Returns CSV text.
    juce::String gainSheetCSV()
    {
        juce::String csv = "Track,Role,Metric,Measured,Target,Tolerance,Board change (dB),Plugin trim (dB),Status\n";
        auto list = snapshot();
        std::sort (list.begin(), list.end(), [] (ChannelLink* a, ChannelLink* b) { return a->uid < b->uid; });
        for (auto* l : list)
        {
            const int r = l->resolvedRole.load();
            const bool loud = l->metric.load() == 0;
            const bool valid = l->measuredValid.load();
            const float meas = l->measured.load(), tgt = l->target.load(), tol = l->tolerance.load();
            const float err = tgt - meas;
            juce::String board = "-";
            if (valid) board = std::abs (err) <= tol ? juce::String ("OK") : ((err > 0 ? "+" : "") + juce::String (err, 1));
            auto q = [] (juce::String s) { return "\"" + s.replace ("\"", "'") + "\""; };
            csv << q (l->getName()) << "," << q (r >= 0 && r < numRoles() ? roles()[(size_t) r].name : "?") << ","
                << (loud ? "LUFS" : "Hit peak dBFS") << "," << (valid ? juce::String (meas, 1) : juce::String ("-")) << ","
                << juce::String (tgt, 1) << "," << juce::String (tol, 1) << "," << board << ","
                << juce::String (l->applied.load(), 1) << "," << statusText ((Status) l->status.load()) << "\n";
        }
        return csv;
    }

private:
    std::mutex m;
    std::vector<ChannelLink*> links;
    int nextUid = 1;
    Template tmpl = Template::defaults();
    bool adopted = false;
    std::atomic<int> version { 1 };
    std::atomic<bool> locked { false };
};
} // namespace trimadapt
