#pragma once

#include "Biquad.h"
#include <algorithm>
#include <array>

namespace ml
{
/** Variable-order Butterworth low-pass (order 1..32 => 6..192 dB/oct), built from
    cascaded double-precision biquads. Zero latency (minimum phase). */
template <int MaxChannels>
class ButterworthLowpass
{
public:
    static constexpr int maxOrder = 32;
    static constexpr int maxSections = maxOrder / 2 + 1;

    void setup (double fs, double cutoffHz, int newOrder) noexcept
    {
        newOrder = std::clamp (newOrder, 1, maxOrder);
        cutoffHz = std::clamp (cutoffHz, 1.0, 0.45 * fs);

        if (fs == sampleRate && cutoffHz == cutoff && newOrder == order)
            return;

        const bool structureChanged = (newOrder != order) || (fs != sampleRate);
        sampleRate = fs;
        cutoff = cutoffHz;
        order = newOrder;

        numSections = 0;
        const int pairs = order / 2;

        for (int k = 1; k <= pairs; ++k)
        {
            const double q = 1.0 / (2.0 * std::sin ((2.0 * k - 1.0) * pi / (2.0 * order)));
            coeffs[(size_t) numSections++] = BiquadCoeffs::lowpass (fs, cutoff, q);
        }

        if (order % 2 == 1)
            coeffs[(size_t) numSections++] = BiquadCoeffs::lowpass1 (fs, cutoff);

        if (structureChanged)
            reset();
    }

    void reset() noexcept
    {
        for (auto& ch : state)
            for (auto& s : ch)
                s.reset();
    }

    inline double processSample (int channel, double x) noexcept
    {
        auto& st = state[(size_t) channel];
        for (int i = 0; i < numSections; ++i)
            x = st[(size_t) i].process (coeffs[(size_t) i], x);
        return x;
    }

    double magnitudeAt (double f) const noexcept
    {
        double m = 1.0;
        for (int i = 0; i < numSections; ++i)
            m *= coeffs[(size_t) i].magnitudeAt (sampleRate, f);
        return m;
    }

    int getOrder() const noexcept { return order; }
    double getCutoff() const noexcept { return cutoff; }

private:
    double sampleRate = 0.0, cutoff = 0.0;
    int order = 0, numSections = 0;
    std::array<BiquadCoeffs, maxSections> coeffs {};
    std::array<std::array<BiquadState, maxSections>, (size_t) MaxChannels> state {};
};

/** Slope menu shared by the processor and the GUI. */
struct BassSlope
{
    static constexpr int numChoices = 9;

    static int toOrder (int index) noexcept
    {
        static constexpr int orders[numChoices] = { 1, 2, 3, 4, 6, 8, 12, 16, 32 };
        return orders[std::clamp (index, 0, numChoices - 1)];
    }

    static const char* name (int index) noexcept
    {
        static const char* names[numChoices] = { "6 dB/oct", "12 dB/oct", "18 dB/oct", "24 dB/oct",
                                                 "36 dB/oct", "48 dB/oct", "72 dB/oct", "96 dB/oct",
                                                 "Brickwall" };
        return names[std::clamp (index, 0, numChoices - 1)];
    }
};
} // namespace ml
