#pragma once

#include <juce_core/juce_core.h>
#include "Biquad.h"
#include "LoudnessMeter.h"
#include <array>
#include <vector>

namespace ml
{
/** Results of BassImpactMeter. Levels in dB; -200 = nothing measured.
    "Integrated" values only count the 400 ms blocks that pass the mix's BS.1770 gates
    (absolute -70 LUFS, relative -10 LU), so silence, intros and breakdowns don't skew them
    and they line up exactly with the integrated loudness. */
struct BassImpactSnapshot
{
    static constexpr double splitHz = 120.0; // bass = below 120 Hz (Butterworth 24 dB/oct)

    struct Values
    {
        double mixLufs = -200.0, bassLufs = -200.0;  // K-weighted (BS.1770)
        double mixRmsDb = -200.0, bassRmsDb = -200.0; // unweighted RMS, dBFS (full-scale sine = -3.01)
        double mixPeakDb = -200.0, bassPeakDb = -200.0; // sample peaks
        double bassCrestDb = 0.0;                     // mean 400 ms peak-to-RMS of the bass band
        double seconds = 0.0;

        double bassToMixLu() const noexcept   { return bassLufs - mixLufs; }
        double bassShare() const noexcept     { return std::pow (10.0, juce::jlimit (-60.0, -0.05, bassToMixLu()) / 10.0); }
        /** How much louder the song is because of the bass (LU): mix vs mix-without-bass. */
        double impactLu() const noexcept      { return -10.0 * std::log10 (juce::jmax (1.0e-6, 1.0 - bassShare())); }
        double peakVsMixDb() const noexcept   { return bassPeakDb - mixPeakDb; }
        double rmsVsMixDb() const noexcept    { return bassRmsDb - mixRmsDb; }
        bool valid (double minSeconds) const noexcept { return seconds >= minSeconds && mixLufs > -150.0; }
    };

    Values integrated; // whole song since reset
    Values live;       // last 3 s
};

/** Audio-thread meter: K-weighted and unweighted energy of the full mix and of the bass band
    (< 120 Hz), peaks and crest, with BS.1770 gating driven by the full mix. */
class BassImpactMeter
{
public:
    void prepare (double fs)
    {
        LoudnessMeter::designKWeighting (fs, pre, rlb);
        static constexpr double q[2] = { 0.54119610014619698, 1.3065629648763766 };
        for (int s = 0; s < 2; ++s)
            lp[s] = BiquadCoeffs::lowpass (fs, BassImpactSnapshot::splitHz, q[s]);
        hopLen = juce::jmax (1, (int) std::lround (0.1 * fs));
        reset();
    }

    void reset() noexcept
    {
        for (auto& ch : state)
            for (auto& s : ch)
                s.reset();
        hop = {};
        hopCount = 0;
        hops.fill ({});
        hopWrite = 0;
        hopsSeen = 0;
        blockCrests.fill (0.0);
        blockCrestValid.fill (false);
        hist.clear();
        mixPeakMax = bassPeakMax = 0.0;
        const juce::SpinLock::ScopedLockType sl (lock);
        snapshot = {};
    }

    /** right == nullptr for mono. */
    void process (const float* left, const float* right, int n) noexcept
    {
        numChannels = right != nullptr ? 2 : 1;
        const float* ch[2] = { left, right };

        for (int i = 0; i < n; ++i)
        {
            for (int c = 0; c < numChannels; ++c)
            {
                auto& st = state[(size_t) c];
                const double x = ch[c][i];
                const double k = st[1].process (rlb, st[0].process (pre, x));
                const double kb = st[3].process (lp[1], st[2].process (lp[0], k));
                const double ub = st[5].process (lp[1], st[4].process (lp[0], x));

                hop.mixK += k * k;
                hop.bassK += kb * kb;
                hop.mixU += x * x;
                hop.bassU += ub * ub;
                hop.mixPeak = juce::jmax (hop.mixPeak, std::abs (x));
                hop.bassPeak = juce::jmax (hop.bassPeak, std::abs (ub));
            }

            if (++hopCount >= hopLen)
                endHop();
        }
    }

    /** Publishes the latest statistics even if a reader holds the lock (blocking; not for the audio
        thread). Call after the last block of an offline / background measurement. */
    void flush() noexcept { publish (true); }

    BassImpactSnapshot getSnapshot() const noexcept
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        return snapshot;
    }

private:
    struct Hop
    {
        double mixK = 0, bassK = 0, mixU = 0, bassU = 0, mixPeak = 0, bassPeak = 0;
    };

    struct Histogram
    {
        static constexpr double lowLufs = -70.0, step = 0.05;
        static constexpr int numBins = 1600; // -70 .. +10 LUFS

        struct Bin { double count = 0, mixK = 0, bassK = 0, mixU = 0, bassU = 0, crest = 0, crestCount = 0; };
        std::vector<Bin> bins = std::vector<Bin> ((size_t) numBins);
        double totalCount = 0.0, totalMixK = 0.0;

        void clear()
        {
            std::fill (bins.begin(), bins.end(), Bin {});
            totalCount = totalMixK = 0.0;
        }
    };

    static double lufs (double meanSquareSum) noexcept { return LoudnessMeter::energyToLufs (meanSquareSum); }

    void endHop() noexcept
    {
        hops[(size_t) hopWrite] = hop;
        hopWrite = (hopWrite + 1) % numHops;
        ++hopsSeen;
        mixPeakMax = juce::jmax (mixPeakMax, hop.mixPeak);
        bassPeakMax = juce::jmax (bassPeakMax, hop.bassPeak);
        hop = {};
        hopCount = 0;

        // ---- 400 ms gating block = last 4 hops ----
        if (hopsSeen >= 4)
        {
            Hop block;
            for (int j = 1; j <= 4; ++j)
                accumulate (block, hops[(size_t) ((hopWrite - j + numHops) % numHops)]);

            const double len = 4.0 * hopLen;
            const double blockLufs = lufs (block.mixK / len);
            const double bassMs = block.bassU / (len * numChannels);
            const bool bassActive = bassMs > 1.0e-7;
            const double crest = bassActive ? gainToDb (block.bassPeak) - powerToDb (bassMs) : 0.0;

            blockCrests[(size_t) crestWrite] = crest;
            blockCrestValid[(size_t) crestWrite] = bassActive;
            crestWrite = (crestWrite + 1) % numHops;

            if (blockLufs > -70.0)
            {
                const int b = juce::jlimit (0, Histogram::numBins - 1, (int) std::floor ((blockLufs - Histogram::lowLufs) / Histogram::step));
                auto& bin = hist.bins[(size_t) b];
                bin.count += 1.0;
                bin.mixK += block.mixK / len;
                bin.bassK += block.bassK / len;
                bin.mixU += block.mixU / (len * numChannels);
                bin.bassU += bassMs;
                if (bassActive) { bin.crest += crest; bin.crestCount += 1.0; }
                hist.totalCount += 1.0;
                hist.totalMixK += block.mixK / len;
            }
        }

        publish();
    }

    static void accumulate (Hop& a, const Hop& b) noexcept
    {
        a.mixK += b.mixK; a.bassK += b.bassK; a.mixU += b.mixU; a.bassU += b.bassU;
        a.mixPeak = juce::jmax (a.mixPeak, b.mixPeak);
        a.bassPeak = juce::jmax (a.bassPeak, b.bassPeak);
    }

    void publish (bool blocking = false) noexcept
    {
        BassImpactSnapshot s;

        // ---- integrated (gated like BS.1770 integrated loudness) ----
        if (hist.totalCount > 0.0)
        {
            const double gate = lufs (hist.totalMixK / hist.totalCount) - 10.0;
            const int first = juce::jlimit (0, Histogram::numBins,
                                            (int) std::ceil ((gate - Histogram::lowLufs) / Histogram::step - 0.5));
            Histogram::Bin sum;
            for (int b = first; b < Histogram::numBins; ++b)
            {
                const auto& bin = hist.bins[(size_t) b];
                sum.count += bin.count; sum.mixK += bin.mixK; sum.bassK += bin.bassK;
                sum.mixU += bin.mixU; sum.bassU += bin.bassU; sum.crest += bin.crest; sum.crestCount += bin.crestCount;
            }

            if (sum.count > 0.0)
            {
                auto& v = s.integrated;
                v.mixLufs = lufs (sum.mixK / sum.count);
                v.bassLufs = lufs (sum.bassK / sum.count);
                v.mixRmsDb = powerToDb (sum.mixU / sum.count);
                v.bassRmsDb = powerToDb (sum.bassU / sum.count);
                v.mixPeakDb = gainToDb (mixPeakMax);
                v.bassPeakDb = gainToDb (bassPeakMax);
                v.bassCrestDb = sum.crestCount > 0.0 ? sum.crest / sum.crestCount : 0.0;
                v.seconds = 0.1 * sum.count; // blocks advance every 100 ms
            }
        }

        // ---- live: last 3 s ----
        {
            const int n = (int) juce::jmin<int64_t> (hopsSeen, numHops);
            if (n > 0)
            {
                Hop w;
                for (int j = 1; j <= n; ++j)
                    accumulate (w, hops[(size_t) ((hopWrite - j + numHops) % numHops)]);
                const double len = (double) n * hopLen;
                auto& v = s.live;
                v.mixLufs = lufs (w.mixK / len);
                v.bassLufs = lufs (w.bassK / len);
                v.mixRmsDb = powerToDb (w.mixU / (len * numChannels));
                v.bassRmsDb = powerToDb (w.bassU / (len * numChannels));
                v.mixPeakDb = gainToDb (w.mixPeak);
                v.bassPeakDb = gainToDb (w.bassPeak);
                double crest = 0.0, count = 0.0;
                for (int j = 0; j < numHops; ++j)
                    if (blockCrestValid[(size_t) j]) { crest += blockCrests[(size_t) j]; count += 1.0; }
                v.bassCrestDb = count > 0.0 ? crest / count : 0.0;
                v.seconds = 0.1 * n;
            }
        }

        if (blocking)
        {
            const juce::SpinLock::ScopedLockType sl (lock);
            snapshot = s;
            return;
        }
        const juce::SpinLock::ScopedTryLockType tl (lock);
        if (tl.isLocked())
            snapshot = s;
    }

    static constexpr int numHops = 30; // 3 s of 100 ms hops

    BiquadCoeffs pre, rlb, lp[2];
    std::array<std::array<BiquadState, 6>, 2> state {}; // per channel: K(2), K-bass(2), bass(2)
    int numChannels = 2, hopLen = 4800, hopCount = 0, hopWrite = 0, crestWrite = 0;
    int64_t hopsSeen = 0;
    Hop hop;
    std::array<Hop, numHops> hops {};
    std::array<double, numHops> blockCrests {};
    std::array<bool, numHops> blockCrestValid {};
    double mixPeakMax = 0.0, bassPeakMax = 0.0;
    Histogram hist;

    mutable juce::SpinLock lock;
    BassImpactSnapshot snapshot;
};
} // namespace ml
