#pragma once

#include "RealFft.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <vector>

#if JUCE_INTEL
 #include <emmintrin.h>
 #define AUDIOCOLOR_PITCH_SSE 1
#elif defined (__aarch64__) || defined (_M_ARM64)
 #include <arm_neon.h>
 #define AUDIOCOLOR_PITCH_NEON 1
#endif

namespace ml
{
namespace pitch
{
//==============================================================================
/** Sum of a[i] * b[i]. */
inline float dot (const float* a, const float* b, int n) noexcept
{
    float sum = 0.0f;
    int i = 0;
   #if AUDIOCOLOR_PITCH_SSE
    __m128 s0 = _mm_setzero_ps(), s1 = _mm_setzero_ps();
    for (; i + 8 <= n; i += 8)
    {
        s0 = _mm_add_ps (s0, _mm_mul_ps (_mm_loadu_ps (a + i), _mm_loadu_ps (b + i)));
        s1 = _mm_add_ps (s1, _mm_mul_ps (_mm_loadu_ps (a + i + 4), _mm_loadu_ps (b + i + 4)));
    }
    alignas (16) float v[4];
    _mm_store_ps (v, _mm_add_ps (s0, s1));
    sum = v[0] + v[1] + v[2] + v[3];
   #elif AUDIOCOLOR_PITCH_NEON
    float32x4_t s0 = vdupq_n_f32 (0.0f), s1 = vdupq_n_f32 (0.0f);
    for (; i + 8 <= n; i += 8)
    {
        s0 = vfmaq_f32 (s0, vld1q_f32 (a + i), vld1q_f32 (b + i));
        s1 = vfmaq_f32 (s1, vld1q_f32 (a + i + 4), vld1q_f32 (b + i + 4));
    }
    sum = vaddvq_f32 (vaddq_f32 (s0, s1));
   #endif
    for (; i < n; ++i)
        sum += a[i] * b[i];
    return sum;
}

//==============================================================================
/** Reads a signal between its samples: a 32-tap Kaiser-windowed sinc, tabulated at 128 places per
    sample and linear in between (flat to 20 kHz at 48 kHz, images below -80 dB). There is one table
    per semitone of speed: the faster the signal is read, the lower the cut-off, so nothing folds back. */
class ReadKernel
{
public:
    static constexpr int taps = 32, before = 15, places = 128, speeds = 14;

    /** Built once, by the first prepare() - never on the audio thread. */
    static const ReadKernel& get()
    {
        static const ReadKernel kernel;
        return kernel;
    }

    /** The table for a speed of up to 13 semitones (up to 1: the full bandwidth). */
    const float* tableFor (double speed) const noexcept
    {
        const int s = speed <= 1.0 ? 0 : juce::jlimit (0, speeds - 1, (int) std::ceil (12.0 * std::log2 (speed) - 1.0e-6));
        return values.data() + (size_t) s * (places + 1) * taps;
    }

    /** x points 'before' samples ahead of the whole position; fraction: 0 to 1. */
    static void read (const float* table, const float* xl, const float* xr, float fraction, float& l, float& r) noexcept
    {
        const float place = fraction * (float) places;
        const int p = juce::jlimit (0, places - 1, (int) place);
        const float m = place - (float) p;
        const float* a = table + (size_t) p * taps;
        const float* b = a + taps;
       #if AUDIOCOLOR_PITCH_SSE
        const __m128 mm = _mm_set1_ps (m);
        __m128 sl = _mm_setzero_ps(), sr = _mm_setzero_ps();
        for (int i = 0; i < taps; i += 4)
        {
            const __m128 ka = _mm_loadu_ps (a + i);
            const __m128 k = _mm_add_ps (ka, _mm_mul_ps (mm, _mm_sub_ps (_mm_loadu_ps (b + i), ka)));
            sl = _mm_add_ps (sl, _mm_mul_ps (k, _mm_loadu_ps (xl + i)));
            sr = _mm_add_ps (sr, _mm_mul_ps (k, _mm_loadu_ps (xr + i)));
        }
        alignas (16) float vl[4], vr[4];
        _mm_store_ps (vl, sl);
        _mm_store_ps (vr, sr);
        l = vl[0] + vl[1] + vl[2] + vl[3];
        r = vr[0] + vr[1] + vr[2] + vr[3];
       #elif AUDIOCOLOR_PITCH_NEON
        float32x4_t sl = vdupq_n_f32 (0.0f), sr = vdupq_n_f32 (0.0f);
        for (int i = 0; i < taps; i += 4)
        {
            const float32x4_t ka = vld1q_f32 (a + i);
            const float32x4_t k = vfmaq_n_f32 (ka, vsubq_f32 (vld1q_f32 (b + i), ka), m);
            sl = vfmaq_f32 (sl, k, vld1q_f32 (xl + i));
            sr = vfmaq_f32 (sr, k, vld1q_f32 (xr + i));
        }
        l = vaddvq_f32 (sl);
        r = vaddvq_f32 (sr);
       #else
        l = r = 0.0f;
        for (int i = 0; i < taps; ++i)
        {
            const float k = a[i] + m * (b[i] - a[i]);
            l += k * xl[i];
            r += k * xr[i];
        }
       #endif
    }

private:
    ReadKernel()
    {
        auto bessel = [] (double x)
        {
            double sum = 1.0, term = 1.0;
            for (int k = 1; k < 40; ++k)
            {
                term *= (x / (2.0 * k)) * (x / (2.0 * k));
                sum += term;
            }
            return sum;
        };
        constexpr double beta = 8.5, half = 16.0;
        values.resize ((size_t) speeds * (places + 1) * taps);
        for (int s = 0; s < speeds; ++s)
        {
            const double cutoff = 0.96 / std::pow (2.0, s / 12.0); // of half the sample rate
            for (int p = 0; p <= places; ++p)
            {
                float* row = values.data() + ((size_t) s * (places + 1) + (size_t) p) * taps;
                double k[taps], sum = 0.0;
                for (int i = 0; i < taps; ++i)
                {
                    const double x = i - before - (double) p / places;
                    const double w = std::abs (x) < half ? bessel (beta * std::sqrt (1.0 - (x / half) * (x / half))) / bessel (beta) : 0.0;
                    k[i] = w * (std::abs (x) < 1.0e-9 ? cutoff : std::sin (pi * cutoff * x) / (pi * x));
                    sum += k[i];
                }
                for (int i = 0; i < taps; ++i)
                    row[i] = (float) (k[i] / sum); // exactly 0 dB at DC
            }
        }
    }

    std::vector<float> values;
};

//==============================================================================
/** What came in: the last third of a second, where its hits are, and a small mono copy for quick
    similarity searches. Positions count samples from the last reset. */
class Input
{
public:
    static constexpr double farAway = 1.0e12;

    /** The hits around a position: the last one at or before it, the first one after it. */
    struct Hits
    {
        double before = -farAway, after = farAway;
        double nearest (double t) const noexcept { return juce::jmin (t - before, after - t); }
    };

    void prepare (double fs)
    {
        int size = 4096;
        while (size < (int) (0.3 * fs))
            size *= 2;
        mask = size - 1;
        for (auto& c : ring)
            c.assign ((size_t) (size + ReadKernel::taps), 0.0f);

        sampleRate = fs;
        hitStep = juce::jmax (4, juce::roundToInt (fs * 0.001));
        coarseStep = juce::jmax (1, (int) (fs / 8000.0));
        midLow = onePole (200.0);
        midHigh = onePole (2000.0);
        coarseLow = onePole (3300.0);
        reset();
    }

    void reset() noexcept
    {
        for (auto& c : ring)
            std::fill (c.begin(), c.end(), 0.0f);
        coarse.fill (0.0f);
        energy = {};
        hits.fill (0);
        channelState = {};
        pos = coarsePos = steps = 0;
        numHits = stepCount = coarseCount = 0;
        highSum = midSum = 0.0;
        coarseSum = coarse1 = coarse2 = 0.0f;
        lastHitStep = -1000;
    }

    /** r == nullptr: mono. */
    void push (const float* l, const float* r, int n) noexcept
    {
        mono = r == nullptr;
        if (mono)
            r = l;
        for (int i = 0; i < n; ++i)
        {
            const auto k = (size_t) (pos & mask);
            ring[0][k] = l[i];
            ring[1][k] = r[i];
            if (k < (size_t) ReadKernel::taps) // the start once more behind the end: 32 samples in one piece from anywhere
            {
                ring[0][k + (size_t) mask + 1] = l[i];
                ring[1][k + (size_t) mask + 1] = r[i];
            }
            ++pos;
            findHits (l[i], r[i]);
            addCoarse (0.5f * (l[i] + r[i]));
        }
    }

    int64_t position() const noexcept { return pos; }
    bool isMono() const noexcept      { return mono; }
    int getCoarseStep() const noexcept { return coarseStep; }

    /** n samples from a position on; silence before the start (and after the end). */
    void copy (int channel, int64_t from, int n, float* dest) const noexcept
    {
        const auto& c = ring[(size_t) channel];
        while (n > 0 && (from < 0 || from < pos - mask))
        {
            *dest++ = 0.0f;
            ++from;
            --n;
        }
        const int have = (int) juce::jlimit ((int64_t) 0, (int64_t) n, pos - from);
        for (int done = 0; done < have;)
        {
            const int k = (int) ((from + done) & mask), run = juce::jmin (have - done, mask + 1 - k);
            std::copy_n (c.data() + k, run, dest + done);
            done += run;
        }
        std::fill (dest + have, dest + n, 0.0f);
    }

    /** ReadKernel::taps samples in one piece from a position on, or nullptr when some of them aren't there. */
    const float* piece (int channel, int64_t from) const noexcept
    {
        if (from < 0 || from <= pos - mask || from + ReadKernel::taps > pos)
            return nullptr;
        return ring[(size_t) channel].data() + (size_t) (from & mask);
    }

    /** A hit is certainly in the list this many samples after it came in: it is found once the four steps
        from it on are in - or from up to three steps before it on, then sooner. */
    int hitDelay() const noexcept { return 5 * hitStep; }

    /** 'known': hits after this position are left out, whether they are found already or not (so the
        result never depends on the size of the audio blocks). */
    Hits hitsAround (double t, int64_t known) const noexcept
    {
        Hits h;
        for (int i = numHits; --i >= 0;)
        {
            const auto p = hits[(size_t) i];
            if (p > known)
                continue;
            if ((double) p > t)
                h.after = (double) p;
            else
            {
                h.before = (double) p;
                break;
            }
        }
        return h;
    }

    /** Where within centre +- range the input looks most like it does around 'like' (length samples,
        both centred): the offset from the centre. quality: how alike (-1 to 1). The far end of the
        range must be 'bias' better than the centre to win. */
    double findSimilar (double like, double centre, double range, double length, double bias, double& quality) const noexcept
    {
        Likeness l;
        compare (like, centre, range, length, l);
        const auto& score = l.score;
        double best = -9.0;
        int at = 0;
        for (int k = 0; k <= 2 * l.reach; ++k)
        {
            const double s = score[(size_t) k] - bias * std::abs (k - l.reach) / l.reach;
            if (s > best)
            {
                best = s;
                at = k;
            }
        }
        quality = score[(size_t) at];
        const double between = at > 0 && at < 2 * l.reach ? peakOffset (score[(size_t) at - 1], score[(size_t) at], score[(size_t) at + 1]) : 0.0;
        return ((double) (at - l.reach) + between + l.fraction) * coarseStep;
    }

    /** Where to read next so that a voice's pulses stay evenly spaced: straight on ('goesOn'), or some periods away
        from there, nearer to the centre. Within centre +- range; the offset from the centre. repeats: how well the
        waveform repeats itself within that range - nearly 1 for a voice, far less for several at once or for noise,
        negative when there is no telling (a deep voice's other pulses can be out of reach). */
    double findPulse (double goesOn, double centre, double range, double length, double bias, double& repeats) const noexcept
    {
        Likeness l;
        compare (goesOn, centre, range, length, l);
        const int apart = juce::jmax (2, (int) std::ceil (0.0009 * sampleRate / coarseStep)); // the shortest period: 1100 Hz
        double best = -9.0, place = 0.0;
        repeats = -1.0;
        for (int k = 1; k < 2 * l.reach; ++k)
        {
            const double before = l.score[(size_t) k - 1], here = l.score[(size_t) k], after = l.score[(size_t) k + 1];
            if (here < before || here <= after || std::abs (k - l.reach - l.shift) < apart)
                continue;
            const double between = peakOffset (before, here, after), top = here - 0.25 * (before - after) * between;
            repeats = juce::jmax (repeats, top);
            const double s = top - bias * std::abs (k - l.reach) / l.reach;
            if (s > best)
            {
                best = s;
                place = ((double) (k - l.reach) + between + l.fraction) * coarseStep;
            }
        }
        if (std::abs (l.shift) <= l.reach && 1.0 - bias * std::abs (l.shift) / l.reach >= best)
            return goesOn - centre; // (exactly: nothing has to be lined up then)
        return best > 0.3 ? place : 0.0;
    }

    /** The period of a voice around a position, in seconds (65 to 900 Hz), or 0 when there is none. */
    double findPeriod (double centre) const noexcept
    {
        const double rate = sampleRate / coarseStep;
        const int shortest = juce::jmax (2, (int) (rate / 900.0)), longest = juce::jmin (maxLag, (int) (rate / 65.0));
        const int n = juce::jmin (maxCompare, (int) (0.022 * rate));
        std::array<float, (size_t) (maxCompare + 2 * maxLag)> x;
        std::array<double, (size_t) maxLag + 2> score {};
        copyCoarse ((int64_t) (centre / coarseStep) - (n + longest) / 2, n + longest + 1, x.data());
        const double refPower = 1.0e-9 + (double) dot (x.data(), x.data(), n);
        for (int k = shortest - 1; k <= longest + 1; ++k)
        {
            const float* y = x.data() + k;
            score[(size_t) k] = (double) dot (x.data(), y, n) / std::sqrt (refPower * (1.0e-9 + (double) dot (y, y, n)));
        }
        // Two, three, ten periods fit as well as one: the first peak that is nearly as high as the highest
        // is the period. (Between the samples: a high voice has only ten of them to a period.)
        const auto peakAt = [&score] (int k, double& offset)
        {
            const double l = score[(size_t) k - 1], m = score[(size_t) k], r = score[(size_t) k + 1];
            if (m < l || m < r)
                return 0.0;
            offset = peakOffset (l, m, r);
            return m - 0.25 * (l - r) * offset;
        };
        double best = 0.0, offset = 0.0;
        for (int k = shortest; k <= longest; ++k)
            best = juce::jmax (best, peakAt (k, offset));
        if (best < 0.6)
            return 0.0;
        for (int k = shortest; k <= longest; ++k)
            if (peakAt (k, offset) > 0.9 * best)
                return (k + offset) / rate;
        return 0.0;
    }

    /** The top of a parabola through three points around a maximum, from the middle one (-0.5 to 0.5). */
    static double peakOffset (double left, double middle, double right) noexcept
    {
        const double curve = left - 2.0 * middle + right;
        return curve < -1.0e-12 ? juce::jlimit (-0.5, 0.5, 0.5 * (left - right) / curve) : 0.0;
    }

    /** Tests: every hit still in the list. */
    int getNumHitsForTesting() const noexcept { return numHits; }
    int64_t getHitForTesting (int i) const noexcept { return hits[(size_t) i]; }

private:
    static constexpr int maxCompare = 200, maxReach = 130, maxLag = 130, coarseSize = 4096, maxHits = 64;

    float onePole (double hz) const noexcept { return (float) (1.0 - std::exp (-2.0 * pi * hz / sampleRate)); }

    /** A hit: within 1 ms the energy of the highs (the difference from sample to sample) or of the mids
        (200 Hz - 2 kHz) jumps to several times what it was, and stays above it for 4 ms. The 24 ms before
        it must be clearly quieter, so the pulses of a deep voice don't count. */
    void findHits (float l, float r) noexcept
    {
        const float x[2] = { l, r };
        for (size_t c = 0; c < 2; ++c)
        {
            auto& s = channelState[c];
            const float d = x[c] - s.last;
            s.last = x[c];
            highSum += d * d;
            s.high += midHigh * (x[c] - s.high);
            s.low += midLow * (x[c] - s.low);
            const float m = s.high - s.low;
            midSum += m * m;
        }
        if (++stepCount < hitStep)
            return;
        stepCount = 0;
        energy[0][(size_t) (steps & 63)] = (float) highSum;
        energy[1][(size_t) (steps & 63)] = (float) midSum;
        highSum = midSum = 0.0;
        ++steps;

        const int64_t at = steps - 4; // the first of the four newest steps
        if (at < 1 || at - lastHitStep <= 30)
            return;
        for (const auto& e : energy)
        {
            const auto of = [&e] (int64_t s) { return s < 0 ? 0.0f : e[(size_t) (s & 63)]; };
            float now = 0.0f, was = 0.0f, loudest = 0.0f;
            for (int i = 0; i < 4; ++i)
                now += 0.25f * of (at + i);
            for (int i = 1; i <= 24; ++i)
            {
                was += i <= 10 ? 0.1f * of (at - i) : 0.0f;
                loudest = juce::jmax (loudest, of (at - i));
            }
            const float floor = 2.0e-8f * (float) hitStep; // about -80 dBFS
            if (now > 6.0f * (was + floor) && now > 1.5f * loudest && of (at) > 2.0f * of (at - 1))
            {
                // the four steps may begin before the hit does (what sounds under it isn't steady to the
                // millisecond): it is in the first one that comes near the loudest
                const float peak = juce::jmax (of (at), of (at + 1), of (at + 2), of (at + 3));
                int64_t step = at;
                while (step < at + 3 && of (step) < was + 0.15f * (peak - was))
                    ++step;
                lastHitStep = step;
                if (numHits == maxHits)
                {
                    std::copy (hits.begin() + maxHits / 2, hits.end(), hits.begin());
                    numHits = maxHits / 2;
                }
                hits[(size_t) numHits++] = firstSample (step * hitStep);
                return;
            }
        }
    }

    /** Where the hit of this step begins: the first sample that moves nearly as fast as the fastest. (With its
        first few samples it can still be in the step before.) */
    int64_t firstSample (int64_t from) const noexcept
    {
        const auto speedAt = [this] (int64_t i)
        {
            const auto k = (size_t) (i & mask), before = (size_t) ((i - 1) & mask);
            return juce::jmax (std::abs (ring[0][k] - ring[0][before]), std::abs (ring[1][k] - ring[1][before]));
        };
        float fastest = 0.0f;
        for (int64_t i = from; i < juce::jmin (from + 2 * hitStep, pos); ++i)
            fastest = juce::jmax (fastest, speedAt (i));
        for (int64_t i = juce::jmax ((int64_t) 1, from - hitStep); i < from + hitStep; ++i)
            if (speedAt (i) > 0.35f * fastest)
                return i;
        return from;
    }

    void addCoarse (float x) noexcept
    {
        coarse1 += coarseLow * (x - coarse1);
        coarse2 += coarseLow * (coarse1 - coarse2);
        coarseSum += coarse2;
        if (++coarseCount < coarseStep)
            return;
        coarse[(size_t) (coarsePos++ & (coarseSize - 1))] = coarseSum / (float) coarseStep;
        coarseSum = 0.0f;
        coarseCount = 0;
    }

    /** How much the input around each place within centre +- range looks like it does around 'like'. */
    struct Likeness
    {
        int reach = 1;         // so many places on either side of the centre, a coarse step apart
        int shift = 0;         // 'like' itself is this many places from the centre
        double fraction = 0.0; // the places are this part of a step later (both positions were rounded down)
        std::array<float, (size_t) (2 * maxReach + 1)> score;
    };

    void compare (double like, double centre, double range, double length, Likeness& l) const noexcept
    {
        const int n = juce::jlimit (8, maxCompare, (int) (length / coarseStep));
        const int reach = juce::jlimit (1, maxReach, (int) (range / coarseStep));
        const double wantAt = like / coarseStep, centreAt = centre / coarseStep;
        const auto from = (int64_t) std::floor (wantAt) - n / 2, around = (int64_t) std::floor (centreAt) - n / 2;
        l.reach = reach;
        l.shift = (int) juce::jlimit ((int64_t) -100000, (int64_t) 100000, from - around);
        l.fraction = (wantAt - std::floor (wantAt)) - (centreAt - std::floor (centreAt));

        std::array<float, (size_t) maxCompare> ref;
        std::array<float, (size_t) (maxCompare + 2 * maxReach + 1)> area;
        copyCoarse (from, n, ref.data());
        copyCoarse (around - reach, n + 2 * reach, area.data());
        const double refPower = 1.0e-9 + (double) dot (ref.data(), ref.data(), n);
        double power = (double) dot (area.data(), area.data(), n);
        for (int k = 0; k <= 2 * reach; ++k)
        {
            l.score[(size_t) k] = (float) ((double) dot (ref.data(), area.data() + k, n) / std::sqrt (refPower * juce::jmax (1.0e-9, power)));
            const double out = area[(size_t) k], in = k < 2 * reach ? area[(size_t) (k + n)] : 0.0f;
            power += in * in - out * out;
        }
    }

    void copyCoarse (int64_t from, int n, float* dest) const noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            const auto k = from + i;
            dest[i] = k < 0 || k >= coarsePos || k <= coarsePos - coarseSize ? 0.0f : coarse[(size_t) (k & (coarseSize - 1))];
        }
    }

    struct ChannelState { float last = 0.0f, high = 0.0f, low = 0.0f; };

    double sampleRate = 48000.0;
    std::array<std::vector<float>, 2> ring;
    int mask = 0;
    int64_t pos = 0;
    bool mono = false;

    std::array<ChannelState, 2> channelState {};
    std::array<std::array<float, 64>, 2> energy {}; // per millisecond: highs, mids
    double highSum = 0.0, midSum = 0.0;
    float midLow = 0.0f, midHigh = 0.0f;
    int hitStep = 48, stepCount = 0, numHits = 0;
    int64_t steps = 0, lastHitStep = -1000;
    std::array<int64_t, (size_t) maxHits> hits {};

    std::array<float, (size_t) coarseSize> coarse {}; // mono, about 8 kHz
    float coarseLow = 0.35f, coarse1 = 0.0f, coarse2 = 0.0f, coarseSum = 0.0f;
    int coarseStep = 6, coarseCount = 0;
    int64_t coarsePos = 0;
};

//==============================================================================
/** The pitch over time, in step with the input: one value (in tenths of a cent) per short slot of the song. */
class Amounts
{
public:
    void prepare (int samplesPerSlot, int samplesNeeded)
    {
        slot = samplesPerSlot;
        int size = 64;
        while (size * slot < samplesNeeded)
            size *= 2;
        values.assign ((size_t) size, 0);
    }

    void reset() noexcept
    {
        std::fill (values.begin(), values.end(), 0);
        lastMove = -1;
    }

    void write (int64_t from, int n, int tenths) noexcept
    {
        if (tenths != 0)
            lastMove = from + n - 1;
        for (auto s = from / slot; s <= (from + n - 1) / slot; ++s)
            values[(size_t) s & (values.size() - 1)] = tenths;
    }

    int at (int64_t t) const noexcept          { return values[(size_t) (juce::jmax ((int64_t) 0, t) / slot) & (values.size() - 1)]; }
    double speedAt (int64_t t) const noexcept  { return std::pow (2.0, at (t) / 12000.0); }

    /** Is the knob at 0 from here to there (up to what has come in)? */
    bool isZero (int64_t from, int64_t to) const noexcept
    {
        for (auto s = juce::jmax ((int64_t) 0, from) / slot; s * slot < to; ++s)
            if (values[(size_t) s & (values.size() - 1)] != 0)
                return false;
        return true;
    }
    /** The last position with the knob anywhere but at 0. */
    int64_t lastNonZero() const noexcept { return lastMove; }

private:
    std::vector<int> values;
    int slot = 32;
    int64_t lastMove = -1;
};

//==============================================================================
/** Where to read the input for song time t. Away from the hits: at t. Around a hit (zone) on the line
    that runs at the speed of the new pitch and passes the hit at its own time, so it comes out exactly
    where it was, unsmeared; from there it goes back to t within 'back'. Hits close together share the
    space between them. */
inline double readingPosition (double t, double speed, const Input::Hits& hits, double zone, double back) noexcept
{
    const double extra = speed - 1.0, since = t - hits.before, until = hits.after - t, gap = hits.after - hits.before;
    if (gap < 2.0 * zone + back)
    {
        constexpr double slowest = 0.25, fastest = 3.0; // the reading speed between the two lines
        const double z = juce::jmin (zone, speed > 1.0 ? gap * (1.0 - slowest) / (2.0 * (speed - slowest))
                                                       : gap * (fastest - 1.0) / (2.0 * (fastest - speed)));
        if (since <= z)
            return t + extra * since;
        if (until <= z)
            return t - extra * until;
        return t + extra * z * (1.0 - 2.0 * (since - z) / juce::jmax (1.0, gap - 2.0 * z));
    }
    const auto ahead = [=] (double distance)
    {
        return distance <= zone ? extra * distance
             : distance < zone + back ? extra * zone * (1.0 - (distance - zone) / back) : 0.0;
    };
    return t + ahead (since) - ahead (until);
}

//==============================================================================
/** The spectral envelope of a voice (its formants): a curve through the tops of the harmonics, level half
    the way to the next one and blended in between. (The usual cepstral curve is smoother, but overshoots
    beside a lone partial: a whistled note came out 27 dB too loud.) */
class FormantEnvelope
{
public:
    void prepare (double fs, int fftSize)
    {
        binsPerPoint = 1;
        while (binsPerPoint < 8 && 2 * binsPerPoint * fs / fftSize < 25.0) // a grid of 12 to 25 Hz
            binsPerPoint *= 2;
        points = fftSize / 2 / binsPerPoint + 1;
        spacing = binsPerPoint * fs / fftSize;
        for (auto* v : { &tops, &wide, &curve })
            v->assign ((size_t) (points + 2 * margin), 0.0f);
    }

    /** power: fftSize / 2 + 1 bins. period: of the voice, in seconds (0: none). */
    void find (const std::vector<float>& power, double period) noexcept
    {
        const int top = (int) power.size() - 1;
        float* t = tops.data() + margin;
        float loudest = 1.0e-14f;
        for (int k = 0; k < points; ++k)
        {
            float here = 1.0e-14f;
            for (int i = juce::jmax (0, k * binsPerPoint - binsPerPoint / 2); i <= juce::jmin (top, k * binsPerPoint + binsPerPoint / 2); ++i)
                here = juce::jmax (here, power[(size_t) i]);
            t[k] = here;
            loudest = juce::jmax (loudest, here);
        }
        for (int k = 0; k < points; ++k)
            t[k] = 0.5f * std::log (juce::jmax (t[k], loudest * 1.0e-9f)); // (90 dB of range is plenty)

        const double harmonics = (period > 0.0 ? 1.0 / period : 120.0) / spacing; // apart, in points
        if (period > 0.0)
        {
            // there is nothing below the fundamental to put the curve on: it goes on level from there
            const int fundamental = juce::jlimit (1, points - 2, juce::roundToInt (harmonics));
            const float level = juce::jmax (t[fundamental - 1], t[fundamental], t[fundamental + 1]);
            for (int k = 0; k < fundamental; ++k)
                t[k] = juce::jmax (t[k], level);
        }
        const int reach = juce::jlimit (1, margin, (int) std::ceil (0.5 * harmonics));
        extend (tops);
        float* w = wide.data() + margin;
        std::copy_n (t, points, w);
        for (int d = 1; d <= reach; ++d)
        {
            juce::FloatVectorOperations::max (w, w, t - d, points);
            juce::FloatVectorOperations::max (w, w, t + d, points);
        }
        extend (wide);
        float* c = curve.data() + margin;
        const float norm = 1.0f / (float) (reach + 1); // of a raised cosine this long
        juce::FloatVectorOperations::copyWithMultiply (c, w, norm, points);
        for (int d = 1; d <= reach; ++d)
        {
            const float h = norm * (float) (0.5 + 0.5 * std::cos (pi * d / (reach + 1.0)));
            juce::FloatVectorOperations::addWithMultiply (c, w - d, h, points);
            juce::FloatVectorOperations::addWithMultiply (c, w + d, h, points);
        }
    }

    /** The curve (natural logarithm of the level) at a bin of the transform. */
    float at (double bin) const noexcept
    {
        const double x = juce::jlimit (0.0, points - 1.001, bin / binsPerPoint);
        const auto i = (size_t) x;
        const float* c = curve.data() + margin;
        return c[i] + (float) (x - (double) i) * (c[i + 1] - c[i]);
    }

private:
    static constexpr int margin = 40; // points: half of 900 Hz and some

    void extend (std::vector<float>& v) const noexcept
    {
        std::fill_n (v.begin(), margin, v[(size_t) margin]);
        std::fill (v.begin() + margin + points, v.end(), v[(size_t) (margin + points - 1)]);
    }

    int points = 1025, binsPerPoint = 2;
    double spacing = 23.4;
    std::vector<float> tops, wide, curve;
};

//==============================================================================
/** One algorithm. The shifter asks it for song times one after another, 'latency' behind the input. */
class Engine
{
public:
    virtual ~Engine() = default;
    /** Begin (again), so that the output is complete from this song time on. */
    virtual void start (int64_t from) noexcept = 0;
    /** How far ahead of the song time to begin without a burst of work. */
    virtual int warmUp() const noexcept = 0;
    /** Do the work that is due now that the input has come this far. */
    virtual void advance (const Input&, const Amounts&) noexcept = 0;
    /** Adds the song times t to t + n. */
    virtual void add (const Input&, const Amounts&, int64_t t, int n, float* l, float* r) noexcept = 0;
};

//==============================================================================
struct SpectralSetup
{
    double window = 0.064;               // seconds
    double from = 0.0, to = 0.0;         // Hz: the partials this layer plays (to = 0: no limit)
    bool voice = false;                  // stay in step with the voice's pulses and keep its formants
};

/** A phase vocoder that works in song time: every frame is a grain of the input around the reading
    position (see readingPosition), played at the speed of the new pitch, in place. What is left to do
    is to line up the phases: each peak of the spectrum, with everything around it, is turned by one
    angle - the same in both channels - so that its partial runs on from the grain before. Where a hit
    dominates, the angle is 0: on the line through the hit the grains then add up to the hit itself. */
class SpectralLayer
{
public:
    void prepare (double fs, int latencySamples, const SpectralSetup& s)
    {
        sampleRate = fs;
        setup = s;
        kernel = ReadKernel::get().tableFor (1.0);
        hop = juce::jmax (16, juce::roundToInt (s.window * fs / hopsPerWindow));
        window = hopsPerWindow * hop;
        int size = 64;
        while (size < window * 5 / 4) // room for the grain to spread: turning phases and moving formants filters it
            size *= 2;
        fft.prepare (size);
        bins = size / 2 + 1;
        // a frame is due when the input is 'look' ahead of it, and has one hop of time to get done
        look = latencySamples - zoneHops * hop - hop;

        shape.resize ((size_t) window + 2);
        for (int i = 0; i < (int) shape.size(); ++i)
            shape[(size_t) i] = (float) (0.5 - 0.5 * std::cos (2.0 * pi * i / window));
        // a layer that does a part of the spectrum doesn't look for partials far outside it
        const double hz = fs / size;
        bottom = juce::jmax (0, (int) (0.6 * s.from / hz) - 4);
        ceiling = s.to > 0.0 ? juce::jmin (bins, (int) (1.6 * s.to / hz) + 8) : bins;
        firstOwn = juce::jmin (bins, (int) std::ceil (s.from / hz));
        endOwn = s.to > 0.0 ? juce::jmin (bins, (int) std::ceil (s.to / hz)) : bins;

        for (auto* set : { &re, &im, &lastRe, &lastIm })
            for (auto& v : *set)
                v.assign ((size_t) bins, 0.0f);
        for (auto* v : { &angle, &newAngle, &power, &lastPower, &quietPower, &hitReference, &turnRe, &turnIm, &gain, &level, &workRe, &workIm })
            v->assign ((size_t) bins, 0.0f);
        buffer.assign ((size_t) size, 0.0f);
        for (auto& g : grain)
            g.assign ((size_t) (2 * grainReach()), 0.0f);

        int ringSize = 64;
        while (ringSize < 2 * zoneHops * hop + 4 * hop)
            ringSize *= 2;
        ringMask = ringSize - 1;
        for (auto* v : { &out[0], &out[1], &outSum })
            v->assign ((size_t) ringSize, 0.0f);
        if (s.voice)
            formants.prepare (fs, size);
        start (0);
    }

    int warmUp() const noexcept { return window; }

    void start (int64_t from) noexcept
    {
        const auto first = from - zoneHops * hop;
        next = first >= 0 ? first / hop * hop : -((-first + hop - 1) / hop) * hop; // on the grid, not later
        stage = 0;
        fresh = true;
        lastHit = -1;
        haveQuiet = false;
        repeats = 0.0;
        std::fill (angle.begin(), angle.end(), 0.0f);
        for (auto* v : { &out[0], &out[1], &outSum })
            std::fill (v->begin(), v->end(), 0.0f);
    }

    /** The work of a frame is spread over a hop in nine parts of about the same size, so short audio
        blocks never have to do a whole one. */
    void advance (const Input& in, const Amounts& amounts) noexcept
    {
        while (in.position() >= next + look + (int64_t) stage * hop / numStages)
        {
            switch (stage)
            {
                case 0: place (in, amounts); analyse (in, 0); break;
                case 1: if (! monoFrame) analyse (in, 1); break;
                case 2: findPower (in); break;
                case 3: linePhasesUp (0); break;
                case 4: linePhasesUp (1); break;
                case 5: synthesise (0); break;
                case 6: if (! monoFrame) synthesise (1); break;
                case 7: addGrain (0); break;
                default: addGrain (1); break;
            }
            if (++stage == numStages)
            {
                stage = 0;
                lastPosition = position;
                lastWhole = whole;
                lastSpeed = speed;
                fresh = false;
                next += hop;
            }
        }
    }

    void add (int64_t t, int n, float* l, float* r) noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            const auto k = (size_t) ((t + i) & ringMask);
            // the windows add up to 1; they don't at the start, or while the pitch changes the grains' length
            if (const float w = outSum[k]; w > 0.02f)
            {
                l[i] += out[0][k] / w;
                r[i] += out[1][k] / w;
            }
            out[0][k] = out[1][k] = outSum[k] = 0.0f;
        }
    }

private:
    static constexpr int hopsPerWindow = 8;
    static constexpr int zoneHops = 3; // half of the longest grain: 3/8 of the window
    static constexpr int numStages = 9;

    int grainReach() const noexcept { return zoneHops * hop + ReadKernel::taps; }

    /** Where this frame reads the input. */
    void place (const Input& in, const Amounts& amounts) noexcept
    {
        monoFrame = in.isMono();
        speed = amounts.speedAt (next);
        shifted = amounts.at (next) != 0;
        if (fresh)
            lastSpeed = speed;
        const auto known = next + look - in.hitDelay();
        const double zone = zoneHops * hop / juce::jmax (1.0, speed);
        const double t = (double) next;
        const auto around = in.hitsAround (t, known);
        const double back = juce::jlimit ((double) hop, 0.43 * window, (double) (look - in.hitDelay()) - zone);
        position = readingPosition (t, speed, around, zone, back);

        voiced = 0.0;
        if (setup.voice && ! fresh && around.nearest (t) > zone)
        {
            // straight on from the grain before, or a few ms to and fro to where the waveform is the same again: the
            // voice's pulses then stay pulses (their harmonics keep their places to each other)
            double alike = 0.0;
            const double goesOn = lastPosition + 0.5 * (speed + lastSpeed) * hop;
            position += in.findPulse (goesOn, position, 0.0085 * sampleRate, 0.012 * sampleRate, 0.03, alike);
            if (alike >= 0.0)
                repeats = alike;
            voiced = juce::jlimit (0.0, 1.0, (repeats - 0.8) / 0.18);
        }
        whole = (int64_t) std::llround (position);

        // a hit inside the window?
        const auto near = in.hitsAround ((double) whole, known);
        const double behind = (double) whole - near.before, ahead = near.after - (double) whole;
        hit = juce::jmin (behind, ahead) < 0.5 * window - 8.0 ? (int64_t) (behind <= ahead ? near.before : near.after) : -1;
    }

    void analyse (const Input& in, int channel) noexcept
    {
        const auto c = (size_t) channel;
        std::swap (re[c], lastRe[c]);
        std::swap (im[c], lastIm[c]);
        const int size = fft.size(), halfWindow = window / 2;
        // the middle of the window goes to the start of the buffer: phases then count from the middle
        in.copy (channel, whole, halfWindow, buffer.data());
        in.copy (channel, whole - halfWindow, halfWindow, buffer.data() + size - halfWindow);
        juce::FloatVectorOperations::multiply (buffer.data(), shape.data() + halfWindow, halfWindow);
        juce::FloatVectorOperations::multiply (buffer.data() + size - halfWindow, shape.data(), halfWindow);
        std::fill (buffer.begin() + halfWindow, buffer.begin() + size - halfWindow, 0.0f);
        fft.forward (buffer.data(), re[c].data(), im[c].data());
    }

    void findPower (const Input& in) noexcept
    {
        std::swap (power, lastPower);
        const float scale = monoFrame ? 2.0f : 1.0f;
        for (size_t k = 0; k < (size_t) bins; ++k)
            power[k] = scale * (re[0][k] * re[0][k] + im[0][k] * im[0][k]) + 1.0e-20f;
        if (! monoFrame)
            for (size_t k = 0; k < (size_t) bins; ++k)
                power[k] += re[1][k] * re[1][k] + im[1][k] * im[1][k];

        // what sounded before the hit: the last frame without one, or the one before it when hits are dense
        if (hit < 0)
        {
            quietPower = power;
            haveQuiet = true;
        }
        else if (hit != lastHit)
        {
            hitReference = haveQuiet ? quietPower : fresh ? power : lastPower;
            haveQuiet = false;
        }
        lastHit = hit;

        // the part of the spectrum that is left below half the sample rate at the new pitch
        const int size = fft.size();
        top = juce::jmin (bins, (int) (0.5 * size / juce::jmax (1.0, speed)));
        std::fill (gain.begin(), gain.end(), 1.0f);
        if (speed > 1.0)
            for (int i = 0; i < 8; ++i)
                gain[(size_t) juce::jmax (0, top - 1 - i)] = (float) (i + 0.5) / 8.0f;
        top = juce::jmin (top, ceiling);

        if (setup.voice && shifted)
            keepFormants (in.findPeriod (position));
    }

    /** Each partial gets the level the voice had at its new frequency, so the formants stay where they were. */
    void keepFormants (double period) noexcept
    {
        formants.find (power, period);
        // At most +36 dB: a recording that ends at 16 kHz has nothing up there to bring back. And a sound
        // that isn't a voice - one lone partial, moved to where nothing was - must neither vanish nor jump.
        double before = 1.0e-30, after = 1.0e-30;
        for (int k = 0; k < top; ++k)
        {
            const auto i = (size_t) k;
            level[i] = juce::jlimit (-6.0f, 4.15f, formants.at (k * speed) - formants.at (k));
            const auto g = (double) std::exp (level[i]);
            before += power[i];
            after += g * g * power[i];
        }
        const float lowest = after < 0.1 * before ? -1.15f : -6.0f, highest = after > 6.0 * before ? 0.9f : 4.15f;
        // An octave up, half as many harmonics carry the same formants (and the breath is spread over twice the
        // width): each gets 3 dB more, or a voice would sink into the mix as it goes up
        const auto density = (float) std::sqrt (speed);
        for (int k = 0; k < top; ++k)
            gain[(size_t) k] *= density * std::exp (juce::jlimit (lowest, highest, level[(size_t) k]));
    }

    /** One angle per peak, for the whole region around it (the lower half of the bins, then the rest). */
    void linePhasesUp (int part) noexcept
    {
        const double moved = position - lastPosition;                          // this frame's reading position, from the last one's
        const double turn = 0.5 * (speed + lastSpeed) * hop - moved;           // how much further the output has gone meanwhile
        const auto distance = (double) (whole - lastWhole);                    // between the two transforms
        const float* p = power.data();
        const int last = top, half = bottom + (last - bottom) / 2;
        if (part == 0)
            scan = { bottom, bottom, -1, 0.0f };
        for (int k = part == 0 ? bottom : half; k < (part == 0 ? half : last); ++k)
        {
            const float here = p[k];
            if (isPeak (p, k))
            {
                if (scan.peak >= 0)
                {
                    turnRegion (scan.from, scan.lowestAt, scan.peak, turn, distance);
                    scan.from = scan.lowestAt;
                }
                scan.peak = k;
                scan.lowest = here;
                scan.lowestAt = k + 1;
            }
            else if (scan.peak >= 0 && here < scan.lowest)
            {
                scan.lowest = here;
                scan.lowestAt = k;
            }
        }
        if (part == 0)
            return;
        turnRegion (scan.from, last, juce::jmax (bottom, scan.peak), turn, distance);
        std::fill (newAngle.begin() + last, newAngle.end(), 0.0f);
        std::swap (angle, newAngle);
    }

    /** Higher than the two bins on either side. */
    bool isPeak (const float* p, int k) const noexcept
    {
        const float here = p[k];
        return ! ((k > 0 && p[k - 1] >= here) || (k + 1 < bins && p[k + 1] > here)
                  || (k > 1 && p[k - 2] >= here) || (k + 2 < bins && p[k + 2] > here));
    }

    void turnRegion (int from, int to, int peak, double turn, double distance) noexcept
    {
        double a = 0.0;
        const auto i = (size_t) peak;
        bool onHit = false;
        if (hit >= 0)
        {
            float now = 0.0f, was = 0.0f;
            for (int k = from; k < to; ++k)
            {
                now += power[(size_t) k];
                was += hitReference[(size_t) k];
            }
            onHit = now > 2.5f * was;
        }
        if (! fresh && ! onHit)
        {
            // the partial's frequency (radians per sample), from how far its phase went between the two frames
            const double centre = 2.0 * pi * peak / fft.size();
            double frequency = centre;
            if (std::abs (distance) > 0.2 * hop && std::abs (distance) < 3.5 * hop)
            {
                double cr = (double) re[0][i] * lastRe[0][i] + (double) im[0][i] * lastIm[0][i];
                double ci = (double) im[0][i] * lastRe[0][i] - (double) re[0][i] * lastIm[0][i];
                if (! monoFrame)
                {
                    cr += (double) re[1][i] * lastRe[1][i] + (double) im[1][i] * lastIm[1][i];
                    ci += (double) im[1][i] * lastRe[1][i] - (double) re[1][i] * lastIm[1][i];
                }
                frequency += wrapped ((double) std::atan2 ((float) ci, (float) cr) - centre * distance) / distance;
            }
            else if (peak > 0 && peak < bins - 1)
            {
                frequency += 2.0 * pi / fft.size() * offsetOfPeak (i);
            }
            a = wrapped ((double) angle[i] + frequency * turn);
            // A voice's pulses line all of its harmonics up: what is left of the angles is error, and goes. (Not so
            // with several voices at once: each needs its own angles, or they fall back to their old pitch.)
            a *= 1.0 - 0.35 * voiced;
        }
        const float cs = std::cos ((float) a), sn = std::sin ((float) a);
        for (auto k = (size_t) from; k < (size_t) to; ++k)
        {
            newAngle[k] = (float) a;
            turnRe[k] = cs * gain[k];
            turnIm[k] = sn * gain[k];
        }

        // with two layers every partial belongs to one of them, all of it: shared between both, it would
        // fade wherever their angles differ. (A hit has the same angle everywhere: it is split at the border.)
        if (firstOwn > 0 || endOwn < bins)
        {
            const double at = peak > 0 && peak < bins - 1 ? peak + offsetOfPeak (i) : peak;
            const double hz = at * sampleRate / fft.size();
            const bool own = onHit || (hz >= setup.from && (setup.to <= 0.0 || hz < setup.to));
            for (int k = from; k < to; ++k)
                if (! own || (onHit && (k < firstOwn || k >= endOwn)))
                    turnRe[(size_t) k] = turnIm[(size_t) k] = 0.0f;
        }
    }

    /** Where between the bins a peak really is. */
    double offsetOfPeak (size_t peak) const noexcept
    {
        return Input::peakOffset (std::log ((double) power[peak - 1]), std::log ((double) power[peak]), std::log ((double) power[peak + 1]));
    }

    static double wrapped (double a) noexcept { return a - 2.0 * pi * std::round (a / (2.0 * pi)); }

    /** The turned spectrum back to a grain, laid out in order around its middle. */
    void synthesise (int channel) noexcept
    {
        const auto c = (size_t) channel;
        const float *x = re[c].data(), *y = im[c].data(), *tr = turnRe.data(), *ti = turnIm.data();
        float *wr = workRe.data(), *wi = workIm.data();
        for (auto* w : { wr, wi })
        {
            std::fill (w, w + bottom, 0.0f);
            std::fill (w + top, w + bins, 0.0f);
        }
        for (int k = bottom; k < top; ++k)
        {
            wr[k] = x[k] * tr[k] - y[k] * ti[k];
            wi[k] = x[k] * ti[k] + y[k] * tr[k];
        }
        fft.inverse (wr, wi, buffer.data());
        // (where the reach is longer than half the transform, the grain is silent there anyway)
        const int size = fft.size(), reach = grainReach(), some = juce::jmin (reach, size / 2);
        auto& g = grain[c];
        std::fill (g.begin(), g.end(), 0.0f);
        std::copy_n (buffer.data(), some, g.data() + reach);
        std::copy_n (buffer.data() + size - some, some, g.data() + reach - some);
    }

    /** Plays the grain at the new speed around its song time, without the window of the transform and with
        a shorter one that adds up to 1. */
    void addGrain (int part) noexcept
    {
        const int hops = juce::jlimit (2, 2 * zoneHops, (int) (2 * zoneHops / juce::jmax (1.0, speed) + 1.0e-9));
        const int length = hops * hop, first = -(length / 2), middle = first + length / 2;
        const int from = part == 0 ? first : middle, to = part == 0 ? middle : first + length;
        const float norm = 2.0f / (float) hops;
        const double fraction = position - (double) whole;
        const float *gl = grain[0].data() + grainReach() - ReadKernel::before;
        const float *gr = grain[monoFrame ? 0 : 1].data() + grainReach() - ReadKernel::before;
        const float* w = shape.data() + window / 2;

        // a cosine by turning a pointer: cheaper than std::cos, and exact enough in double
        const double step = 2.0 * pi / length, stepRe = std::cos (step), stepIm = std::sin (step);
        double pRe = std::cos (step * from), pIm = std::sin (step * from);
        for (int m = from; m < to; ++m)
        {
            const double x = m * speed + fraction, below = std::floor (x);
            const int i = (int) below;
            const auto f = (float) (x - below);
            const float window_ = w[i] + f * (w[i + 1] - w[i]);
            const float fade = (0.5f + 0.5f * (float) pRe) * norm;
            float l, r;
            ReadKernel::read (kernel, gl + i, gr + i, f, l, r);
            const auto k = (size_t) ((next + m) & ringMask);
            const float g = fade / window_;
            out[0][k] += g * l;
            out[1][k] += g * r;
            outSum[k] += fade;
            const double re_ = pRe * stepRe - pIm * stepIm;
            pIm = pRe * stepIm + pIm * stepRe;
            pRe = re_;
        }
    }

    double sampleRate = 48000.0;
    SpectralSetup setup;
    const float* kernel = nullptr;
    int hop = 384, window = 3072, bins = 2049, look = 0, top = 2049;
    int bottom = 0, ceiling = 2049, firstOwn = 0, endOwn = 2049; // the bins this layer looks at, and those it plays
    struct Scan { int from, lowestAt, peak; float lowest; } scan { 0, 0, -1, 0.0f }; // the search for peaks, between its two parts
    RealFft fft;
    std::vector<float> shape, gain, level;
    std::array<std::vector<float>, 2> re, im, lastRe, lastIm, grain, out;
    std::vector<float> angle, newAngle, power, lastPower, quietPower, hitReference, turnRe, turnIm, workRe, workIm, buffer, outSum;
    int ringMask = 0;
    FormantEnvelope formants;

    // the frame being made
    int64_t next = 0, whole = 0, lastWhole = 0;
    int stage = 0;
    double position = 0.0, lastPosition = 0.0, speed = 1.0, lastSpeed = 1.0;
    double repeats = 0.0, voiced = 0.0; // how well the waveform repeats itself; is it one voice (0 to 1)
    int64_t hit = -1, lastHit = -1; // the hit inside this frame, or -1
    bool fresh = true, shifted = false, monoFrame = false, haveQuiet = false;
};

/** One or more spectral layers side by side, each doing its part of the spectrum. */
class SpectralEngine : public Engine
{
public:
    void prepare (double fs, int latencySamples, const std::vector<SpectralSetup>& setups)
    {
        layers = std::vector<SpectralLayer> (setups.size());
        for (size_t i = 0; i < setups.size(); ++i)
            layers[i].prepare (fs, latencySamples, setups[i]);
    }

    void start (int64_t from) noexcept override
    {
        for (auto& l : layers)
            l.start (from);
    }
    int warmUp() const noexcept override
    {
        int longest = 0;
        for (const auto& l : layers)
            longest = juce::jmax (longest, l.warmUp());
        return longest;
    }
    void advance (const Input& in, const Amounts& amounts) noexcept override
    {
        for (auto& l : layers)
            l.advance (in, amounts);
    }
    void add (const Input&, const Amounts&, int64_t t, int n, float* l, float* r) noexcept override
    {
        for (auto& layer : layers)
            layer.add (t, n, l, r);
    }

private:
    std::vector<SpectralLayer> layers;
};

//==============================================================================
struct SplicedSetup
{
    double piece = 0.050, fade = 0.010; // seconds
    bool fit = true;                    // look for the splice where the waveforms fit, and keep the hits in place
};

/** The classic way, in the time domain: pieces of the input, each played at the new speed, joined by
    short crossfades. */
class SplicedEngine : public Engine
{
public:
    void prepare (double fs, int latencySamples, const SplicedSetup& s)
    {
        setup = s;
        sampleRate = fs;
        latency = latencySamples;
        fade = juce::jmax (8, juce::roundToInt (s.fade * fs));
        zone = 0.018 * fs;
        glide = 1.0 - std::exp (-16.0 / (0.002 * fs));
        const int longest = 2 * fade + 8;
        tail.assign ((size_t) longest, 0.0f);
        area.assign ((size_t) (longest + 2 * ((int) (fs / 8000.0) + 4)), 0.0f);
        ReadKernel::get();
        start (0);
    }

    void start (int64_t from) noexcept override
    {
        time = from;
        nextCut = from;
        read = readBefore = (double) from;
        fadeLeft = 0;
        fresh = true;
    }
    int warmUp() const noexcept override { return 0; }
    void advance (const Input&, const Amounts&) noexcept override {}

    void add (const Input& in, const Amounts& amounts, int64_t t, int n, float* l, float* r) noexcept override
    {
        if (t != time)
            start (t);
        for (int i = 0; i < n; ++i, ++time)
        {
            if ((time & 15) == 0 || fresh)
            {
                // to another pitch within a few ms: the read head never jumps, and its speed doesn't either
                const double target = amounts.speedAt (time);
                speed = fresh || std::abs (target - speed) < 1.0e-5 ? target : speed + glide * (target - speed);
                table = ReadKernel::get().tableFor (juce::jmax (speed, target));
                fresh = false;
            }
            if (time >= nextCut && fadeLeft == 0)
                cut (in);
            float a, b;
            readAt (in, read, a, b);
            read += speed;
            if (fadeLeft > 0)
            {
                float c, d;
                readAt (in, readBefore, c, d);
                readBefore += speed;
                // the level stays the same, however alike the two pieces are
                const float x = 1.0f - (float) fadeLeft / (float) fadeLength, w = x * x * (3.0f - 2.0f * x), v = 1.0f - w;
                const float g = 1.0f / std::sqrt (w * w + v * v + 2.0f * w * v * alike);
                a = g * (w * a + v * c);
                b = g * (w * b + v * d);
                --fadeLeft;
            }
            l[i] += a;
            r[i] += b;
        }
    }

private:
    void readAt (const Input& in, double at, float& l, float& r) const noexcept
    {
        const double below = std::floor (at);
        const auto from = (int64_t) below - ReadKernel::before;
        const float* xl = in.piece (0, from);
        const float* xr = in.piece (1, from);
        if (xl == nullptr || xr == nullptr) // (at the very start)
        {
            std::array<float, (size_t) ReadKernel::taps> sl, sr;
            in.copy (0, from, ReadKernel::taps, sl.data());
            in.copy (1, from, ReadKernel::taps, sr.data());
            ReadKernel::read (table, sl.data(), sr.data(), (float) (at - below), l, r);
            return;
        }
        ReadKernel::read (table, xl, xr, (float) (at - below), l, r);
    }

    /** The next piece. */
    void cut (const Input& in) noexcept
    {
        double length = setup.piece * sampleRate;
        const auto t = (double) time;
        if (! setup.fit) // cycles: always the same length, wherever that lands
        {
            join (t + 0.5 * length * (1.0 - speed), fade, 0.0f);
            nextCut = time + (int64_t) length;
            return;
        }
        const auto hits = in.hitsAround (t, time + latency - in.hitDelay());
        const double wait = hits.after - t, room = wait - zone;
        if (room < 1.3 * fade)
        {
            // onto the line that passes the next hit exactly at its time, and stay on it until the attack is over
            const double line = hits.after - wait * speed;
            if (std::abs (read - line) > 0.5)
            {
                const int len = juce::jlimit (16, fade, (int) (0.8 * wait));
                join (line, len, similarity (in, read, line, len));
            }
            nextCut = (int64_t) (hits.after + zone);
            return;
        }
        if (room < 1.9 * length) // whole pieces up to there
            length = room / juce::jmax (1.0, std::round (room / length));
        splice (in, length, hits.before + 0.008 * sampleRate, hits.after - 0.001 * sampleRate);
        nextCut = time + (int64_t) length;
    }

    /** Joins the piece that fits best; it plays neither the last hit (earliest) nor the next one (latest). */
    void splice (const Input& in, double length, double earliest, double latest) noexcept
    {
        const double range = 0.012 * sampleRate;
        const double wanted = (double) time + 0.5 * length * (1.0 - speed); // its middle is then on time
        const double lastStart = latest - (length + fade) * speed;
        double lo = juce::jmax (wanted - range, earliest), hi = juce::jmin (wanted + range, lastStart);
        if (hi < lo + 0.25 * range)
        {
            if (lastStart < earliest)            // no room between the two hits
                lo = hi = juce::jmax (earliest, juce::jmin (wanted, lastStart));
            else if (wanted - range > lastStart) // it would run into the next hit
            {
                hi = lastStart;
                lo = juce::jmax (earliest, lastStart - range);
            }
            else                                 // it would repeat the last one
            {
                lo = earliest;
                hi = juce::jmin (lastStart, earliest + range);
            }
        }
        const double middle = 0.5 * (lo + hi), reach = juce::jmax (2.0 * in.getCoarseStep(), 0.5 * (hi - lo));
        const double overlap = fade * speed;
        double quality = 0.0;
        const double rough = middle + in.findSimilar (read + 0.5 * overlap, middle + 0.5 * overlap, reach, 0.016 * sampleRate, 0.06, quality);

        // then to a fraction of a sample, in stereo
        const int around = in.getCoarseStep() + 2, count = juce::jlimit (16, (int) tail.size(), (int) overlap);
        const auto from = (int64_t) std::floor (read), candidate = (int64_t) std::floor (rough);
        std::array<double, 128> score {};
        std::array<double, 2> tailPower {}, areaPower {};
        const int places = juce::jmin (127, 2 * around + 1);
        std::array<double, 128> cross {}, energy {};
        for (int c = 0; c < 2; ++c)
        {
            in.copy (c, from, count, tail.data());
            in.copy (c, candidate - around, count + 2 * around, area.data());
            tailPower[(size_t) c] = (double) dot (tail.data(), tail.data(), count);
            areaPower[(size_t) c] = (double) dot (area.data(), area.data(), count);
            for (int k = 0; k < places; ++k)
            {
                cross[(size_t) k] += (double) dot (tail.data(), area.data() + k, count);
                energy[(size_t) k] += juce::jmax (0.0, areaPower[(size_t) c]);
                const double out = area[(size_t) k], in_ = k + 1 < places ? area[(size_t) (k + count)] : 0.0f;
                areaPower[(size_t) c] += in_ * in_ - out * out;
            }
        }
        int at = around;
        double best = -9.0;
        for (int k = 0; k < places; ++k)
        {
            score[(size_t) k] = cross[(size_t) k] / std::sqrt ((1.0e-9 + tailPower[0] + tailPower[1]) * (1.0e-9 + energy[(size_t) k]));
            if (score[(size_t) k] > best)
            {
                best = score[(size_t) k];
                at = k;
            }
        }
        const double between = at > 0 && at < places - 1 ? Input::peakOffset (score[(size_t) at - 1], best, score[(size_t) at + 1]) : 0.0;
        join ((double) (candidate - around + at) + between + (read - (double) from), fade, (float) best);
    }

    double similarity (const Input& in, double a, double b, int n) noexcept
    {
        n = juce::jmin (n, (int) tail.size());
        double cross = 0.0, pa = 1.0e-9, pb = 1.0e-9;
        for (int c = 0; c < 2; ++c)
        {
            in.copy (c, (int64_t) std::floor (a), n, tail.data());
            in.copy (c, (int64_t) std::floor (b), n, area.data());
            cross += (double) dot (tail.data(), area.data(), n);
            pa += (double) dot (tail.data(), tail.data(), n);
            pb += (double) dot (area.data(), area.data(), n);
        }
        return cross / std::sqrt (pa * pb);
    }

    void join (double to, int length, double howAlike) noexcept
    {
        readBefore = read;
        read = to;
        fadeLength = fadeLeft = length;
        alike = (float) juce::jlimit (-0.3, 1.0, howAlike);
    }

    SplicedSetup setup;
    double sampleRate = 48000.0, zone = 864.0;
    int latency = 0, fade = 480;
    const float* table = nullptr;
    std::vector<float> tail, area;

    int64_t time = 0, nextCut = 0;
    double read = 0.0, readBefore = 0.0, speed = 1.0, glide = 0.15;
    bool fresh = true;
    int fadeLeft = 0, fadeLength = 1;
    float alike = 0.0f;
};
} // namespace pitch

//==============================================================================
/** PITCH: moves the pitch of the whole signal by up to an octave; tempo and timing stay.

    It works 120 ms behind the input, always the same whatever the knob and the algorithm (the host is
    told and lines the track up), so it knows every hit before it is due: the hits stay exactly where
    they were, and the engines take what has to be repeated or left out from between them.

      VOCAL    spectral, 43 ms window: in step with the voice's pulses, the formants stay in place
      MELODY   spectral, 100 ms window: the cleanest for chords, keys, pads and strings
      MODERN   spectral, 64 ms window: everything at once - whole beats and masters
      CLASSIC  spliced in the time domain, where the waveforms fit best
      BEATS    spectral in two layers: a 64 ms window below 254 Hz (808s), 43 ms above (drums)
      SAMPLER  spliced in fixed 40 ms cycles: the gritty stretch of the early samplers

    Off, nothing is delayed or touched. On, with the knob at 0, the output is the delayed input, bit
    for bit. The knob is followed in song time, so automation lands on the beat. */
class PitchShifter
{
public:
    enum Mode { vocal = 0, melody, modern, classic, beats, sampler, numModes };
    static constexpr float maxSemitones = 12.0f, maxCents = 100.0f; // of its two knobs; together they reach 13 semitones

    struct Settings
    {
        bool on = false;
        float semitones = 0.0f; // both knobs together, taken to a tenth of a cent
        int mode = modern;
        bool bypass = false; // the delay stays, the pitch doesn't
    };

    static const char* modeName (int mode)
    {
        static const char* const names[(size_t) numModes] = { "Vocal", "Melody", "Modern", "Classic", "Beats", "Sampler" };
        return names[(size_t) juce::jlimit (0, (int) numModes - 1, mode)];
    }

    /** The delay while it is on. */
    static int latencyFor (double fs) noexcept { return juce::roundToInt (0.12 * fs); }

    /** on: the plug-in starts with PITCH switched on (no fade then). */
    void prepare (double fs, bool on)
    {
        latency = latencyFor (fs);
        chunk = juce::jlimit (16, 512, juce::roundToInt (fs / 1500.0));
        fadeStep = (float) (1.0 / (0.02 * fs));
        fadeSamples = juce::roundToInt (0.02 * fs);
        input.prepare (fs);
        amounts.prepare (chunk, 2 * latency + 4 * chunk);
        for (auto* v : { &wetL, &wetR, &dryL, &dryR })
            v->assign ((size_t) chunk, 0.0f);

        auto spectral = [fs, this] (std::vector<pitch::SpectralSetup> layers)
        {
            auto e = std::make_unique<pitch::SpectralEngine>();
            e->prepare (fs, latency, layers);
            return e;
        };
        auto spliced = [fs, this] (pitch::SplicedSetup s)
        {
            auto e = std::make_unique<pitch::SplicedEngine>();
            e->prepare (fs, latency, s);
            return e;
        };
        engines[vocal]   = spectral ({ { 2.0 * 0.064 / 3.0, 0.0, 0.0, true } });
        engines[melody]  = spectral ({ { 0.100, 0.0, 0.0, false } });
        engines[modern]  = spectral ({ { 0.064, 0.0, 0.0, false } });
        // (the border lies half-way between the notes B3 and C4)
        engines[beats]   = spectral ({ { 0.064, 0.0, 254.2, false }, { 2.0 * 0.064 / 3.0, 254.2, 0.0, false } });
        engines[classic] = spliced ({ 0.050, 0.010, true });
        engines[sampler] = spliced ({ 0.040, 0.008, false });
        startOn = on;
        reset();
    }

    /** Forgets the past (the transport starts somewhere else). */
    void reset() noexcept
    {
        input.reset();
        amounts.reset();
        onMix = startOn ? 1.0f : 0.0f;
        pitched = modeMix = 0.0f;
        current = incoming = -1;
    }

    int getLatencySamples() const noexcept { return latency; }

    /** In place; right == nullptr: mono. referenceL / R, if given, get the input as it was, in step with
        the output (for the loudness match). */
    void process (float* left, float* right, int n, const Settings& s, float* referenceL = nullptr, float* referenceR = nullptr) noexcept
    {
        startOn = s.on; // (a reset in between keeps the switch where it is)
        constexpr float most = maxSemitones + 0.01f * maxCents;
        const int tenths = std::isfinite (s.semitones) ? juce::roundToInt (1000.0f * juce::jlimit (-most, most, s.semitones)) : 0;
        for (int start = 0; start < n; start += chunk)
        {
            const int m = juce::jmin (chunk, n - start);
            float* l = left + start;
            float* r = right != nullptr ? right + start : nullptr;
            const auto from = input.position();
            input.push (l, r, m);
            amounts.write (from, m, tenths);

            if (! s.on && onMix <= 0.0f) // off: the input, as it is
            {
                current = incoming = -1;
                pitched = 0.0f;
                if (referenceL != nullptr) std::copy_n (l, m, referenceL + start);
                if (referenceR != nullptr && r != nullptr) std::copy_n (r, m, referenceR + start);
                continue;
            }
            render (from - latency, m, s);

            const bool settled = s.on && onMix >= 1.0f;
            for (int i = 0; i < m; ++i)
            {
                float w = 1.0f;
                if (! settled)
                {
                    onMix = juce::jlimit (0.0f, 1.0f, onMix + (s.on ? fadeStep : -fadeStep));
                    w = smooth (onMix);
                }
                const auto k = (size_t) i;
                const float inL = l[i], inR = r != nullptr ? r[i] : inL;
                l[i] = settled ? wetL[k] : inL + w * (wetL[k] - inL);
                if (r != nullptr)
                    r[i] = settled ? wetR[k] : inR + w * (wetR[k] - inR);
                if (referenceL != nullptr)
                    referenceL[start + i] = settled ? dryL[k] : inL + w * (dryL[k] - inL);
                if (referenceR != nullptr && r != nullptr)
                    referenceR[start + i] = settled ? dryR[k] : inR + w * (dryR[k] - inR);
            }
        }
    }

    const pitch::Input& getInputForTesting() const noexcept { return input; }

private:
    static float smooth (float x) noexcept { return x * x * (3.0f - 2.0f * x); }

    /** Song times t to t + n into wetL / wetR, and the unshifted signal into dryL / dryR. */
    void render (int64_t t, int n, const Settings& s) noexcept
    {
        input.copy (0, t, n, dryL.data());
        input.copy (1, t, n, dryR.data());

        // ---- which engines run ----
        const int mode = juce::jlimit (0, (int) numModes - 1, s.mode);
        const auto now = input.position();
        const bool wanted = ! s.bypass && amounts.lastNonZero() >= t;
        if (current < 0 && wanted)
        {
            current = mode;
            readyAt = t + engine (mode).warmUp();
            engine (mode).start (readyAt);
        }
        else if (current >= 0 && ! wanted && pitched <= 0.0f)
        {
            current = incoming = -1;
        }
        if (current >= 0 && incoming < 0 && mode != current)
        {
            incoming = mode;
            incomingReadyAt = t + engine (mode).warmUp();
            engine (mode).start (incomingReadyAt);
            modeMix = 0.0f;
        }

        // ---- the pitched signal: up to 20 ms before the knob leaves 0, and 20 ms after it is back ----
        const bool atZero = s.bypass || amounts.isZero (t, juce::jmin (now, t + n + fadeSamples + chunk));
        const bool wantPitched = ! atZero && current >= 0 && t >= readyAt;
        if (current < 0)
        {
            std::copy_n (dryL.data(), n, wetL.data());
            std::copy_n (dryR.data(), n, wetR.data());
            return;
        }
        juce::FloatVectorOperations::clear (wetL.data(), n);
        juce::FloatVectorOperations::clear (wetR.data(), n);
        engine (current).advance (input, amounts);
        engine (current).add (input, amounts, t, n, wetL.data(), wetR.data());
        if (incoming >= 0)
        {
            // another algorithm: when its first grains are complete, over to it
            float l[512], r[512];
            juce::FloatVectorOperations::clear (l, n);
            juce::FloatVectorOperations::clear (r, n);
            engine (incoming).advance (input, amounts);
            engine (incoming).add (input, amounts, t, n, l, r);
            if (t >= incomingReadyAt)
                for (int i = 0; i < n; ++i)
                {
                    modeMix = juce::jmin (1.0f, modeMix + fadeStep);
                    const float w = smooth (modeMix);
                    wetL[(size_t) i] += w * (l[i] - wetL[(size_t) i]);
                    wetR[(size_t) i] += w * (r[i] - wetR[(size_t) i]);
                }
            if (modeMix >= 1.0f)
            {
                current = incoming;
                readyAt = incomingReadyAt;
                incoming = -1;
            }
        }
        if (t < 0 && wantPitched)
            pitched = 1.0f; // before the first sample there is nothing to fade
        if (wantPitched && pitched >= 1.0f)
            return;
        for (int i = 0; i < n; ++i)
        {
            pitched = juce::jlimit (0.0f, 1.0f, pitched + (wantPitched ? fadeStep : -fadeStep));
            const auto k = (size_t) i;
            if (pitched <= 0.0f) // exactly the input
            {
                wetL[k] = dryL[k];
                wetR[k] = dryR[k];
                continue;
            }
            const float w = smooth (pitched);
            wetL[k] = dryL[k] + w * (wetL[k] - dryL[k]);
            wetR[k] = dryR[k] + w * (wetR[k] - dryR[k]);
        }
    }

    pitch::Engine& engine (int mode) noexcept { return *engines[(size_t) mode]; }

    pitch::Input input;
    pitch::Amounts amounts;
    std::array<std::unique_ptr<pitch::Engine>, (size_t) numModes> engines;
    std::vector<float> wetL, wetR, dryL, dryR;
    int latency = 5760, chunk = 32, fadeSamples = 960;
    float fadeStep = 0.001f;
    bool startOn = false;

    float onMix = 0.0f;   // 0: off, 1: on (delayed)
    float pitched = 0.0f; // 0: the input itself, 1: the engine's output
    float modeMix = 0.0f; // to the incoming algorithm
    int current = -1, incoming = -1;
    int64_t readyAt = 0, incomingReadyAt = 0;
};
} // namespace ml
