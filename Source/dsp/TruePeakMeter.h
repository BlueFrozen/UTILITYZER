#pragma once

#include "Biquad.h"
#include <array>
#include <atomic>
#include <algorithm>

namespace ml
{
/** 4x oversampled true-peak meter (BS.1770-4 Annex 2 method) using a Kaiser-windowed
    sinc polyphase interpolator. Metering only: it never touches the audio path,
    so it adds no latency to the plugin. */
class TruePeakMeter
{
public:
    static constexpr int factor = 4;
    static constexpr int taps = 24; // per phase => 96-tap prototype

    TruePeakMeter() { design(); }

    /** Full reset (prepare time). */
    void reset() noexcept
    {
        for (auto& h : history)
            h.fill (0.0f);
        idx = { 0, 0 };
        resetMax();
    }

    /** Clears only the held maximum. Never clear the interpolator history mid-signal:
        the artificial step would read as a false overshoot. */
    void resetMax() noexcept
    {
        maxLinear = 0.0f;
        maxDb.store (-200.0f);
    }

    /** Returns the block's true peak (linear) for this channel and updates the running maximum. */
    float process (int channel, const float* x, int numSamples) noexcept
    {
        auto& h = history[(size_t) channel];
        int& w = idx[(size_t) channel];
        float peak = 0.0f;

        for (int i = 0; i < numSamples; ++i)
        {
            w = (w == 0 ? taps : w) - 1;
            h[(size_t) w] = h[(size_t) (w + taps)] = x[i];
            const float* hp = h.data() + w;

            peak = std::max (peak, std::abs (x[i]));

            for (int p = 1; p < factor; ++p)
            {
                const float* c = coeffs[(size_t) p].data();
                float y = 0.0f;
                for (int k = 0; k < taps; ++k)
                    y += c[k] * hp[k];
                peak = std::max (peak, std::abs (y));
            }
        }

        if (peak > maxLinear)
        {
            maxLinear = peak;
            maxDb.store ((float) gainToDb (peak), std::memory_order_relaxed);
        }

        return peak;
    }

    float getMaxDb() const noexcept { return maxDb.load (std::memory_order_relaxed); }

private:
    static double besselI0 (double x) noexcept
    {
        double sum = 1.0, term = 1.0;
        for (int k = 1; k < 50; ++k)
        {
            term *= (x / (2.0 * k)) * (x / (2.0 * k));
            sum += term;
            if (term < 1.0e-12 * sum)
                break;
        }
        return sum;
    }

    void design() noexcept
    {
        constexpr double beta = 7.0;
        constexpr double centre = factor * taps / 2.0; // 48: multiple of factor, so phase 0 == input sample
        const double i0b = besselI0 (beta);

        for (int p = 1; p < factor; ++p)
        {
            double sum = 0.0;
            for (int k = 0; k < taps; ++k)
            {
                const double n = factor * k + p;
                const double t = (n - centre) / factor;
                const double sinc = std::abs (t) < 1.0e-12 ? 1.0 : std::sin (pi * t) / (pi * t);
                const double r = (n - centre) / centre;
                const double win = besselI0 (beta * std::sqrt (std::max (0.0, 1.0 - r * r))) / i0b;
                coeffs[(size_t) p][(size_t) k] = (float) (sinc * win);
                sum += sinc * win;
            }
            for (auto& c : coeffs[(size_t) p])
                c = (float) (c / sum); // unity DC gain per phase
        }
    }

    std::array<std::array<float, taps>, factor> coeffs {};
    std::array<std::array<float, 2 * taps>, 2> history {};
    std::array<int, 2> idx { 0, 0 };
    float maxLinear = 0.0f;
    std::atomic<float> maxDb { -200.0f };
};
} // namespace ml
