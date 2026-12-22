#pragma once

#include <juce_core/juce_core.h>
#include "Biquad.h"
#include "EllipticDesign.h"
#include "NumberText.h"
#include <array>
#include <vector>
#include <cstdint>

namespace ml
{
//==============================================================================
/** The preview's sample rate: any value from 1 Hz to 192 kHz; the standard rates are shortcuts. */
struct PreviewRates
{
    static constexpr double minHz = 1.0, maxHz = 192000.0, defaultHz = 44100.0;
    static constexpr int numStandard = 11;
    static constexpr int standardHz[numStandard] = { 8000, 11025, 16000, 22050, 32000, 44100, 48000, 88200, 96000, 176400, 192000 };

    /** "1 Hz", "2.5 Hz", "440 Hz", "1.25 kHz", "44.1 kHz", "192 kHz" */
    /** Rates within 0.05 Hz of a whole number are that number exactly (log slider round trips). */
    static double snap (double hz) noexcept
    {
        return std::abs (hz - std::round (hz)) < 0.05 ? std::round (hz) : hz;
    }

    static juce::String format (double hz)
    {
        auto trim = [] (juce::String t)
        {
            if (t.containsChar ('.'))
                t = t.trimCharactersAtEnd ("0").trimCharactersAtEnd (".");
            return t;
        };
        if (hz < 1000.0)
            return trim (juce::String (hz, hz < 100.0 ? 2 : 1)) + " Hz";
        return trim (juce::String (hz / 1000.0, 3)) + " kHz";
    }

    /** Reads "44.1k", "44100", "44,1 kHz", "44,100", "800 Hz", "0.5 khz". Text without a number gives
        'fallback' (a text box keeps its value instead of jumping to 1 Hz). */
    static double parse (const juce::String& text, double fallback = defaultHz)
    {
        return juce::jlimit (minHz, maxHz, parseHz (text, fallback));
    }

    /** Sessions saved before 1.4 stored the rate as an index into the standard list. */
    static double fromLegacyIndex (int i) noexcept { return standardHz[juce::jlimit (0, numStandard - 1, i)]; }
};

/** The preview's word length: any value from 1 to 32 bits (fractional = a finer or coarser step). */
struct PreviewBits
{
    static constexpr double minBits = 1.0, maxBits = 32.0, defaultBits = 16.0;
    static constexpr int numStandard = 9;
    static constexpr int standard[numStandard] = { 1, 2, 4, 8, 12, 16, 20, 24, 32 };

    /** Values within 0.005 of a whole length are that length exactly (a log slider round trip can
        land on 7.99999 - the grid must still be the 8-bit grid). */
    static double snap (double bits) noexcept
    {
        return std::abs (bits - std::round (bits)) < 0.005 ? std::round (bits) : bits;
    }

    /** "16 bit", "13.37 bit" */
    static juce::String format (double bits)
    {
        if (std::abs (bits - std::round (bits)) < 0.005)
            return juce::String ((int) std::round (bits)) + " bit";
        return juce::String (bits, 2) + " bit";
    }

    /** "16", "13,5", "24-bit". Text without a number gives 'fallback' (never 1 bit by accident:
        that is full-scale noise). */
    static double parse (const juce::String& text, double fallback = defaultBits)
    {
        const auto v = parseNumber (text);
        return juce::jlimit (minBits, maxBits, v.has_value() ? std::abs (*v) : fallback);
    }
};

//==============================================================================
/** Kaiser-windowed sinc, 64 taps, tabulated with linear interpolation (~ -110 dB table error).
    Used for fractional-position band-limited interpolation in both directions. */
class SincKernel
{
public:
    static constexpr int half = 32;
    static constexpr int taps = 2 * half;
    static constexpr int resolution = 512;

    SincKernel()
    {
        constexpr double beta = 8.6;
        const int size = 2 * half * resolution + 2;
        table.resize ((size_t) size);
        const double i0b = besselI0 (beta);

        for (int i = 0; i < size; ++i)
        {
            const double x = (double) i / resolution - half;
            const double r = x / half;
            const double win = std::abs (r) >= 1.0 ? 0.0 : besselI0 (beta * std::sqrt (1.0 - r * r)) / i0b;
            const double sinc = std::abs (x) < 1.0e-12 ? 1.0 : std::sin (pi * x) / (pi * x);
            table[(size_t) i] = sinc * win;
        }
    }

    /** Weights for taps at offsets -(half-1) .. +half relative to the sample before the read point. */
    void weights (double frac, double* w) const noexcept
    {
        double sum = 0.0;
        for (int j = 0; j < taps; ++j)
        {
            const double arg = frac + (half - 1) - j;          // in (-half, half)
            const double pos = (arg + half) * resolution;
            const int i = (int) pos;
            const double t = pos - i;
            w[j] = table[(size_t) i] + t * (table[(size_t) i + 1] - table[(size_t) i]);
            sum += w[j];
        }
        const double norm = 1.0 / sum; // exact unity DC gain at every fractional position
        for (int j = 0; j < taps; ++j)
            w[j] *= norm;
    }

private:
    static double besselI0 (double x) noexcept
    {
        double sum = 1.0, term = 1.0;
        for (int k = 1; k < 60; ++k)
        {
            term *= (x / (2.0 * k)) * (x / (2.0 * k));
            sum += term;
            if (term < 1.0e-14 * sum)
                break;
        }
        return sum;
    }

    std::vector<double> table;
};

//==============================================================================
/** Real-time "what does this sound like at another sample rate" preview, for any target rate from
    1 Hz to 192 kHz (a free slider - the rate can move while you listen).

    Clean: the session-rate signal is genuinely converted to the target rate and back. A 15th-order
           elliptic anti-alias filter (passband to 0.4535 x target - 20 kHz at 44.1 kHz - with 0.01 dB
           ripple, -100 dB from target / 2), then
             - down to target = session / 16: band-limited sinc sampling at the target instants and
               sinc interpolation back (64-tap Kaiser kernels); a constant delay of 576 samples while
               engaged (12 ms at 48 kHz), so the timing never jumps while the rate moves;
             - below that: sampling with cubic interpolation of the (now heavily oversampled) signal
               and a zero-order hold.
           Either way an identical elliptic anti-imaging filter follows. The elliptic filters are
           re-derived from one analog prototype for every rate, so they are exact at any rate and
           can follow the slider without resetting.
    Raw:   no filtering at all: sample-and-hold at the target rate, like a naive converter or a
           "downsampler" effect. Aliasing and imaging are fully audible. No delay.

    Targets at or above the session rate are transparent: a band-limited signal survives
    up-conversion and back unchanged, so there is nothing new to hear. */
class SampleRatePreview
{
public:
    /** clean: filtered in, filtered out (a proper converter);  raw: no filters (aliasing + steps);
        stepped: filtered in, held out - each low-rate sample is held until the next one, with no
        output filter, like early samplers and filterless DACs (no aliasing, images audible). */
    enum Mode { clean = 0, raw = 1, stepped = 2 };
    enum Path { transparentPath = 0, sincPath, lowRatePath, rawPath };
    static constexpr double sincMaxRatio = 16.0;   // session / target ratio up to which the sinc path runs
    static constexpr double passbandEdge = 0.4535; // x target rate
    static constexpr int sincDelay = SincKernel::half + (int) ((SincKernel::half + 2) * 16);

    /** The filter prototype, designed once (call prepare() before the audio thread needs it). */
    static const EllipticLowpass& prototype()
    {
        static const EllipticLowpass p = []
        {
            EllipticLowpass e;
            e.design (0.01, 100.0, 0.5 / passbandEdge);
            return e;
        }();
        return p;
    }

    void prepare (double sessionRate)
    {
        hostRate = sessionRate > 0.0 ? sessionRate : 48000.0;
        prototype();
        // the delta reference's history: the longest delay is half a sample period at 1 Hz, plus the
        // sinc delay and the interpolator's reach
        const int need = (int) std::ceil (0.5 * hostRate / PreviewRates::minHz) + sincDelay + 4 * SincKernel::half + 8;
        int size = 1024;
        while (size < need)
            size <<= 1;
        for (auto& r : refRing)
            r.assign ((size_t) size, 0.0f);
        refMask = size - 1;
        configure (targetHz, mode);
    }

    static Path pathFor (double target, int mode, double host) noexcept
    {
        if (target >= host)
            return transparentPath;
        if (mode == raw)
            return rawPath;
        return host / target <= sincMaxRatio ? sincPath : lowRatePath;
    }

    /** Full reconfiguration (resets the converter): from the audio thread only while faded out. */
    static Mode toMode (int m) noexcept { return m == raw ? raw : m == stepped ? stepped : clean; }

    void configure (double newTargetHz, int newMode) noexcept
    {
        mode = toMode (newMode);
        targetHz = juce::jlimit (PreviewRates::minHz, PreviewRates::maxHz, newTargetHz);
        path = pathFor (targetHz, mode, hostRate);
        step = hostRate / targetHz;
        designFilters();
        reset();
    }

    /** True if the converter can follow newTargetHz without resetting (same mode and path). */
    bool canRetune (double newTargetHz, int newMode) const noexcept
    {
        const int m = toMode (newMode);
        return m == mode && pathFor (juce::jlimit (PreviewRates::minHz, PreviewRates::maxHz, newTargetHz), m, hostRate) == path;
    }

    /** Follows a new rate on the same path, without a reset (like varispeed). */
    void retune (double newTargetHz) noexcept
    {
        targetHz = juce::jlimit (PreviewRates::minHz, PreviewRates::maxHz, newTargetHz);
        step = hostRate / targetHz;
        designFilters();
    }

    void reset() noexcept
    {
        for (auto& ch : aaState) for (auto& st : ch) st.reset();
        for (auto& ch : aiState) for (auto& st : ch) st.reset();
        for (auto& z : zHist) z.fill (0.0);
        for (auto& y : yHist) y.fill (0.0);
        tHist.fill (0.0);
        held = { 0.0, 0.0 };
        hostN = 0;
        k = 0;
        kRead = 0;
        nextT = 0.0;
        for (auto& ch : refAp)
            for (auto& st : ch)
                st.reset();
        refWrite = 0;
    }

    /** In place. right == nullptr for mono. refLeft / refRight (optional) receive the dry signal lined
        up with the converted one - the same delay and the elliptic filters' phase - so that converted
        minus reference is exactly what the conversion changes (the delta), and nothing of what it keeps. */
    void process (float* left, float* right, int n, float* refLeft = nullptr, float* refRight = nullptr) noexcept
    {
        const int numCh = right != nullptr ? 2 : 1;
        float* ch[2] = { left, right };
        float* ref[2] = { refLeft, right != nullptr ? refRight : nullptr };

        if (path == transparentPath)
        {
            for (int c = 0; c < numCh; ++c)
                if (ref[c] != nullptr)
                    std::copy (ch[c], ch[c] + n, ref[c]);
            return;
        }

        if (path == rawPath)
        {
            for (int i = 0; i < n; ++i)
            {
                pushReference (ch, numCh, i);
                if ((double) hostN >= nextT)
                {
                    for (int c = 0; c < numCh; ++c)
                        held[(size_t) c] = ch[c][i];
                    while (nextT <= (double) hostN)
                        nextT += step;
                }
                for (int c = 0; c < numCh; ++c)
                    ch[c][i] = (float) held[(size_t) c];
                pullReference (ref, numCh, i);
                ++hostN;
            }
            return;
        }

        bool failed = false;
        auto filter = [this] (std::array<BiquadState, EllipticLowpass::maxSections>& st, double x) noexcept
        {
            for (int s = 0; s < numSections; ++s)
                x = st[(size_t) s].process (sections[(size_t) s], x);
            return x;
        };
        auto out = [&failed] (double y) noexcept
        {
            if (! (std::abs (y) < 8.0)) // NaN or runaway: never pass it on
            {
                failed = true;
                return 0.0f;
            }
            return (float) y;
        };

        if (path == lowRatePath)
        {
            for (int i = 0; i < n; ++i)
            {
                pushReference (ch, numCh, i);
                for (int c = 0; c < numCh; ++c)
                    zHist[(size_t) c][(size_t) (hostN & ringMask)] = filter (aaState[(size_t) c], ch[c][i]);

                // a new target-rate sample once its cubic neighbourhood exists, then held
                while (nextT + 2.0 <= (double) hostN)
                {
                    const double fl = std::floor (nextT);
                    const auto i1 = (int64_t) fl;
                    const double t = nextT - fl;
                    for (int c = 0; c < numCh; ++c)
                    {
                        const auto& z = zHist[(size_t) c];
                        held[(size_t) c] = hermite (t, z[(size_t) ((i1 - 1) & ringMask)], z[(size_t) (i1 & ringMask)],
                                                    z[(size_t) ((i1 + 1) & ringMask)], z[(size_t) ((i1 + 2) & ringMask)]);
                    }
                    nextT += step;
                }

                for (int c = 0; c < numCh; ++c)
                    ch[c][i] = out (mode == stepped ? held[(size_t) c] : filter (aiState[(size_t) c], held[(size_t) c]));
                pullReference (ref, numCh, i);
                ++hostN;
            }
        }
        else
        {
            double w[SincKernel::taps];
            for (int i = 0; i < n; ++i)
            {
                pushReference (ch, numCh, i);
                // 1) anti-alias filter at the session rate
                for (int c = 0; c < numCh; ++c)
                    zHist[(size_t) c][(size_t) (hostN & ringMask)] = filter (aaState[(size_t) c], ch[c][i]);

                // 2) every target-rate sample whose sinc support is now available
                while (nextT + SincKernel::half <= (double) hostN)
                {
                    const double fl = std::floor (nextT);
                    const auto i0 = (int64_t) fl;
                    kernel.weights (nextT - fl, w);
                    for (int c = 0; c < numCh; ++c)
                    {
                        const auto& z = zHist[(size_t) c];
                        double acc = 0.0;
                        for (int j = 0; j < SincKernel::taps; ++j)
                            acc += w[j] * z[(size_t) ((i0 - (SincKernel::half - 1) + j) & ringMask)];
                        yHist[(size_t) c][(size_t) (k & yMask)] = acc;
                    }
                    tHist[(size_t) (k & yMask)] = nextT;
                    ++k;
                    nextT += step;
                }

                // 3) back to the session rate at a constant delay, then the anti-imaging filter
                const double tau = (double) hostN - sincDelay;
                while (kRead + 1 < k && tHist[(size_t) ((kRead + 1) & yMask)] <= tau)
                    ++kRead;
                if (mode == stepped && tau >= 0.0 && kRead < k)
                {
                    // the latest low-rate sample, held (zero-order hold, no reconstruction filter)
                    for (int c = 0; c < numCh; ++c)
                        ch[c][i] = out (yHist[(size_t) c][(size_t) (kRead & yMask)]);
                }
                else if (tau >= 0.0 && kRead + SincKernel::half < k)
                {
                    const double t0 = tHist[(size_t) (kRead & yMask)], t1 = tHist[(size_t) ((kRead + 1) & yMask)];
                    kernel.weights (juce::jlimit (0.0, 1.0, (tau - t0) / juce::jmax (1.0e-9, t1 - t0)), w);
                    for (int c = 0; c < numCh; ++c)
                    {
                        const auto& y = yHist[(size_t) c];
                        double acc = 0.0;
                        for (int j = 0; j < SincKernel::taps; ++j)
                            acc += w[j] * y[(size_t) ((kRead - (SincKernel::half - 1) + j) & yMask)];
                        ch[c][i] = out (filter (aiState[(size_t) c], acc));
                    }
                }
                else
                {
                    for (int c = 0; c < numCh; ++c)
                        ch[c][i] = 0.0f;
                }
                pullReference (ref, numCh, i);
                ++hostN;
            }
        }

        if (failed)
            reset();
    }

    bool isTransparent() const noexcept      { return path == transparentPath; }
    Path getPath() const noexcept            { return path; }
    int getDelaySamples() const noexcept     { return path == sincPath ? sincDelay : path == lowRatePath ? 2 : 0; }
    /** Samples after a reset until the converted signal has arrived (its delay plus the elliptic
        filters' own, at most 0.1 s): crossfade to it only then, or the sound dips or drops out. */
    int getWarmupSamples() const noexcept    { return warmup; }
    /** Delay of the delta's dry reference (host samples). */
    double getReferenceDelay() const noexcept { return refDelay; }
    double getTargetRate() const noexcept    { return targetHz; }
    int getFilterSections() const noexcept   { return path == sincPath || path == lowRatePath ? numSections : 0; }
    const BiquadCoeffs* getSections() const noexcept { return sections.data(); }

private:
    static constexpr int ringSize = 256, yRingSize = 1024;
    static constexpr int64_t ringMask = ringSize - 1, yMask = yRingSize - 1;

    void designFilters() noexcept
    {
        numSections = 0;
        numApAll = numApHalf = 0;
        if (path == sincPath || path == lowRatePath)
        {
            numSections = prototype().digital (passbandEdge * targetHz, hostRate, sections.data(), EllipticLowpass::maxSections);
            designReferenceAllpasses();
        }

        // the reference's delay: the converter's own, plus half a held sample where it holds
        const bool holds = mode == stepped || path == lowRatePath;
        refDelay = path == sincPath ? sincDelay + (holds ? 0.5 * step : 0.0)
                 : path == lowRatePath ? 2.0 + 0.5 * step
                 : path == rawPath ? juce::jmax (0.0, 0.5 * (step - 1.0))
                 : 0.0;
        refDelay = juce::jmin (refDelay, (double) refMask - 2.0 * SincKernel::half - 4.0);

        // warm-up: the pure delay plus the elliptic filters' group delay at DC
        double filterDelay = 0.0;
        for (int s = 0; s < numSections; ++s)
        {
            const auto& c = sections[(size_t) s];
            filterDelay += (c.b1 + 2.0 * c.b2) / (c.b0 + c.b1 + c.b2) - (c.a1 + 2.0 * c.a2) / (1.0 + c.a1 + c.a2);
        }
        const int filters = path == sincPath || path == lowRatePath ? (mode == stepped ? 1 : 2) : 0;
        const double pure = path == sincPath ? (double) sincDelay : path == lowRatePath ? 2.0 : 0.0;
        warmup = (int) std::ceil (juce::jmin (0.1 * hostRate, pure + filters * juce::jmax (0.0, filterDelay)));
    }

    /** The elliptic low-pass is the mean of two all-pass filters, H = (A + B) / 2 (odd order: its
        poles, the real one first and the others by angle, alternate between A and B). In the passband
        A and B follow H's phase, so the dry signal through A·B (two elliptic filters: clean) or A (one:
        stepped) lines up with the converted signal. What is left is only what the conversion changes:
        H² - AB = ((A - B) / 2)², below -52 dB in the passband, and everything above it. */
    void designReferenceAllpasses() noexcept
    {
        std::array<std::complex<double>, 2 * EllipticLowpass::maxSections> poles {};
        int np = 0, numReal = 0;
        for (int s = 0; s < numSections; ++s)
        {
            const auto& c = sections[(size_t) s];
            if (c.a2 == 0.0)
            {
                poles[(size_t) np++] = { -c.a1, 0.0 };
                ++numReal;
                continue;
            }
            const double d = c.a1 * c.a1 - 4.0 * c.a2;
            if (d >= 0.0) // two real poles (not in this design, but safe)
            {
                poles[(size_t) np++] = { 0.5 * (-c.a1 + std::sqrt (d)), 0.0 };
                poles[(size_t) np++] = { 0.5 * (-c.a1 - std::sqrt (d)), 0.0 };
                numReal += 2;
            }
            else
                poles[(size_t) np++] = { -0.5 * c.a1, 0.5 * std::sqrt (-d) };
        }
        std::stable_sort (poles.begin(), poles.begin() + np, [] (const std::complex<double>& a, const std::complex<double>& b)
        {
            const bool ra = a.imag() == 0.0, rb = b.imag() == 0.0;
            if (ra != rb)
                return ra; // real poles first
            return std::arg (a) < std::arg (b);
        });
        juce::ignoreUnused (numReal);
        for (int i = 0; i < np && numApAll < (int) apAll.size(); ++i)
        {
            const auto& p = poles[(size_t) i];
            BiquadCoeffs ap;
            if (p.imag() == 0.0)
            {
                // (a + z^-1) / (1 + a z^-1), pole at -a
                ap.b0 = -p.real(); ap.b1 = 1.0; ap.b2 = 0.0; ap.a1 = -p.real(); ap.a2 = 0.0;
            }
            else
            {
                ap.a1 = -2.0 * p.real(); ap.a2 = std::norm (p);
                ap.b0 = ap.a2; ap.b1 = ap.a1; ap.b2 = 1.0;
            }
            apAll[(size_t) numApAll++] = ap;
            if (i % 2 == 0)
                apHalf[(size_t) numApHalf++] = ap;
        }
    }

    /** Before the conversion, every sample: the dry input through the matching all-pass, into the history. */
    void pushReference (float* const* ch, int numCh, int i) noexcept
    {
        const bool half = mode == stepped;
        const auto& ap = half ? apHalf : apAll;
        const int count = path == rawPath ? 0 : (half ? numApHalf : numApAll);
        for (int c = 0; c < numCh; ++c)
        {
            double x = ch[c][i];
            for (int s = 0; s < count; ++s)
                x = refAp[(size_t) c][(size_t) s].process (ap[(size_t) s], x);
            refRing[(size_t) c][(size_t) (refWrite & refMask)] = (float) x;
        }
    }

    /** After the conversion: the reference at the converter's delay (fractional, band-limited). */
    void pullReference (float* const* ref, int numCh, int i) noexcept
    {
        if (ref[0] != nullptr)
        {
            const double pos = (double) refWrite - refDelay;
            const double fl = std::floor (pos);
            const auto i0 = (int64_t) fl;
            const double frac = pos - fl;
            double w[SincKernel::taps];
            const bool sinc = frac > 1.0e-9 && refDelay >= SincKernel::half + 1.0;
            if (sinc)
                kernel.weights (frac, w);
            for (int c = 0; c < numCh; ++c)
            {
                if (ref[c] == nullptr)
                    continue;
                const auto& h = refRing[(size_t) c];
                auto at = [&h, this] (int64_t idx) { return idx < 0 ? 0.0 : (double) h[(size_t) (idx & refMask)]; };
                double v;
                if (frac <= 1.0e-9)
                    v = at (i0);
                else if (sinc)
                {
                    v = 0.0;
                    for (int j = 0; j < SincKernel::taps; ++j)
                        v += w[j] * at (i0 - (SincKernel::half - 1) + j);
                }
                else if (refDelay >= 2.0)
                    v = hermite (frac, at (i0 - 1), at (i0), at (i0 + 1), at (i0 + 2));
                else
                    v = at (i0) + frac * (at (i0 + 1) - at (i0));
                ref[c][i] = (float) v;
            }
        }
        ++refWrite;
    }

    static double hermite (double t, double y0, double y1, double y2, double y3) noexcept
    {
        const double c1 = 0.5 * (y2 - y0);
        const double c2 = y0 - 2.5 * y1 + 2.0 * y2 - 0.5 * y3;
        const double c3 = 0.5 * (y3 - y0) + 1.5 * (y1 - y2);
        return ((c3 * t + c2) * t + c1) * t + y1;
    }

    SincKernel kernel;
    double hostRate = 48000.0, targetHz = PreviewRates::defaultHz, step = 48000.0 / 44100.0, nextT = 0.0;
    Mode mode = clean;
    Path path = transparentPath;

    std::array<BiquadCoeffs, EllipticLowpass::maxSections> sections {};
    int numSections = 0;
    std::array<std::array<BiquadState, EllipticLowpass::maxSections>, 2> aaState {}, aiState {};
    std::array<std::array<double, ringSize>, 2> zHist {};
    std::array<std::array<double, yRingSize>, 2> yHist {};
    std::array<double, yRingSize> tHist {};
    std::array<double, 2> held { 0.0, 0.0 };
    int64_t hostN = 0, k = 0, kRead = 0;

    // the delta's time-aligned dry reference
    std::array<BiquadCoeffs, 2 * EllipticLowpass::maxSections> apAll {}, apHalf {};
    int numApAll = 0, numApHalf = 0;
    std::array<std::array<BiquadState, 2 * EllipticLowpass::maxSections>, 2> refAp {};
    std::array<std::vector<float>, 2> refRing { std::vector<float> (1024, 0.0f), std::vector<float> (1024, 0.0f) };
    int64_t refMask = 1023, refWrite = 0;
    double refDelay = 0.0;
    int warmup = 0;
};

//==============================================================================
/** Requantisation preview: any word length from 1 to 32 bits (fractional lengths give the step in
    between; clipping at full scale like an integer export), with the dither / noise-shaping choices of a mastering
    limiter (modelled on FabFilter Pro-L 2's Basic / Optimized / Weighted noise shaping) plus the
    classic textbook options, so they can be heard and compared:
      Flat TPDF      triangular dither, white noise (the reference)
      RPDF           rectangular 1-LSB dither (cheaper, lets some distortion through)
      High-pass TPDF triangular dither with a rising spectrum (less audible hiss)
      Basic          gentle error-feedback shaping: a few dB less noise below ~6 kHz, more above
      Optimized      flat noise much lower up to ~10 kHz, steep rise above
      Weighted       shaped to the ear's threshold at low level: deepest dip at 3-4 kHz
      Weighted 9-tap Wannamaker's published F-weighted filter (designed for 44.1 kHz)
    The shaping filters are designed for the actual sample rate (least-squares / LPC fit of the
    weighting curve), so at 96 kHz the noise is pushed above the audible band. */
class BitDepthPreview
{
public:
    enum Shape { flatTpdf = 0, rpdf, highpassTpdf, basic, optimized, weighted, weighted9, numShapes };

    static const char* shapeName (int s) noexcept
    {
        static const char* names[numShapes] = { "Flat TPDF", "RPDF", "High-pass TPDF", "Basic", "Optimized",
                                                "Weighted", "Weighted 9-tap" };
        return names[juce::jlimit (0, numShapes - 1, s)];
    }

    void prepare (double fs)
    {
        sampleRate = fs;
        design (basic, fs, 2, [] (double f) { return f < 6000.0 ? 0.0 : -8.0 * juce::jlimit (0.0, 1.0, (f - 6000.0) / 6000.0); });
        design (optimized, fs, 8, [] (double f) { return f < 10000.0 ? 0.0 : -36.0 * juce::jlimit (0.0, 1.0, (f - 10000.0) / 5000.0); });
        design (weighted, fs, 12, [] (double f) { return -athDb (f); }, 45.0);
        static constexpr double fw9[9] = { 2.412, -3.370, 3.937, -4.174, 3.353, -2.205, 1.281, -0.569, 0.0847 };
        orders[weighted9] = 9;
        for (int k = 0; k < 9; ++k)
            coeffs[weighted9][(size_t) k] = -fw9[k]; // published as H with noise transfer 1 - H
        reset();
    }

    void reset() noexcept
    {
        for (auto& h : errHist)
            h.fill (0.0);
        prevRnd = { 0.5, 0.5 };
    }

    void setBits (double b) noexcept
    {
        bits = juce::jlimit (PreviewBits::minBits, PreviewBits::maxBits, PreviewBits::snap (b));
        scale = std::exp2 (bits - 1.0);   // steps per unit: 1 LSB = 1 / scale
        invScale = 1.0 / scale;
        // integer lengths clip like an integer file (16 bit: -32768 .. +32767 steps); below 2 bits the
        // levels are kept symmetric (1 bit = -1, 0, +1) so the extreme settings stay usable
        bottomLevel = -std::floor (scale);
        topLevel = juce::jmax (1.0, std::ceil (scale) - 1.0);
    }

    void setDither (bool d) noexcept { dither = d; }
    void setShape (int s) noexcept
    {
        s = juce::jlimit (0, numShapes - 1, s);
        if (s != shape)
            reset();
        shape = s;
    }

    /** Returns true if any sample clipped. */
    bool process (float* x, int n, int channel) noexcept
    {
        bool clipped = false;
        auto& s = rng[(size_t) channel];
        auto& hist = errHist[(size_t) channel];
        auto& prev = prevRnd[(size_t) channel];
        const double lo = bottomLevel, hi = topLevel;
        const int order = dither ? orders[(size_t) shape] : 0;
        const auto& c = coeffs[(size_t) shape];

        for (int i = 0; i < n; ++i)
        {
            // error feedback: u = v + sum a_k e[n-k]  ->  output error = A(z) e  (A = noise transfer)
            double u = (double) x[i] * scale;
            for (int k = 0; k < order; ++k)
                u += c[(size_t) k] * hist[(size_t) k];

            double d = 0.0;
            if (dither)
            {
                if (shape == rpdf)
                    d = next (s) - 0.5;
                else if (shape == highpassTpdf)
                {
                    const double r = next (s);
                    d = r - prev;
                    prev = r;
                }
                else
                    d = next (s) + next (s) - 1.0; // TPDF, +/-1 LSB peak
            }

            double q = std::floor (u + d + 0.5);
            if (q > hi) { q = hi; clipped = true; }
            else if (q < lo) { q = lo; clipped = true; }

            if (order > 0)
            {
                // the error (incl. dither) is fed back; clamped so clipping can never make the loop run away
                const double e = juce::jlimit (-3.0, 3.0, q - u);
                for (int k = order - 1; k > 0; --k)
                    hist[(size_t) k] = hist[(size_t) (k - 1)];
                hist[0] = e;
            }
            x[i] = (float) (q * invScale);
        }
        return clipped;
    }

    double getBits() const noexcept { return bits; }
    int getShape() const noexcept { return shape; }

    /** Noise transfer magnitude (dB) of a shape at frequency f - 0 dB for the unshaped dithers. */
    double shapeGainDb (int s, double f) const noexcept
    {
        s = juce::jlimit (0, numShapes - 1, s);
        const double w = 2.0 * juce::MathConstants<double>::pi * f / sampleRate;
        double re = 1.0, im = 0.0;
        for (int k = 0; k < orders[(size_t) s]; ++k)
        {
            re += coeffs[(size_t) s][(size_t) k] * std::cos (w * (k + 1));
            im -= coeffs[(size_t) s][(size_t) k] * std::sin (w * (k + 1));
        }
        const double hpGain = s == highpassTpdf ? 2.0 * std::abs (std::sin (0.5 * w)) / std::sqrt (2.0) : 1.0;
        return 10.0 * std::log10 (juce::jmax (1.0e-20, (re * re + im * im) * hpGain * hpGain));
    }

    /** Total noise power gain of a shape relative to flat TPDF (dB). */
    double shapeTotalGainDb (int s) const noexcept
    {
        s = juce::jlimit (0, numShapes - 1, s);
        if (s == rpdf)
            return 10.0 * std::log10 ((1.0 / 12.0 + 1.0 / 12.0) / (1.0 / 12.0 + 1.0 / 6.0));
        double sum = 1.0;
        for (int k = 0; k < orders[(size_t) s]; ++k)
            sum += coeffs[(size_t) s][(size_t) k] * coeffs[(size_t) s][(size_t) k];
        return 10.0 * std::log10 (sum);
    }

    /** Spectrum of the total requantisation error (dither + rounding, after any noise shaping)
        relative to flat TPDF (white noise of LSB^2 / 4): the shape the bit-depth delta should have.
        Without dither the error is modelled as white rounding noise (LSB^2 / 12). */
    double errorSpectrumDb (int s, double f, bool withDither) const noexcept
    {
        if (! withDither)
            return 10.0 * std::log10 (1.0 / 3.0);
        s = juce::jlimit (0, numShapes - 1, s);
        const double w = 2.0 * juce::MathConstants<double>::pi * f / sampleRate;
        if (s == flatTpdf)
            return 0.0;
        if (s == rpdf)
            return 10.0 * std::log10 (2.0 / 3.0);
        if (s == highpassTpdf)
        {
            const double sn = std::sin (0.5 * w); // white rounding error + (1 - z^-1) shaped RPDF dither
            return 10.0 * std::log10 ((1.0 + 4.0 * sn * sn) / 3.0);
        }
        double re = 1.0, im = 0.0;
        for (int k = 0; k < orders[(size_t) s]; ++k)
        {
            re += coeffs[(size_t) s][(size_t) k] * std::cos (w * (k + 1));
            im -= coeffs[(size_t) s][(size_t) k] * std::sin (w * (k + 1));
        }
        return 10.0 * std::log10 (juce::jmax (1.0e-20, re * re + im * im));
    }

    /** Average error power between f1 and f2 relative to flat TPDF (dB). */
    double bandErrorDb (int s, double f1, double f2, bool withDither) const noexcept
    {
        f1 = juce::jlimit (0.0, 0.5 * sampleRate - 1.0, f1);
        f2 = juce::jlimit (f1 + 1.0, 0.5 * sampleRate, f2);
        constexpr int points = 256;
        double sum = 0.0;
        for (int i = 0; i < points; ++i)
            sum += std::pow (10.0, 0.1 * errorSpectrumDb (s, f1 + (f2 - f1) * (i + 0.5) / points, withDither));
        return 10.0 * std::log10 (sum / points);
    }

    double getSampleRate() const noexcept { return sampleRate; }

    /** Theoretical noise floor (dBFS, full-scale sine reference) of flat dither / plain rounding. */
    static double noiseFloorDb (double b, bool withDither) noexcept
    {
        return -(6.0206 * b + 1.7609) + (withDither ? 4.7712 : 0.0);
    }

    /** Absolute threshold of hearing (Terhardt), dB SPL. */
    static double athDb (double f) noexcept
    {
        const double k = juce::jmax (f, 20.0) / 1000.0;
        return 3.64 * std::pow (k, -0.8) - 6.5 * std::exp (-0.6 * (k - 3.3) * (k - 3.3)) + 1.0e-3 * k * k * k * k;
    }

private:
    static constexpr int maxOrder = 12;

    /** Least-squares noise shaper: the noise spectrum follows the inverse of the weighting
        (weightDb: 0 = most audible). Autocorrelation of the weighting + Levinson-Durbin gives a
        minimum-phase monic filter A(z) with |A|^2 ~ 1 / weighting. */
    template <typename Fn>
    void design (int s, double fs, int order, Fn weightDb, double rangeDb = 1000.0)
    {
        constexpr int points = 2048;
        std::array<double, points> w {};
        double top = -1.0e9;
        for (int i = 0; i < points; ++i)
            top = juce::jmax (top, weightDb ((i + 0.5) * 0.5 * fs / points));
        for (int i = 0; i < points; ++i)
        {
            const double db = juce::jlimit (-rangeDb, 0.0, weightDb ((i + 0.5) * 0.5 * fs / points) - top);
            w[(size_t) i] = std::pow (10.0, db / 10.0);
        }

        std::array<double, maxOrder + 1> r {};
        for (int k = 0; k <= order; ++k)
        {
            double acc = 0.0;
            for (int i = 0; i < points; ++i)
                acc += w[(size_t) i] * std::cos (juce::MathConstants<double>::pi * (i + 0.5) / points * k);
            r[(size_t) k] = acc / points;
        }
        r[0] *= 1.0 + 1.0e-9;

        std::array<double, maxOrder + 1> a {}, tmp {};
        a[0] = 1.0;
        double err = r[0];
        for (int i = 1; i <= order; ++i)
        {
            double acc = r[(size_t) i];
            for (int j = 1; j < i; ++j)
                acc += a[(size_t) j] * r[(size_t) (i - j)];
            const double k = -acc / err;
            tmp = a;
            for (int j = 1; j < i; ++j)
                a[(size_t) j] = tmp[(size_t) j] + k * tmp[(size_t) (i - j)];
            a[(size_t) i] = k;
            err *= (1.0 - k * k);
        }

        orders[(size_t) s] = order;
        for (int k = 0; k < order; ++k)
            coeffs[(size_t) s][(size_t) k] = a[(size_t) (k + 1)];
    }

    static double next (uint32_t& s) noexcept // xorshift32 -> [0, 1)
    {
        s ^= s << 13; s ^= s >> 17; s ^= s << 5;
        return (double) s * (1.0 / 4294967296.0);
    }

    int shape = flatTpdf;
    double bits = 16.0, scale = 32768.0, invScale = 1.0 / 32768.0, topLevel = 32767.0, bottomLevel = -32768.0, sampleRate = 48000.0;
    bool dither = true;
    std::array<uint32_t, 2> rng { 0x9E3779B9u, 0x7F4A7C15u };
    std::array<double, 2> prevRnd { 0.5, 0.5 };
    std::array<std::array<double, maxOrder>, 2> errHist {};
    std::array<int, numShapes> orders {};
    std::array<std::array<double, maxOrder>, numShapes> coeffs {};
};

//==============================================================================
/** The dither algorithms' theory at the session's sample rate, for the displays. The audio thread's own
    BitDepthPreview redesigns its filters whenever the host changes the rate - on another thread, while
    the window reads them - so the window keeps one of its own. */
class DitherTheory
{
public:
    const BitDepthPreview& at (double fs)
    {
        fs = fs > 0.0 ? fs : 48000.0;
        if (fs != designedFor)
        {
            designedFor = fs;
            model.prepare (fs);
        }
        return model;
    }

private:
    BitDepthPreview model;
    double designedFor = 0.0;
};
} // namespace ml
