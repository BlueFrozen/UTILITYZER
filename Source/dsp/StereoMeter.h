#pragma once

#include "Biquad.h"
#include <atomic>
#include <algorithm>

namespace ml
{
/** Phase correlation, side/mid ratio and sample peaks (300 ms integration). */
class StereoMeter
{
public:
    void prepare (double fs) noexcept
    {
        coeff = 1.0 - std::exp (-1.0 / (0.3 * fs));
        reset();
    }

    void reset() noexcept
    {
        ll = rr = lr = 0.0;
        resetMax();
    }

    void resetMax() noexcept
    {
        maxPeakLinear = 0.0f;
        maxSamplePeakDb.store (-200.0f);
    }

    void process (const float* l, const float* r, int n) noexcept
    {
        float pk = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            const double a = l[i], b = r[i];
            ll += coeff * (a * a - ll);
            rr += coeff * (b * b - rr);
            lr += coeff * (a * b - lr);
            pk = std::max ({ pk, std::abs (l[i]), std::abs (r[i]) });
        }

        const double denom = std::sqrt (ll * rr);
        correlation.store (denom > 1.0e-12 ? (float) std::clamp (lr / denom, -1.0, 1.0) : 1.0f, std::memory_order_relaxed);

        // mid = (l+r)/2, side = (l-r)/2  =>  power from the running moments
        const double mid = 0.25 * (ll + rr + 2.0 * lr), side = 0.25 * (ll + rr - 2.0 * lr);
        sideToMidDb.store ((float) (powerToDb (std::max (side, 0.0)) - powerToDb (std::max (mid, 1.0e-20))), std::memory_order_relaxed);
        rmsDb.store ((float) powerToDb (0.5 * (ll + rr)), std::memory_order_relaxed);

        blockPeakDb.store ((float) gainToDb (pk), std::memory_order_relaxed);
        if (pk > maxPeakLinear)
        {
            maxPeakLinear = pk;
            maxSamplePeakDb.store ((float) gainToDb (pk), std::memory_order_relaxed);
        }
    }

    float getCorrelation() const noexcept    { return correlation.load (std::memory_order_relaxed); }
    float getSideToMidDb() const noexcept    { return sideToMidDb.load (std::memory_order_relaxed); }
    float getRmsDb() const noexcept          { return rmsDb.load (std::memory_order_relaxed); }
    float getBlockPeakDb() const noexcept    { return blockPeakDb.load (std::memory_order_relaxed); }
    float getMaxSamplePeakDb() const noexcept { return maxSamplePeakDb.load (std::memory_order_relaxed); }

private:
    double coeff = 0.001, ll = 0.0, rr = 0.0, lr = 0.0;
    float maxPeakLinear = 0.0f;
    std::atomic<float> correlation { 1.0f }, sideToMidDb { -200.0f }, rmsDb { -200.0f },
                       blockPeakDb { -200.0f }, maxSamplePeakDb { -200.0f };
};
} // namespace ml
