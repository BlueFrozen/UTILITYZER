#pragma once

#include "Biquad.h"
#include <utility>
#include <vector>

namespace ml
{
/** FFT of 2^k real samples in split form: re[] and im[] of size / 2 + 1 bins. Radix-4 Stockham (in
    order, no bit reversal). prepare() allocates, forward() and inverse() never do. */
class RealFft
{
public:
    /** numPoints: a power of two, 8 or more. */
    void prepare (int numPoints)
    {
        n = numPoints;
        h = n / 2;
        stages.clear();
        twiddles.clear();
        for (int m = h; m > 1;) // radix 4 as long as possible, then one radix 2
        {
            Stage s;
            s.radix = m % 4 == 0 ? 4 : 2;
            s.span = m / s.radix;
            s.offset = twiddles.size();
            for (int k = 0; k < s.span; ++k)
                for (int j = 1; j < s.radix; ++j)
                {
                    const double a = -2.0 * pi * (double) (j * k) / (double) m;
                    twiddles.push_back ((float) std::cos (a));
                    twiddles.push_back ((float) std::sin (a));
                }
            stages.push_back (s);
            m = s.span;
        }
        splitCos.resize ((size_t) h + 1);
        splitSin.resize ((size_t) h + 1);
        for (int k = 0; k <= h; ++k)
        {
            splitCos[(size_t) k] = (float) std::cos (2.0 * pi * k / n);
            splitSin[(size_t) k] = (float) -std::sin (2.0 * pi * k / n);
        }
        for (auto* v : { &aRe, &aIm, &bRe, &bIm })
            v->assign ((size_t) h, 0.0f);
    }

    int size() const noexcept { return n; }

    void forward (const float* x, float* re, float* im) noexcept
    {
        for (int i = 0; i < h; ++i)
        {
            aRe[(size_t) i] = x[2 * i];
            aIm[(size_t) i] = x[2 * i + 1];
        }
        run();
        const float* zr = outRe;
        const float* zi = outIm;
        re[0] = zr[0] + zi[0];
        im[0] = 0.0f;
        re[h] = zr[0] - zi[0];
        im[h] = 0.0f;
        for (int k = 1; k < h; ++k)
        {
            const float a = zr[k], b = zi[k], c = zr[h - k], d = -zi[h - k];
            const float evenRe = 0.5f * (a + c), evenIm = 0.5f * (b + d);
            const float oddRe = 0.5f * (b - d), oddIm = -0.5f * (a - c);
            const float wr = splitCos[(size_t) k], wi = splitSin[(size_t) k];
            re[k] = evenRe + wr * oddRe - wi * oddIm;
            im[k] = evenIm + wr * oddIm + wi * oddRe;
        }
    }

    /** Scaled, so that inverse (forward (x)) is x. The imaginary parts of the first and last bin are ignored. */
    void inverse (const float* re, const float* im, float* x) noexcept
    {
        const float scale = 1.0f / (float) h;
        // the half-size complex spectrum, conjugated: the forward transform then gives the inverse
        aRe[0] = 0.5f * (re[0] + re[h]) * scale;
        aIm[0] = -0.5f * (re[0] - re[h]) * scale;
        for (int k = 1; k < h; ++k)
        {
            const float a = re[k], b = im[k], c = re[h - k], d = -im[h - k];
            const float evenRe = 0.5f * (a + c), evenIm = 0.5f * (b + d);
            const float diffRe = 0.5f * (a - c), diffIm = 0.5f * (b - d);
            const float wr = splitCos[(size_t) k], wi = -splitSin[(size_t) k];
            const float oddRe = diffRe * wr - diffIm * wi, oddIm = diffRe * wi + diffIm * wr;
            aRe[(size_t) k] = (evenRe - oddIm) * scale;
            aIm[(size_t) k] = -(evenIm + oddRe) * scale;
        }
        run();
        for (int i = 0; i < h; ++i)
        {
            x[2 * i] = outRe[i];
            x[2 * i + 1] = -outIm[i];
        }
    }

private:
    struct Stage
    {
        int radix = 4, span = 1;
        size_t offset = 0;
    };

    /** Forward complex transform of aRe / aIm (h points); the result is at outRe / outIm. */
    void run() noexcept
    {
        float* xr = aRe.data();
        float* xi = aIm.data();
        float* yr = bRe.data();
        float* yi = bIm.data();
        int s = 1;
        for (const auto& st : stages)
        {
            const int p = st.span;
            const float* t = twiddles.data() + st.offset;
            if (st.radix == 4)
            {
                for (int k = 0; k < p; ++k)
                {
                    const float w1r = t[6 * k], w1i = t[6 * k + 1], w2r = t[6 * k + 2], w2i = t[6 * k + 3], w3r = t[6 * k + 4], w3i = t[6 * k + 5];
                    const float *a0 = xr + s * k, *a1 = a0 + s * p, *a2 = a1 + s * p, *a3 = a2 + s * p;
                    const float *b0 = xi + s * k, *b1 = b0 + s * p, *b2 = b1 + s * p, *b3 = b2 + s * p;
                    float *c0 = yr + 4 * s * k, *c1 = c0 + s, *c2 = c1 + s, *c3 = c2 + s;
                    float *d0 = yi + 4 * s * k, *d1 = d0 + s, *d2 = d1 + s, *d3 = d2 + s;
                    for (int q = 0; q < s; ++q)
                    {
                        const float pr = a0[q] + a2[q], pi_ = b0[q] + b2[q], mr = a0[q] - a2[q], mi = b0[q] - b2[q];
                        const float qr = a1[q] + a3[q], qi = b1[q] + b3[q], nr = a1[q] - a3[q], ni = b1[q] - b3[q];
                        const float u1r = mr + ni, u1i = mi - nr, u2r = pr - qr, u2i = pi_ - qi, u3r = mr - ni, u3i = mi + nr;
                        c0[q] = pr + qr;
                        d0[q] = pi_ + qi;
                        c1[q] = u1r * w1r - u1i * w1i;
                        d1[q] = u1r * w1i + u1i * w1r;
                        c2[q] = u2r * w2r - u2i * w2i;
                        d2[q] = u2r * w2i + u2i * w2r;
                        c3[q] = u3r * w3r - u3i * w3i;
                        d3[q] = u3r * w3i + u3i * w3r;
                    }
                }
            }
            else
            {
                for (int k = 0; k < p; ++k)
                {
                    const float wr = t[2 * k], wi = t[2 * k + 1];
                    const float *a0 = xr + s * k, *a1 = a0 + s * p, *b0 = xi + s * k, *b1 = b0 + s * p;
                    float *c0 = yr + 2 * s * k, *c1 = c0 + s, *d0 = yi + 2 * s * k, *d1 = d0 + s;
                    for (int q = 0; q < s; ++q)
                    {
                        const float ur = a0[q] - a1[q], ui = b0[q] - b1[q];
                        c0[q] = a0[q] + a1[q];
                        d0[q] = b0[q] + b1[q];
                        c1[q] = ur * wr - ui * wi;
                        d1[q] = ur * wi + ui * wr;
                    }
                }
            }
            s *= st.radix;
            std::swap (xr, yr);
            std::swap (xi, yi);
        }
        outRe = xr;
        outIm = xi;
    }

    int n = 0, h = 0;
    std::vector<Stage> stages;
    std::vector<float> twiddles, splitCos, splitSin, aRe, aIm, bRe, bIm;
    const float* outRe = nullptr;
    const float* outIm = nullptr;
};
} // namespace ml
