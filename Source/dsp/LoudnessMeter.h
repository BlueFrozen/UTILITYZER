#pragma once

#include "Biquad.h"
#include <atomic>
#include <vector>
#include <cstdint>
#include <algorithm>

namespace ml
{
/** ITU-R BS.1770-4 / EBU R128 loudness meter.

    - Momentary (400 ms) and short-term (3 s) are sliding windows updated every
      sample, so the readout has no latency beyond the window itself.
    - Integrated uses 400 ms gating blocks with 75 % overlap, absolute gate -70 LUFS,
      relative gate -10 LU (energy-exact histogram, 0.01 LU gate resolution).
    - Loudness range (EBU Tech 3342): short-term values every 100 ms,
      gates -70 LUFS / -20 LU, LRA = P95 - P10.

    process() runs on the audio thread; the getters are lock-free and safe from any thread. */
class LoudnessMeter
{
public:
    static constexpr float silenceLufs = -200.0f;

    void prepare (double fs)
    {
        sampleRate = fs;
        designKWeighting (fs);

        momLen = std::max (1, (int) std::lround (0.4 * fs));
        stLen  = std::max (momLen + 1, (int) std::lround (3.0 * fs));
        hopLen = std::max (1, (int) std::lround (0.1 * fs));
        ring.assign ((size_t) stLen, 0.0f);

        resetAll();
    }

    /** Clears windows, integrated, LRA and maxima. Audio thread only (use requestReset from elsewhere). */
    void resetAll() noexcept
    {
        std::fill (ring.begin(), ring.end(), 0.0f);
        for (auto& s : kState) { s[0].reset(); s[1].reset(); }
        writeIdx = 0;
        momSum = stSum = 0.0;
        samplesSeen = 0;
        hopCounter = 0;
        integratedHist.clear();
        shortTermHist.clear();
        maxMomentary = maxShortTerm = silenceLufs;
        publish();
        integrated.store (silenceLufs);
        loudnessRange.store (0.0f);
        momentaryMax.store (silenceLufs);
        shortTermMax.store (silenceLufs);
    }

    /** right may be nullptr for a mono signal. */
    void process (const float* left, const float* right, int numSamples) noexcept
    {
        for (int i = 0; i < numSamples; ++i)
        {
            double xl = kState[0][0].process (pre, (double) left[i]);
            xl = kState[0][1].process (rlb, xl);
            double e = xl * xl;

            if (right != nullptr)
            {
                double xr = kState[1][0].process (pre, (double) right[i]);
                xr = kState[1][1].process (rlb, xr);
                e += xr * xr;
            }

            const auto ef = (float) e;
            int momOut = writeIdx - momLen;
            if (momOut < 0)
                momOut += stLen;

            const float leavingShort = ring[(size_t) writeIdx];
            const float leavingMom = ring[(size_t) momOut];
            ring[(size_t) writeIdx] = ef;

            stSum += (double) ef - (double) leavingShort;
            momSum += (double) ef - (double) leavingMom;

            if (++writeIdx == stLen)
                writeIdx = 0;

            if (samplesSeen < (int64_t) stLen)
                ++samplesSeen;

            if (++hopCounter >= hopLen)
            {
                hopCounter = 0;
                onHop();
            }
        }

        publish();
    }

    float getMomentary() const noexcept      { return momentary.load (std::memory_order_relaxed); }
    float getShortTerm() const noexcept      { return shortTerm.load (std::memory_order_relaxed); }
    float getIntegrated() const noexcept     { return integrated.load (std::memory_order_relaxed); }
    float getLoudnessRange() const noexcept  { return loudnessRange.load (std::memory_order_relaxed); }
    float getMomentaryMax() const noexcept   { return momentaryMax.load (std::memory_order_relaxed); }
    float getShortTermMax() const noexcept   { return shortTermMax.load (std::memory_order_relaxed); }

    static double energyToLufs (double meanSquareSum) noexcept
    {
        return meanSquareSum > 1.0e-20 ? -0.691 + 10.0 * std::log10 (meanSquareSum) : (double) silenceLufs;
    }

    // Exposed for the unit tests
    const BiquadCoeffs& getPreFilter() const noexcept { return pre; }
    const BiquadCoeffs& getRlbFilter() const noexcept { return rlb; }

private:
    struct Histogram
    {
        static constexpr double lowLufs = -70.0, step = 0.01;
        static constexpr int numBins = 8000; // -70 .. +10 LUFS

        std::vector<uint32_t> counts = std::vector<uint32_t> ((size_t) numBins, 0u);
        std::vector<double> energies = std::vector<double> ((size_t) numBins, 0.0);
        uint64_t totalCount = 0;
        double totalEnergy = 0.0;

        void clear()
        {
            std::fill (counts.begin(), counts.end(), 0u);
            std::fill (energies.begin(), energies.end(), 0.0);
            totalCount = 0;
            totalEnergy = 0.0;
        }

        static int binFor (double lufs) noexcept
        {
            return std::clamp ((int) std::floor ((lufs - lowLufs) / step), 0, numBins - 1);
        }

        static double centre (int bin) noexcept { return lowLufs + (bin + 0.5) * step; }

        static int firstBinAtOrAbove (double gateLufs) noexcept
        {
            return std::clamp ((int) std::ceil ((gateLufs - lowLufs) / step - 0.5), 0, numBins);
        }

        void add (double lufs, double energy) noexcept
        {
            const int b = binFor (lufs);
            ++counts[(size_t) b];
            energies[(size_t) b] += energy;
            ++totalCount;
            totalEnergy += energy;
        }
    };

    void designKWeighting (double fs) noexcept { designKWeighting (fs, pre, rlb); }

public:
    /** BS.1770 K-weighting (shelf + RLB high-pass) for any sample rate. */
    static void designKWeighting (double fs, BiquadCoeffs& pre, BiquadCoeffs& rlb) noexcept
    {
        // Stage 1: high-shelf (head model). Analytic form valid at any sample rate,
        // identical to the BS.1770 table at 48 kHz.
        {
            const double f0 = 1681.974450955533, gainDb = 3.999843853973347, q = 0.7071752369554196;
            const double k = std::tan (pi * f0 / fs);
            const double vh = std::pow (10.0, gainDb / 20.0);
            const double vb = std::pow (vh, 0.4996667741545416);
            const double a0 = 1.0 + k / q + k * k;
            pre.b0 = (vh + vb * k / q + k * k) / a0;
            pre.b1 = 2.0 * (k * k - vh) / a0;
            pre.b2 = (vh - vb * k / q + k * k) / a0;
            pre.a1 = 2.0 * (k * k - 1.0) / a0;
            pre.a2 = (1.0 - k / q + k * k) / a0;
        }
        // Stage 2: RLB high-pass
        {
            const double f0 = 38.13547087602444, q = 0.5003270373238773;
            const double k = std::tan (pi * f0 / fs);
            const double a0 = 1.0 + k / q + k * k;
            rlb.b0 = 1.0;
            rlb.b1 = -2.0;
            rlb.b2 = 1.0;
            rlb.a1 = 2.0 * (k * k - 1.0) / a0;
            rlb.a2 = (1.0 - k / q + k * k) / a0;
        }
    }

private:
    void onHop() noexcept
    {
        bool changed = false;

        if (samplesSeen >= (int64_t) momLen)
        {
            const double e = std::max (0.0, momSum) / momLen;
            const double l = energyToLufs (e);
            maxMomentary = std::max (maxMomentary, (float) l);

            if (l > -70.0)
            {
                integratedHist.add (l, e);
                changed = true;
            }
        }

        if (samplesSeen >= (int64_t) stLen)
        {
            const double e = std::max (0.0, stSum) / stLen;
            const double l = energyToLufs (e);
            maxShortTerm = std::max (maxShortTerm, (float) l);

            if (l > -70.0)
            {
                shortTermHist.add (l, e);
                changed = true;
            }
        }

        momentaryMax.store (maxMomentary, std::memory_order_relaxed);
        shortTermMax.store (maxShortTerm, std::memory_order_relaxed);

        if (changed)
        {
            integrated.store ((float) computeIntegrated(), std::memory_order_relaxed);
            loudnessRange.store ((float) computeLra(), std::memory_order_relaxed);
        }
    }

    double computeIntegrated() const noexcept
    {
        const auto& h = integratedHist;
        if (h.totalCount == 0)
            return silenceLufs;

        const double gate = energyToLufs (h.totalEnergy / (double) h.totalCount) - 10.0;
        uint64_t n = 0;
        double sum = 0.0;

        for (int b = Histogram::firstBinAtOrAbove (gate); b < Histogram::numBins; ++b)
        {
            n += h.counts[(size_t) b];
            sum += h.energies[(size_t) b];
        }

        return n > 0 ? energyToLufs (sum / (double) n) : (double) silenceLufs;
    }

    double computeLra() const noexcept
    {
        const auto& h = shortTermHist;
        if (h.totalCount == 0)
            return 0.0;

        const double gate = energyToLufs (h.totalEnergy / (double) h.totalCount) - 20.0;
        const int first = Histogram::firstBinAtOrAbove (gate);

        uint64_t n = 0;
        for (int b = first; b < Histogram::numBins; ++b)
            n += h.counts[(size_t) b];

        if (n < 2)
            return 0.0;

        auto percentile = [&] (double p)
        {
            const auto target = (uint64_t) std::max (1.0, std::ceil (p * (double) n));
            uint64_t cum = 0;
            for (int b = first; b < Histogram::numBins; ++b)
            {
                cum += h.counts[(size_t) b];
                if (cum >= target)
                    return Histogram::centre (b);
            }
            return Histogram::centre (Histogram::numBins - 1);
        };

        return std::max (0.0, percentile (0.95) - percentile (0.10));
    }

    void publish() noexcept
    {
        momentary.store ((float) energyToLufs (std::max (0.0, momSum) / std::max (1, momLen)), std::memory_order_relaxed);
        shortTerm.store ((float) energyToLufs (std::max (0.0, stSum) / std::max (1, stLen)), std::memory_order_relaxed);
    }

    double sampleRate = 48000.0;
    BiquadCoeffs pre, rlb;
    BiquadState kState[2][2];

    std::vector<float> ring;
    int momLen = 1, stLen = 2, hopLen = 1, writeIdx = 0, hopCounter = 0;
    int64_t samplesSeen = 0;
    double momSum = 0.0, stSum = 0.0;
    float maxMomentary = silenceLufs, maxShortTerm = silenceLufs;

    Histogram integratedHist, shortTermHist;

    std::atomic<float> momentary { silenceLufs }, shortTerm { silenceLufs }, integrated { silenceLufs },
                       loudnessRange { 0.0f }, momentaryMax { silenceLufs }, shortTermMax { silenceLufs };
};
} // namespace ml
