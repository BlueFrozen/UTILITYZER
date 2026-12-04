#pragma once

#include <cmath>
#include <complex>

namespace ml
{
constexpr double pi = 3.14159265358979323846;

/** Normalised biquad coefficients (a0 == 1). Designs use the bilinear transform with
    pre-warping, so the cutoff lands exactly where it is asked to. */
struct BiquadCoeffs
{
    double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;

    static BiquadCoeffs lowpass (double fs, double f, double q) noexcept
    {
        const double w0 = 2.0 * pi * f / fs, cw = std::cos (w0), alpha = std::sin (w0) / (2.0 * q);
        const double a0 = 1.0 + alpha;
        BiquadCoeffs c;
        c.b0 = 0.5 * (1.0 - cw) / a0;
        c.b1 = (1.0 - cw) / a0;
        c.b2 = c.b0;
        c.a1 = -2.0 * cw / a0;
        c.a2 = (1.0 - alpha) / a0;
        return c;
    }

    static BiquadCoeffs highpass (double fs, double f, double q) noexcept
    {
        const double w0 = 2.0 * pi * f / fs, cw = std::cos (w0), alpha = std::sin (w0) / (2.0 * q);
        const double a0 = 1.0 + alpha;
        BiquadCoeffs c;
        c.b0 = 0.5 * (1.0 + cw) / a0;
        c.b1 = -(1.0 + cw) / a0;
        c.b2 = c.b0;
        c.a1 = -2.0 * cw / a0;
        c.a2 = (1.0 - alpha) / a0;
        return c;
    }

    static BiquadCoeffs lowpass1 (double fs, double f) noexcept
    {
        const double k = std::tan (pi * f / fs);
        BiquadCoeffs c;
        c.b0 = k / (1.0 + k);
        c.b1 = c.b0;
        c.b2 = 0.0;
        c.a1 = (k - 1.0) / (k + 1.0);
        c.a2 = 0.0;
        return c;
    }

    double magnitudeAt (double fs, double f) const noexcept
    {
        const std::complex<double> z1 = std::polar (1.0, -2.0 * pi * f / fs);
        const auto z2 = z1 * z1;
        return std::abs ((b0 + b1 * z1 + b2 * z2) / (1.0 + a1 * z1 + a2 * z2));
    }
};

/** Transposed direct form II state, double precision (stable for steep, low-frequency filters). */
struct BiquadState
{
    double z1 = 0.0, z2 = 0.0;

    inline double process (const BiquadCoeffs& c, double x) noexcept
    {
        const double y = c.b0 * x + z1;
        z1 = c.b1 * x - c.a1 * y + z2;
        z2 = c.b2 * x - c.a2 * y;
        return y;
    }

    void reset() noexcept { z1 = z2 = 0.0; }
};

/** NaN / Inf become silence and absurd values are held at +120 dBFS (normal audio is untouched).
    One bad sample from outside would otherwise stay in every filter that keeps state - meters,
    the DC filter, the phase all-pass, the crossovers - and break them until a reload.
    Returns true if anything was changed. */
inline bool sanitise (float* x, int n) noexcept
{
    constexpr float limit = 1.0e6f; // +120 dBFS
    bool changed = false;
    for (int i = 0; i < n; ++i)
    {
        const float v = x[i];
        if (! (std::abs (v) <= limit)) // false for NaN and Inf too
        {
            x[i] = std::isfinite (v) ? std::copysign (limit, v) : 0.0f;
            changed = true;
        }
    }
    return changed;
}

inline double gainToDb (double g, double floorDb = -200.0) noexcept
{
    return g > 0.0 ? std::fmax (20.0 * std::log10 (g), floorDb) : floorDb;
}

inline double powerToDb (double p, double floorDb = -200.0) noexcept
{
    return p > 0.0 ? std::fmax (10.0 * std::log10 (p), floorDb) : floorDb;
}
} // namespace ml
