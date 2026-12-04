#pragma once

#include <juce_dsp/juce_dsp.h>
#include "Biquad.h"
#include <array>
#include <atomic>
#include <vector>

namespace ml
{
/** Up to 6 bands, Linkwitz-Riley 24 dB/oct, phase-compensated so all bands sum to an
    all-pass (flat magnitude). Each band carries a level and correlation meter.
    Zero latency (IIR only). */
class BandSplitter
{
public:
    static constexpr int maxBands = 6;
    static constexpr int maxCrossovers = maxBands - 1;
    using LR = juce::dsp::LinkwitzRileyFilter<float>;

    void prepare (double fs, int maxBlock)
    {
        sampleRate = fs;
        blockCapacity = std::max (1, maxBlock);
        const juce::dsp::ProcessSpec spec { fs, (juce::uint32) blockCapacity, 2 };

        for (auto& s : splits)
        {
            s.prepare (spec);
            s.setType (juce::dsp::LinkwitzRileyFilterType::lowpass);
        }

        for (auto& row : allpasses)
            for (auto& a : row)
            {
                a.prepare (spec);
                a.setType (juce::dsp::LinkwitzRileyFilterType::allpass);
            }

        for (int b = 0; b < maxBands; ++b)
        {
            bandL[(size_t) b].assign ((size_t) blockCapacity, 0.0f);
            bandR[(size_t) b].assign ((size_t) blockCapacity, 0.0f);
            meters[(size_t) b] = {};
        }

        cutoffs.fill (-1.0f);
        currentNumBands = -1;
        meterCoeff = 1.0 - std::exp (-1.0 / (0.3 * fs));
    }

    /** The crossovers the splitter really uses for these requests: ascending, each at least 12 %
        (about 1/6 octave) above the one below (the first above 11.2 Hz), none above 45 % of the
        sample rate. The displays use the same rule, so a line sits exactly where the audio splits. */
    static std::array<float, maxCrossovers> orderedCrossovers (const float* requestedHz, double fs) noexcept
    {
        std::array<float, maxCrossovers> out {};
        const float top = (float) (0.45 * fs), nyquistGuard = (float) (0.49 * fs);
        float prev = 10.0f;
        for (int k = 0; k < maxCrossovers; ++k)
        {
            const float lo = prev * 1.12f;
            prev = std::clamp (requestedHz[k], lo, std::max (lo, top));
            out[(size_t) k] = std::min (prev, nyquistGuard); // the filters stay valid even when crammed at the top
        }
        return out;
    }

    /** requestedHz: maxCrossovers values. Enforces ascending order (>= 1/6 octave apart). */
    void setLayout (int numBands, const float* requestedHz) noexcept
    {
        numBands = std::clamp (numBands, 1, maxBands);

        if (numBands != currentNumBands)
        {
            for (auto& s : splits) s.reset();
            for (auto& row : allpasses) for (auto& a : row) a.reset();
            for (auto& m : meters) m = {};
            currentNumBands = numBands;
            numBandsForGui.store (numBands, std::memory_order_relaxed);
        }

        const auto ordered = orderedCrossovers (requestedHz, sampleRate);
        for (int k = 0; k < maxCrossovers; ++k)
        {
            const float f = ordered[(size_t) k];
            if (k < numBands - 1)
            {
                effective[(size_t) k].store (f, std::memory_order_relaxed);

                if (f != cutoffs[(size_t) k])
                {
                    cutoffs[(size_t) k] = f;
                    splits[(size_t) k].setCutoffFrequency (f);
                    for (int b = 0; b < k; ++b)
                        allpasses[(size_t) b][(size_t) k].setCutoffFrequency (f);
                }
            }
        }
    }

    void process (const float* l, const float* r, int n) noexcept
    {
        jassert (n <= blockCapacity);
        const int nb = std::max (1, currentNumBands);

        for (int i = 0; i < n; ++i)
        {
            float restL = l[i], restR = r[i];

            for (int k = 0; k < nb - 1; ++k)
            {
                float lo, hi;
                splits[(size_t) k].processSample (0, restL, lo, hi);
                bandL[(size_t) k][(size_t) i] = lo;
                restL = hi;
                splits[(size_t) k].processSample (1, restR, lo, hi);
                bandR[(size_t) k][(size_t) i] = lo;
                restR = hi;
            }

            bandL[(size_t) (nb - 1)][(size_t) i] = restL;
            bandR[(size_t) (nb - 1)][(size_t) i] = restR;

            // Lower bands get the all-pass of every crossover above them -> coherent sum
            for (int b = 0; b < nb - 2; ++b)
                for (int j = b + 1; j < nb - 1; ++j)
                {
                    auto& ap = allpasses[(size_t) b][(size_t) j];
                    bandL[(size_t) b][(size_t) i] = ap.processSample (0, bandL[(size_t) b][(size_t) i]);
                    bandR[(size_t) b][(size_t) i] = ap.processSample (1, bandR[(size_t) b][(size_t) i]);
                }
        }

        for (int b = 0; b < nb; ++b)
        {
            auto& m = meters[(size_t) b];
            const float* bl = bandL[(size_t) b].data();
            const float* br = bandR[(size_t) b].data();

            for (int i = 0; i < n; ++i)
            {
                const double a = bl[i], c = br[i];
                m.ll += meterCoeff * (a * a - m.ll);
                m.rr += meterCoeff * (c * c - m.rr);
                m.lr += meterCoeff * (a * c - m.lr);
            }

            const double denom = std::sqrt (m.ll * m.rr);
            levelDb[(size_t) b].store ((float) powerToDb (0.5 * (m.ll + m.rr)), std::memory_order_relaxed);
            correlation[(size_t) b].store (denom > 1.0e-14 ? (float) std::clamp (m.lr / denom, -1.0, 1.0) : 1.0f,
                                           std::memory_order_relaxed);
        }
    }

    /** Any thread (the editor reads it while the audio thread may change the layout). */
    int getNumBands() const noexcept                 { return std::max (1, numBandsForGui.load (std::memory_order_relaxed)); }
    const float* getBandL (int b) const noexcept     { return bandL[(size_t) b].data(); }
    const float* getBandR (int b) const noexcept     { return bandR[(size_t) b].data(); }
    float getLevelDb (int b) const noexcept          { return levelDb[(size_t) b].load (std::memory_order_relaxed); }
    float getCorrelation (int b) const noexcept      { return correlation[(size_t) b].load (std::memory_order_relaxed); }
    float getEffectiveCrossover (int k) const noexcept { return effective[(size_t) k].load (std::memory_order_relaxed); }

private:
    struct Meter { double ll = 0.0, rr = 0.0, lr = 0.0; };

    double sampleRate = 48000.0, meterCoeff = 0.001;
    int blockCapacity = 1, currentNumBands = -1;

    std::array<LR, maxCrossovers> splits;
    std::array<std::array<LR, maxCrossovers>, maxCrossovers> allpasses;
    std::array<float, maxCrossovers> cutoffs {};
    std::array<std::vector<float>, maxBands> bandL, bandR;
    std::array<Meter, maxBands> meters {};

    std::array<std::atomic<float>, maxBands> levelDb {}, correlation {};
    std::array<std::atomic<float>, maxCrossovers> effective {};
    std::atomic<int> numBandsForGui { 1 };
};
} // namespace ml
