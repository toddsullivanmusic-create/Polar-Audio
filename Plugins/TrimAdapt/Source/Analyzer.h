#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <vector>
#include <algorithm>
#include <cmath>

// Level analysis for TRIMADAPT, all on the audio thread, allocation-free after prepare().
//
// Loudness: ITU-R BS.1770 K-weighting (pre-filter shelf + RLB high-pass), 400 ms blocks every 100 ms,
//           channel energies summed. "Gated loudness" over a window uses an absolute gate (-60 LUFS here,
//           stricter than broadcast's -70 so stage bleed between phrases doesn't count) and the standard
//           relative gate 10 LU below the ungated level.
// Peak:     a hit detector on raw sample peaks per 100 ms hop. A hit is an onset (jump of 6 dB over the
//           previous hop, above -60 dBFS); its value is the max of the onset hop and the next one.
//           The typical hit = median of hits within 12 dB of the 90th percentile, which throws away
//           bleed from other drums and ghost notes while ignoring the occasional rim-shot outlier.
namespace trimadapt
{
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    inline double process (double x) { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
    void reset() { z1 = z2 = 0; }
};

inline void kWeighting (double fs, Biquad& shelf, Biquad& hp)
{
    {   // stage 1: high shelf (+4 dB above ~1.7 kHz), coefficients per BS.1770 re-derived for any fs
        const double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196;
        const double K = std::tan (juce::MathConstants<double>::pi * f0 / fs);
        const double Vh = std::pow (10.0, G / 20.0), Vb = std::pow (Vh, 0.4996667741545416);
        const double a0 = 1.0 + K / Q + K * K;
        shelf.b0 = (Vh + Vb * K / Q + K * K) / a0; shelf.b1 = 2.0 * (K * K - Vh) / a0; shelf.b2 = (Vh - Vb * K / Q + K * K) / a0;
        shelf.a1 = 2.0 * (K * K - 1.0) / a0; shelf.a2 = (1.0 - K / Q + K * K) / a0;
    }
    {   // stage 2: RLB high-pass (~38 Hz)
        const double f0 = 38.13547087602444, Q = 0.5003270373238773;
        const double K = std::tan (juce::MathConstants<double>::pi * f0 / fs);
        const double a0 = 1.0 + K / Q + K * K;
        hp.b0 = 1.0; hp.b1 = -2.0; hp.b2 = 1.0;
        hp.a1 = 2.0 * (K * K - 1.0) / a0; hp.a2 = (1.0 - K / Q + K * K) / a0;
    }
}

inline float energyToLufs (double e) { return e > 1.0e-12 ? (float) (-0.691 + 10.0 * std::log10 (e)) : -120.0f; }
inline double lufsToEnergy (float l) { return std::pow (10.0, (l + 0.691) / 10.0); }

// Gated loudness of a set of 400 ms block energies
inline float gatedLoudness (const float* e, int n, float absGate = -60.0f, int* used = nullptr)
{
    const double absE = lufsToEnergy (absGate);
    double sum = 0; int cnt = 0;
    for (int i = 0; i < n; ++i) if (e[i] > absE) { sum += e[i]; ++cnt; }
    if (used) *used = 0;
    if (cnt == 0) return -120.0f;
    const double relE = (sum / cnt) * std::pow (10.0, -10.0 / 10.0);
    double s2 = 0; int c2 = 0;
    for (int i = 0; i < n; ++i) if (e[i] > absE && e[i] > relE) { s2 += e[i]; ++c2; }
    if (used) *used = c2;
    return c2 > 0 ? energyToLufs (s2 / c2) : -120.0f;
}

// Typical hit peak (dBFS) of a set of hit values; scratch must hold n floats
inline float typicalHit (const float* hits, int n, float* scratch, int* used = nullptr)
{
    if (used) *used = 0;
    if (n <= 0) return -120.0f;
    std::copy (hits, hits + n, scratch);
    std::sort (scratch, scratch + n);
    const float p90 = scratch[juce::jlimit (0, n - 1, (int) std::floor (0.9 * (n - 1)))];
    int lo = 0; while (lo < n && scratch[lo] < p90 - 12.0f) ++lo;
    const int m = n - lo;
    if (used) *used = m;
    if (m <= 0) return -120.0f;
    return (m % 2) ? scratch[lo + m / 2] : 0.5f * (scratch[lo + m / 2 - 1] + scratch[lo + m / 2]);
}

class Analyzer
{
public:
    static constexpr int kRideBlocks = 300;    // 30 s of loudness blocks
    static constexpr int kRideHits = 64;
    static constexpr int kMaxLearnBlocks = 6000, kMaxLearnHits = 4000;

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        hopLen = juce::jmax (1, (int) std::round (fs * 0.1));
        for (int c = 0; c < 2; ++c) kWeighting (fs, shelf[c], hp[c]);
        learnBlocks.assign (kMaxLearnBlocks, 0.0f); learnHits.assign (kMaxLearnHits, 0.0f);
        rideBlocks.assign (kRideBlocks, 0.0f); rideHits.assign (kRideHits, -120.0f);
        scratch.assign (juce::jmax (kMaxLearnHits, kRideHits) + 4, 0.0f);
        reset();
    }

    void reset()
    {
        for (int c = 0; c < 2; ++c) { shelf[c].reset(); hp[c].reset(); }
        hopPos = 0; hopSum = 0; hopPeak = 0;
        std::fill (hops, hops + 30, 0.0); hopIdx = 0; hopsSeen = 0;
        prevPeakDb = -120.0f; pendingHit = false;
        rideBlockN = rideBlockW = 0; rideHitN = rideHitW = 0;
        sinceActive = 1000; sinceHit = 1000;
        momentary = shortTerm = -120.0f; peakHold = 0;
    }

    void startLearning() { learning = true; learnBlockN = 0; learnHitN = 0; learnHops = 0; }
    void stopLearning() { learning = false; }
    bool isLearning() const { return learning; }
    int learnHopCount() const { return learnHops; }

    // Feed raw (pre-trim) input. Calls onHop() after every completed 100 ms hop.
    template <typename HopFn>
    void process (const float* const* in, int numCh, int n, HopFn&& onHop)
    {
        const int chs = juce::jmin (2, numCh);
        for (int i = 0; i < n; ++i)
        {
            double e = 0; float pk = 0;
            for (int c = 0; c < chs; ++c)
            {
                const float x = in[c][i];
                const double y = hp[c].process (shelf[c].process ((double) x));
                e += y * y;
                pk = juce::jmax (pk, std::abs (x));
            }
            hopSum += e; hopPeak = juce::jmax (hopPeak, pk);
            if (++hopPos >= hopLen) { finishHop(); onHop(); }
        }
    }

    // --- live readings
    float momentary = -120.0f, shortTerm = -120.0f;   // LUFS
    float lastHopPeakDb = -120.0f;
    float peakHold = 0;                                // linear, decays in the UI
    int sinceActive = 1000, sinceHit = 1000;          // hops since signal above gate / last hit

    // --- results
    float learnLoudness (int* used = nullptr) const { return gatedLoudness (learnBlocks.data(), learnBlockN, -60.0f, used); }
    float learnTypicalHit (int* used = nullptr) { return typicalHit (learnHits.data(), learnHitN, scratch.data(), used); }
    float rideLoudness (int* used = nullptr) const { return gatedLoudness (rideBlocks.data(), rideBlockN, -60.0f, used); }
    float rideTypicalHit (int* used = nullptr) { return typicalHit (rideHits.data(), rideHitN, scratch.data(), used); }

private:
    void finishHop()
    {
        const double hopE = hopSum / (double) hopLen;
        hops[hopIdx] = hopE; hopIdx = (hopIdx + 1) % 30; ++hopsSeen;
        double m = 0; for (int k = 1; k <= 4; ++k) m += hops[(hopIdx - k + 30) % 30];
        const double mE = m / 4.0;
        double s = 0; const int sn = juce::jmin (30, hopsSeen); for (int k = 1; k <= sn; ++k) s += hops[(hopIdx - k + 30) % 30];
        momentary = energyToLufs (mE);
        shortTerm = energyToLufs (s / juce::jmax (1, sn));
        if (hopsSeen >= 4)
        {
            rideBlocks[(size_t) rideBlockW] = (float) mE; rideBlockW = (rideBlockW + 1) % kRideBlocks; rideBlockN = juce::jmin (kRideBlocks, rideBlockN + 1);
            if (learning && learnBlockN < kMaxLearnBlocks) learnBlocks[(size_t) learnBlockN++] = (float) mE;
        }
        sinceActive = momentary > -60.0f ? 0 : sinceActive + 1;

        // hits
        const float pkDb = juce::Decibels::gainToDecibels (hopPeak, -120.0f);
        lastHopPeakDb = pkDb;
        peakHold = juce::jmax (peakHold, hopPeak);
        if (pendingHit)
        {
            const float v = juce::jmax (pendingVal, pkDb);
            pushHit (v);
            pendingHit = false;
        }
        else if (pkDb > -60.0f && pkDb > prevPeakDb + 6.0f)
        {
            pendingHit = true; pendingVal = pkDb;
        }
        ++sinceHit;
        prevPeakDb = pkDb;
        if (learning) ++learnHops;
        hopPos = 0; hopSum = 0; hopPeak = 0;
    }

    void pushHit (float v)
    {
        rideHits[(size_t) rideHitW] = v; rideHitW = (rideHitW + 1) % kRideHits; rideHitN = juce::jmin (kRideHits, rideHitN + 1);
        if (learning && learnHitN < kMaxLearnHits) learnHits[(size_t) learnHitN++] = v;
        sinceHit = 0;
    }

    double fs = 48000; int hopLen = 4800, hopPos = 0; double hopSum = 0; float hopPeak = 0;
    Biquad shelf[2], hp[2];
    double hops[30] {}; int hopIdx = 0, hopsSeen = 0;
    float prevPeakDb = -120.0f, pendingVal = -120.0f; bool pendingHit = false;
    bool learning = false; int learnBlockN = 0, learnHitN = 0, learnHops = 0;
    std::vector<float> learnBlocks, learnHits, rideBlocks, rideHits, scratch;
    int rideBlockN = 0, rideBlockW = 0, rideHitN = 0, rideHitW = 0;
};
} // namespace trimadapt
