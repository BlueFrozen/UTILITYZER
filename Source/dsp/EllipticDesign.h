#pragma once

#include "Biquad.h"
#include <algorithm>
#include <complex>
#include <vector>

namespace ml
{
/** Elliptic (Cauer) lowpass: the analog prototype is designed once, then a digital lowpass for any
    passband edge comes from the bilinear transform prewarped at that edge. That makes retuning
    cheap and allocation-free (fine on the audio thread), at any cutoff down to a fraction of a hertz.

    Prototype after S. J. Orfanidis, "Lecture Notes on Elliptic Filter Design" (Rutgers, 2006):
    Landen transformations for the Jacobi elliptic functions cd / sn and their inverses, the
    degree equation solved through the nome. */
class EllipticLowpass
{
public:
    using cplx = std::complex<double>;
    static constexpr int maxSections = 16;

    /** passbandRippleDb > 0 (e.g. 0.01), stopbandDb > 0 (e.g. 100), selectivity = Ws / Wp > 1. */
    void design (double passbandRippleDb, double stopbandDb, double selectivity)
    {
        const double ep = std::sqrt (std::pow (10.0, passbandRippleDb / 10.0) - 1.0);
        const double es = std::sqrt (std::pow (10.0, stopbandDb / 10.0) - 1.0);
        const double k = 1.0 / selectivity, k1 = ep / es;

        const double exactOrder = (ellipK (k) * ellipKprime (k1)) / (ellipKprime (k) * ellipK (k1));
        order = std::clamp ((int) std::ceil (exactOrder - 1.0e-9), 1, 2 * maxSections - 1);
        modulus = degree (order, k1); // the exact order meets the specs with a slightly sharper transition

        zeros.clear();
        poles.clear();
        const int pairs = order / 2;
        for (int i = 1; i <= pairs; ++i)
        {
            const double ui = (2.0 * i - 1.0) / order;
            const double zeta = cde (cplx (ui, 0.0), modulus).real();
            zeros.push_back (cplx (0.0, 1.0 / (modulus * zeta)));
        }

        const cplx j (0.0, 1.0);
        const double v0 = (-j * asne (j / ep, k1)).real() / order;
        for (int i = 1; i <= pairs; ++i)
        {
            const double ui = (2.0 * i - 1.0) / order;
            const cplx p = j * cde (cplx (ui, -v0), modulus);
            poles.push_back (cplx (-std::abs (p.real()), std::abs (p.imag()))); // left half plane
        }

        hasRealPole = (order % 2) == 1;
        realPole = hasRealPole ? -std::abs ((j * sne (j * v0, modulus)).real()) : 0.0;
        dcGain = hasRealPole ? 1.0 : 1.0 / std::sqrt (1.0 + ep * ep);
    }

    int getOrder() const noexcept { return order; }
    int getNumSections() const noexcept { return (int) poles.size() + (hasRealPole ? 1 : 0); }
    /** Stopband edge / passband edge actually achieved (<= the requested selectivity). */
    double getSelectivity() const noexcept { return 1.0 / modulus; }

    /** Digital lowpass with its passband edge at fp (Hz) for sample rate fs. Returns the number of
        sections written (each unity gain at DC, the overall ripple offset in the first). */
    int digital (double fp, double fs, BiquadCoeffs* out, int maxOut) const noexcept
    {
        const double w = std::tan (pi * std::clamp (fp, 1.0e-9 * fs, 0.4999 * fs) / fs); // prewarp
        int n = 0;
        for (size_t i = 0; i < poles.size() && n < maxOut; ++i)
        {
            const cplx p = poles[i] * w, z = zeros[i] * w;
            const double a = -2.0 * p.real(), c = std::norm (p), wz2 = std::norm (z);
            const double a0 = 1.0 + a + c;
            const double g = c / wz2; // unity gain at DC
            BiquadCoeffs b;
            b.b0 = g * (1.0 + wz2) / a0;
            b.b1 = g * 2.0 * (wz2 - 1.0) / a0;
            b.b2 = b.b0;
            b.a1 = 2.0 * (c - 1.0) / a0;
            b.a2 = (1.0 - a + c) / a0;
            out[n++] = b;
        }
        if (hasRealPole && n < maxOut)
        {
            const double p = realPole * w;
            const double a0 = 1.0 - p;
            BiquadCoeffs b;
            b.b0 = b.b1 = -p / a0;
            b.b2 = 0.0;
            b.a1 = (-1.0 - p) / a0;
            b.a2 = 0.0;
            out[n++] = b;
        }
        if (n > 0)
        {
            out[0].b0 *= dcGain;
            out[0].b1 *= dcGain;
            out[0].b2 *= dcGain;
        }
        return n;
    }

    //==============================================================================
    /** Complete elliptic integral of the first kind K(k). */
    static double ellipK (double k) noexcept
    {
        if (k <= 0.0)
            return 0.5 * pi;
        const double kp = std::sqrt ((1.0 - k) * (1.0 + k));
        if (kp < 1.0e-6)
            return asymptoticK (kp);
        double prod = 1.0;
        for (double v : landen (k))
            prod *= 1.0 + v;
        return 0.5 * pi * prod;
    }

    /** K'(k) = K(sqrt(1 - k^2)), accurate for tiny k. */
    static double ellipKprime (double k) noexcept
    {
        if (k < 1.0e-6)
            return asymptoticK (k);
        return ellipK (std::sqrt ((1.0 - k) * (1.0 + k)));
    }

    /** cd(u K, k) for complex u. */
    static cplx cde (cplx u, double k)
    {
        const auto v = landen (k);
        cplx w = std::cos (u * (0.5 * pi));
        for (int n = (int) v.size() - 1; n >= 0; --n)
            w = (1.0 + v[(size_t) n]) * w / (1.0 + v[(size_t) n] * w * w);
        return w;
    }

    /** sn(u K, k) for complex u. */
    static cplx sne (cplx u, double k)
    {
        const auto v = landen (k);
        cplx w = std::sin (u * (0.5 * pi));
        for (int n = (int) v.size() - 1; n >= 0; --n)
            w = (1.0 + v[(size_t) n]) * w / (1.0 + v[(size_t) n] * w * w);
        return w;
    }

    /** Inverse of cde: u with cd(u K, k) = w. */
    static cplx acde (cplx w, double k)
    {
        const auto v = landen (k);
        double prev = k;
        for (double vn : v)
        {
            w = w / (1.0 + std::sqrt (1.0 - w * w * (prev * prev))) * (2.0 / (1.0 + vn));
            prev = vn;
        }
        cplx u = (2.0 / pi) * std::acos (w);
        const double r = ellipKprime (k) / ellipK (k);
        return { srem (u.real(), 4.0), srem (u.imag(), 2.0 * r) };
    }

    /** Inverse of sne. */
    static cplx asne (cplx w, double k) { return 1.0 - acde (w, k); }

    /** Solves the degree equation N K'(k)/K(k) = K'(k1)/K(k1) for k, through the nome. */
    static double degree (int n, double k1) noexcept
    {
        const double q1 = std::exp (-pi * ellipKprime (k1) / ellipK (k1));
        const double q = std::exp (std::log (q1) / n);
        double b = 0.0, a = 0.0;
        for (int m = 0; m <= 10; ++m)
            b += std::pow (q, (double) m * (m + 1));
        for (int m = 1; m <= 10; ++m)
            a += std::pow (q, (double) m * m);
        a = 1.0 + 2.0 * a;
        return std::min (4.0 * std::sqrt (q) * (b / a) * (b / a), 1.0 - 1.0e-15);
    }

private:
    static std::vector<double> landen (double k)
    {
        std::vector<double> v;
        if (k <= 0.0 || k >= 1.0)
            return v;
        for (int i = 0; i < 24; ++i)
        {
            const double kp = std::sqrt ((1.0 - k) * (1.0 + k));
            k = k / (1.0 + kp);
            k *= k;
            v.push_back (k);
            if (k < 1.0e-16)
                break;
        }
        return v;
    }

    static double asymptoticK (double kSmallComplement) noexcept
    {
        // K(k) for k -> 1, written in the complementary modulus k' (Orfanidis eq. for k' < 1e-6)
        const double l = -std::log (kSmallComplement / 4.0);
        return l + (l - 1.0) * kSmallComplement * kSmallComplement / 4.0;
    }

    static double srem (double x, double y) noexcept { return x - y * std::round (x / y); }

    int order = 0;
    double modulus = 0.5, realPole = 0.0, dcGain = 1.0;
    bool hasRealPole = false;
    std::vector<cplx> zeros, poles;
};
} // namespace ml
