#pragma once

#include <juce_dsp/juce_dsp.h>
#include "Biquad.h"
#include <array>

namespace ml
{
/** Band layout used by the bass coach (Hz). Band i spans [edge[i-1], edge[i]). */
struct CoachBands
{
    static constexpr int numEdges = 7;
    static constexpr int numBands = numEdges + 1;
    static constexpr float edges[numEdges] = { 30.0f, 60.0f, 120.0f, 250.0f, 500.0f, 2000.0f, 6000.0f };

    enum Band { rumble = 0, sub, lowBass, upperBass, lowMid, mid, upperMid, high };

    /** Width in octaves used to normalise energy to "per octave" (rumble treated as 15-30 Hz). */
    static double octaves (int band) noexcept
    {
        static constexpr double widths[numBands] = { 1.0, 1.0, 1.0, 1.0599, 1.0, 2.0, 1.585, 1.737 };
        return widths[band];
    }
};

/** Everything the GUI needs to judge the low end. Mean-square energies per band. */
struct CoachSnapshot
{
    std::array<double, CoachBands::numBands> longMid {}, longSide {}, liveMid {}, liveSide {};
    double longCrestDb = 0.0, liveCrestDb = 0.0;      // 30-120 Hz peak-to-RMS (mid)
    double longLowStdDb = 0.0, liveLowStdDb = 0.0;    // window-to-window level spread, 30-120 Hz
    double analysedSeconds = 0.0;                     // gated audio in the long-term statistics
    double liveSeconds = 0.0;
};

/** Butterworth 4th-order LP/HP pair of the same input: |LP|^2 + |HP|^2 = 1, so band energies
    partition the total energy exactly (what we want for measuring, unlike LR4 which sums flat in
    amplitude but dips 3 dB in power at each crossover). */
struct PowerSplit
{
    BiquadCoeffs lp[2], hp[2];
    BiquadState lps[2][2], hps[2][2]; // [channel][section]

    void setup (double fs, double f) noexcept
    {
        static constexpr double q[2] = { 0.54119610014619698, 1.3065629648763766 };
        for (int s = 0; s < 2; ++s)
        {
            lp[s] = BiquadCoeffs::lowpass (fs, f, q[s]);
            hp[s] = BiquadCoeffs::highpass (fs, f, q[s]);
        }
        reset();
    }

    void reset() noexcept
    {
        for (auto& c : lps) for (auto& st : c) st.reset();
        for (auto& c : hps) for (auto& st : c) st.reset();
    }

    inline void process (int ch, double x, double& lo, double& hi) noexcept
    {
        lo = lps[ch][1].process (lp[1], lps[ch][0].process (lp[0], x));
        hi = hps[ch][1].process (hp[1], hps[ch][0].process (hp[0], x));
    }

    inline double lowOnly (int ch, double x) noexcept { return lps[ch][1].process (lp[1], lps[ch][0].process (lp[0], x)); }
    inline double highOnly (int ch, double x) noexcept { return hps[ch][1].process (hp[1], hps[ch][0].process (hp[0], x)); }
};

/** Audio-thread accumulator: splits mid and side into the coach bands (power-complementary) and
    integrates them over 100 ms windows. Only windows that are part of the "music"
    (momentary loudness > -45 LUFS and within 20 LU of the integrated) count toward the
    long-term picture, so silence and quiet intros don't skew it. */
class BassCoachAnalyzer
{
public:
    void prepare (double fs, int /*maxBlock*/)
    {
        sampleRate = fs;
        for (int k = 0; k < CoachBands::numEdges; ++k)
            splits[(size_t) k].setup (fs, CoachBands::edges[k]);
        lowHP.setup (fs, CoachBands::edges[0]);  // 30 Hz
        lowLP.setup (fs, CoachBands::edges[2]);  // 120 Hz
        windowLen = std::max (1, (int) std::lround (0.1 * fs));
        reset();
    }

    void reset() noexcept
    {
        for (auto& s : splits) s.reset();
        lowHP.reset();
        lowLP.reset();
        winMid.fill (0.0); winSide.fill (0.0);
        winCount = 0; winLowPeak = 0.0; winLowEnergy = 0.0;
        sumMid.fill (0.0); sumSide.fill (0.0);
        gatedWindows = 0;
        crestSum = 0.0; crestCount = 0;
        lowMean = lowM2 = 0.0; lowCount = 0;
        live = {};
        liveWindows = 0;
        const juce::SpinLock::ScopedLockType sl (lock);
        snapshot = {};
    }

    void process (const float* l, const float* r, int n, float momentaryLufs, float integratedLufs) noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            const double m = 0.5 * ((double) l[i] + r[i]);
            const double sd = 0.5 * ((double) l[i] - r[i]);
            double restM = m, restS = sd;
            double bandM[CoachBands::numBands], bandS[CoachBands::numBands];

            for (int k = 0; k < CoachBands::numEdges; ++k)
            {
                double lo, hi;
                splits[(size_t) k].process (0, restM, lo, hi);
                bandM[k] = lo; restM = hi;
                splits[(size_t) k].process (1, restS, lo, hi);
                bandS[k] = lo; restS = hi;
            }
            bandM[CoachBands::numEdges] = restM;
            bandS[CoachBands::numEdges] = restS;

            for (int b = 0; b < CoachBands::numBands; ++b)
            {
                winMid[(size_t) b] += bandM[b] * bandM[b];
                winSide[(size_t) b] += bandS[b] * bandS[b];
            }

            const double low = lowLP.lowOnly (0, lowHP.highOnly (0, m)); // 30-120 Hz, mid
            winLowPeak = std::max (winLowPeak, std::abs (low));
            winLowEnergy += low * low;

            if (++winCount >= windowLen)
                endWindow (momentaryLufs, integratedLufs);
        }
    }

    /** Publishes the latest statistics even if a reader holds the lock (blocking; not for the audio
        thread). Call after the last block of an offline / background measurement. */
    void flush() noexcept { publish (true); }

    /** GUI thread. */
    CoachSnapshot getSnapshot() const noexcept
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        return snapshot;
    }

private:
    struct Live
    {
        std::array<double, CoachBands::numBands> mid {}, side {};
        double crest = 0.0, lowMean = 0.0, lowVar = 0.0;
    };

    void endWindow (float momentaryLufs, float integratedLufs) noexcept
    {
        const double inv = 1.0 / winCount;
        std::array<double, CoachBands::numBands> ms {}, ss {};
        for (int b = 0; b < CoachBands::numBands; ++b)
        {
            ms[(size_t) b] = winMid[(size_t) b] * inv;
            ss[(size_t) b] = winSide[(size_t) b] * inv;
        }

        const double lowMs = winLowEnergy * inv;
        const bool lowActive = lowMs > 1.0e-7; // above -70 dBFS
        const double crest = lowActive ? gainToDb (winLowPeak) - powerToDb (lowMs) : 0.0;
        const double lowDb = powerToDb (lowMs);

        const bool musical = momentaryLufs > -45.0f
                             && (integratedLufs <= -199.0f || momentaryLufs > integratedLufs - 20.0f);

        if (musical)
        {
            for (int b = 0; b < CoachBands::numBands; ++b)
            {
                sumMid[(size_t) b] += ms[(size_t) b];
                sumSide[(size_t) b] += ss[(size_t) b];
            }
            ++gatedWindows;

            if (lowActive)
            {
                crestSum += crest;
                ++crestCount;
                // Welford running variance of the low-band level
                ++lowCount;
                const double d = lowDb - lowMean;
                lowMean += d / (double) lowCount;
                lowM2 += d * (lowDb - lowMean);
            }
        }

        if (momentaryLufs > -60.0f)
        {
            const double winSec = 0.1;
            const double a = 1.0 - std::exp (-winSec / 3.0);   // ~3 s memory
            const double av = 1.0 - std::exp (-winSec / 10.0); // level spread over ~10 s

            if (liveWindows == 0)
            {
                live.mid = ms; live.side = ss;
                live.crest = crest; live.lowMean = lowDb; live.lowVar = 0.0;
            }
            else
            {
                for (int b = 0; b < CoachBands::numBands; ++b)
                {
                    live.mid[(size_t) b] += a * (ms[(size_t) b] - live.mid[(size_t) b]);
                    live.side[(size_t) b] += a * (ss[(size_t) b] - live.side[(size_t) b]);
                }
                if (lowActive)
                {
                    live.crest += a * (crest - live.crest);
                    const double d = lowDb - live.lowMean;
                    live.lowMean += av * d;
                    live.lowVar = (1.0 - av) * (live.lowVar + av * d * d);
                }
            }
            ++liveWindows;
        }

        winMid.fill (0.0); winSide.fill (0.0);
        winCount = 0; winLowPeak = 0.0; winLowEnergy = 0.0;

        publish (false);
    }

    /** Fills the snapshot from the running statistics. Blocking only when asked (never on the audio thread). */
    void publish (bool blocking) noexcept
    {
        if (blocking)
        {
            const juce::SpinLock::ScopedLockType sl (lock);
            fillSnapshot();
        }
        else
        {
            const juce::SpinLock::ScopedTryLockType tl (lock); // never block the audio thread
            if (tl.isLocked())
                fillSnapshot();
        }
    }

    /** Caller holds the lock. */
    void fillSnapshot() noexcept
    {
        if (gatedWindows > 0)
            for (int b = 0; b < CoachBands::numBands; ++b)
            {
                snapshot.longMid[(size_t) b] = sumMid[(size_t) b] / (double) gatedWindows;
                snapshot.longSide[(size_t) b] = sumSide[(size_t) b] / (double) gatedWindows;
            }

        snapshot.liveMid = live.mid;
        snapshot.liveSide = live.side;
        snapshot.longCrestDb = crestCount > 0 ? crestSum / (double) crestCount : 0.0;
        snapshot.liveCrestDb = live.crest;
        snapshot.longLowStdDb = lowCount > 1 ? std::sqrt (lowM2 / (double) (lowCount - 1)) : 0.0;
        snapshot.liveLowStdDb = std::sqrt (std::max (0.0, live.lowVar));
        snapshot.analysedSeconds = 0.1 * (double) gatedWindows;
        snapshot.liveSeconds = 0.1 * (double) liveWindows;
    }

    double sampleRate = 48000.0;
    std::array<PowerSplit, CoachBands::numEdges> splits;
    PowerSplit lowHP, lowLP;
    int windowLen = 4800, winCount = 0;
    std::array<double, CoachBands::numBands> winMid {}, winSide {}, sumMid {}, sumSide {};
    double winLowPeak = 0.0, winLowEnergy = 0.0;
    int64_t gatedWindows = 0, crestCount = 0, lowCount = 0, liveWindows = 0;
    double crestSum = 0.0, lowMean = 0.0, lowM2 = 0.0;
    Live live;

    mutable juce::SpinLock lock;
    CoachSnapshot snapshot;
};
} // namespace ml
