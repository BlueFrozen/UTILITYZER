#pragma once

// What the pitch shifter promises. Included by DspTests.cpp, whose check() and near() it uses.
#include "dsp/PitchShifter.h"
#include "dsp/NumberText.h"
#include <random>

namespace pitchtests
{
using Shifter = ml::PitchShifter;
using Samples = std::vector<float>;

struct Render
{
    double fs = 48000.0;
    int mode = Shifter::modern;
    std::function<float (int64_t)> semitones = [] (int64_t) { return 3.0f; }; // by input position
    int block = 512;          // 0: random sizes
    bool on = true;
    std::function<void (int64_t, Shifter::Settings&)> also; // changes settings before a block
};

/** Runs a signal through a fresh shifter. The result starts with the shifter's delay. */
static Samples render (const Render& how, Samples left, Samples* right = nullptr)
{
    auto shifter = std::make_unique<Shifter>();
    shifter->prepare (how.fs, how.on);
    std::mt19937 random (11);
    juce::ScopedNoDenormals noDenormals;
    for (size_t pos = 0; pos < left.size();)
    {
        const int n = (int) std::min (left.size() - pos, (size_t) (how.block > 0 ? how.block : 1 + (int) (random() % 700)));
        Shifter::Settings s;
        s.on = how.on;
        s.mode = how.mode;
        s.semitones = how.semitones ((int64_t) pos);
        if (how.also)
            how.also ((int64_t) pos, s);
        shifter->process (left.data() + pos, right != nullptr ? right->data() + pos : nullptr, n, s);
        pos += (size_t) n;
    }
    return left;
}

static Samples sine (double fs, double seconds, double hz, double level = 0.25, double phase = 0.0)
{
    Samples x ((size_t) (fs * seconds));
    for (size_t i = 0; i < x.size(); ++i)
        x[i] = (float) (level * std::sin (2.0 * ml::pi * hz * (double) i / fs + phase));
    return x;
}

struct Tone { double hz = 0.0, level = 0.0, phase = 0.0; };

/** The strongest tone near hz in n samples from 'at' on: exact frequency (from how far its phase moves), level and phase. */
static Tone findTone (const Samples& x, size_t at, int n, double hz, double fs)
{
    auto measure = [&x, n, fs] (size_t from, double f)
    {
        std::complex<double> sum;
        double weight = 0.0;
        for (int i = 0; i < n; ++i)
        {
            const double w = 0.5 - 0.5 * std::cos (2.0 * ml::pi * (i + 0.5) / n);
            sum += w * (double) x[from + (size_t) i] * std::polar (1.0, -2.0 * ml::pi * f * i / fs);
            weight += w;
        }
        return 2.0 * sum / weight;
    };
    const int step = juce::jmax (8, (int) (0.4 * fs / juce::jmax (40.0, hz)));
    Tone t;
    t.hz = hz;
    for (int pass = 0; pass < 3; ++pass)
    {
        const auto a = measure (at, t.hz), b = measure (at + (size_t) step, t.hz);
        double turn = std::arg (b / a) - 2.0 * ml::pi * t.hz * step / fs;
        turn -= 2.0 * ml::pi * std::round (turn / (2.0 * ml::pi));
        t.hz += turn * fs / (2.0 * ml::pi * step);
        t.level = std::abs (a);
        t.phase = std::arg (a);
    }
    return t;
}

static double cents (double a, double b) { return 1200.0 * std::log2 (a / b); }
static double decibels (double x)        { return 20.0 * std::log10 (juce::jmax (1.0e-12, x)); }

/** The largest jump a click would make: the second difference, where a steady tone has next to none. */
static double roughness (const Samples& x, size_t from, size_t to)
{
    double worst = 0.0;
    for (size_t i = from + 2; i < to; ++i)
        worst = juce::jmax (worst, (double) std::abs (x[i] - 2.0f * x[i - 1] + x[i - 2]));
    return worst;
}

static void transform()
{
    std::mt19937 random (3);
    std::uniform_real_distribution<float> uniform (-1.0f, 1.0f);
    double worst = 0.0, worstBack = 0.0;
    for (int n : { 8, 16, 64, 512, 2048 })
    {
        ml::RealFft fft;
        fft.prepare (n);
        Samples x ((size_t) n), y ((size_t) n), re ((size_t) n / 2 + 1), im ((size_t) n / 2 + 1);
        for (auto& v : x)
            v = uniform (random);
        fft.forward (x.data(), re.data(), im.data());
        for (int k = 0; k <= n / 2; k += juce::jmax (1, n / 64))
        {
            std::complex<double> sum;
            for (int i = 0; i < n; ++i)
                sum += (double) x[(size_t) i] * std::polar (1.0, -2.0 * ml::pi * (double) ((int64_t) i * k % n) / n);
            worst = juce::jmax (worst, std::abs (sum - std::complex<double> (re[(size_t) k], im[(size_t) k])) / std::sqrt ((double) n));
        }
        fft.inverse (re.data(), im.data(), y.data());
        for (int i = 0; i < n; ++i)
            worstBack = juce::jmax (worstBack, (double) std::abs (x[(size_t) i] - y[(size_t) i]));
    }
    check (worst < 2.0e-6 && worstBack < 2.0e-6, "Transform: matches the definition, and back again (worst error)", juce::jmax (worst, worstBack), 0.0, 2.0e-6);
}

static void offAndZero()
{
    std::mt19937 random (5);
    std::uniform_real_distribution<float> uniform (-0.9f, 0.9f);
    for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        Samples x ((size_t) (0.5 * fs)), other;
        for (auto& v : x)
            v = uniform (random);
        other = x;
        std::reverse (other.begin(), other.end());

        Render off;
        off.fs = fs;
        off.on = false;
        off.block = 0;
        auto r = other;
        const auto l = render (off, x, &r);
        bool same = l == x && r == other;

        const auto delay = (size_t) Shifter::latencyFor (fs);
        for (int mode = 0; mode < Shifter::numModes; ++mode)
        {
            Render zero;
            zero.fs = fs;
            zero.block = 0;
            zero.mode = mode;
            zero.semitones = [] (int64_t) { return 0.0f; };
            auto zr = other;
            const auto zl = render (zero, x, &zr);
            same = same && std::equal (x.begin(), x.end() - (std::ptrdiff_t) delay, zl.begin() + (std::ptrdiff_t) delay)
                        && std::equal (other.begin(), other.end() - (std::ptrdiff_t) delay, zr.begin() + (std::ptrdiff_t) delay)
                        && std::all_of (zl.begin(), zl.begin() + (std::ptrdiff_t) delay, [] (float v) { return v == 0.0f; });
        }
        check (same && delay == (size_t) std::lround (0.12 * fs),
               ("Pitch off: untouched. On at 0: the input " + juce::String ((int) delay) + " samples later, bit for bit @ " + juce::String (fs / 1000.0, 1) + " kHz").toRawUTF8(),
               same ? 0.0 : 1.0, 0.0, 0.0);
    }
}

/** Steady tones come out at the right pitch and just as loud, all algorithms but the sampler (which chops). */
static void tones()
{
    constexpr double fs = 48000.0;
    for (int mode : { (int) Shifter::melody, (int) Shifter::modern, (int) Shifter::classic, (int) Shifter::beats, (int) Shifter::vocal })
    {
        double worstCents = 0.0, worstLevel = 0.0, quietest = 0.0, loudest = 0.0;
        for (float st : { -13.0f, -12.0f, -5.0f, -0.37f, 0.125f, 3.0f, 7.0f, 12.0f, 13.0f }) // (13: both knobs at the top)
            for (double hz : { 55.0, 110.0, 220.0, 246.94, 440.0, 1000.0, 5000.0 })
            {
                if (mode == Shifter::vocal && (hz < 80.0 || hz > 900.0))
                    continue; // not a voice
                Render r;
                r.mode = mode;
                r.semitones = [st] (int64_t) { return st; };
                const auto y = render (r, sine (fs, 1.3, hz));
                const double wanted = hz * std::pow (2.0, st / 12.0);
                const auto t = findTone (y, 24000, 28800, wanted, fs);
                worstCents = juce::jmax (worstCents, std::abs (cents (t.hz, wanted)));
                const double level = decibels (t.level / 0.25);
                worstLevel = juce::jmax (worstLevel, std::abs (level));
                quietest = juce::jmin (quietest, level);
                loudest = juce::jmax (loudest, level);
            }
        const auto name = juce::String ("Pitch ") + Shifter::modeName (mode);
        near ((name + ": tones from 55 Hz to 5 kHz at -13 to +13 st: the pitch (cents)").toRawUTF8(), worstCents, 0.0, 0.5);
        if (mode == Shifter::vocal) // it gives a tone the level the voice has there: never far off, though
            check (quietest > -11.0 && loudest < 1.0, (name + ": a lone tone neither vanishes nor jumps (dB)").toRawUTF8(), quietest, 0.0, 11.0);
        else
            near ((name + ": ... and their level (dB)").toRawUTF8(), worstLevel, 0.0, 0.15);
    }
}

/** How far a partial is from a frequency on average, in cents, by its phase from 25 ms to 25 ms. */
static double averageOffset (const Samples& x, size_t from, double hz, double fs)
{
    constexpr int size = 9600, step = 1200;
    double last = 0.0, sum = 0.0;
    int count = 0;
    for (size_t at = from; at + size <= x.size(); at += step)
    {
        std::complex<double> z;
        for (size_t i = 0; i < size; ++i)
            z += (0.5 - 0.5 * std::cos (2.0 * ml::pi * (double) i / size)) * (double) x[at + i]
                 * std::polar (1.0, -2.0 * ml::pi * std::fmod (hz * (double) (at + i) / fs, 1.0));
        const double phase = std::arg (z);
        if (at > from)
        {
            const double turn = phase - last;
            sum += turn - 2.0 * ml::pi * std::round (turn / (2.0 * ml::pi));
            ++count;
        }
        last = phase;
    }
    return cents (hz + sum / (2.0 * ml::pi * count) * fs / step, hz);
}

/** Several notes at once, moved by a few cents or more: every one of them lands where it belongs. */
static void together()
{
    constexpr double fs = 48000.0;
    const std::vector<std::vector<double>> chords { { 220.0, 277.18 }, { 220.0, 277.18, 329.63 }, { 440.0, 587.33 } };
    std::vector<Samples> played;
    for (const auto& notes : chords)
    {
        Samples x ((size_t) (2.2 * fs), 0.0f);
        for (double f0 : notes)
            for (int h = 1; h * f0 < 4000.0; ++h)
                for (size_t i = 0; i < x.size(); ++i)
                    x[i] += (float) (0.1 / h * std::sin (2.0 * ml::pi * std::fmod (h * f0 * (double) i / fs, 1.0) + 1.7 * h * h));
        played.push_back (std::move (x));
    }
    for (int mode : { (int) Shifter::vocal, (int) Shifter::melody, (int) Shifter::modern, (int) Shifter::classic, (int) Shifter::beats })
    {
        double worst = 0.0;
        for (size_t c = 0; c < chords.size(); ++c)
            for (float st : { 0.2f, 0.5f, -2.0f })
            {
                Render r;
                r.mode = mode;
                r.semitones = [st] (int64_t) { return st; };
                const auto y = render (r, played[c]);
                for (double f0 : chords[c])
                    worst = juce::jmax (worst, std::abs (averageOffset (y, 24000, f0 * std::pow (2.0, st / 12.0), fs)));
            }
        near ((juce::String ("Pitch ") + Shifter::modeName (mode) + ": two and three notes at once, +20 ct, +50 ct, -2 st: every one in tune (cents)").toRawUTF8(),
              worst, 0.0, 2.0);
    }
}

/** The knobs go in tenths of a cent: so does the pitch. */
static void precision()
{
    constexpr double fs = 48000.0;
    double worst = 0.0;
    for (int mode : { (int) Shifter::melody, (int) Shifter::modern, (int) Shifter::classic, (int) Shifter::beats })
        for (float st : { 0.001f, -0.002f, 0.017f, -0.318f, 4.499f })
        {
            Render r;
            r.mode = mode;
            r.semitones = [st] (int64_t) { return st; };
            const auto t = findTone (render (r, sine (fs, 2.3, 440.0)), 28800, 72000, 440.0 * std::pow (2.0, st / 12.0), fs);
            worst = juce::jmax (worst, std::abs (cents (t.hz, 440.0) - 100.0 * st));
        }
    near ("Pitch: a tenth of a cent is a tenth of a cent (cents off)", worst, 0.0, 0.04);
}

/** VOCAL: a sung vowel keeps its formants (what makes it that vowel, and that voice) and its loudness. */
static void voices()
{
    static constexpr double fs = 48000.0; // (static: MSVC wants to see it captured otherwise)
    // the level of a harmonic by its frequency: the formants of an "a", falling towards the highs
    auto formants = [] (double hz)
    {
        double sum = 0.0;
        for (auto [centre, width, level] : { std::array<double, 3> { 730.0, 90.0, 1.0 }, { 1090.0, 110.0, 0.7 }, { 2440.0, 170.0, 0.35 }, { 3400.0, 250.0, 0.2 } })
            sum += level / std::sqrt (1.0 + std::pow ((hz - centre) / width, 2.0));
        return 0.05 * sum / (1.0 + hz / 1500.0);
    };
    auto sing = [&formants] (double pitch)
    {
        Samples x ((size_t) (2.5 * fs));
        double phase = 0.0;
        for (size_t i = 0; i < x.size(); ++i)
        {
            const double f0 = pitch * std::pow (2.0, 0.3 / 12.0 * std::sin (2.0 * ml::pi * 5.0 * (double) i / fs)); // vibrato
            phase += 2.0 * ml::pi * f0 / fs;
            double sum = 0.0;
            for (int k = 1; k * f0 < 8000.0; ++k)
                sum += formants (k * f0) * std::sin (k * phase);
            x[i] = (float) sum;
        }
        return x;
    };
    // the level in bands of a third of an octave from 250 Hz to 4 kHz, and over everything
    static constexpr int size = 8192;
    auto bands = [] (const Samples& x, double& total)
    {
        ml::RealFft fft;
        fft.prepare (size);
        std::vector<double> power ((size_t) size / 2 + 1, 0.0);
        Samples part ((size_t) size), re (power.size()), im (power.size());
        for (size_t at = 24000; at + (size_t) size <= x.size(); at += (size_t) size / 2)
        {
            for (size_t i = 0; i < part.size(); ++i)
                part[i] = x[at + i] * (float) (0.5 - 0.5 * std::cos (2.0 * ml::pi * (double) i / size));
            fft.forward (part.data(), re.data(), im.data());
            for (size_t k = 0; k < power.size(); ++k)
                power[k] += (double) re[k] * re[k] + (double) im[k] * im[k];
        }
        std::vector<double> levels;
        for (double hz = 250.0; hz < 4000.0; hz *= std::pow (2.0, 1.0 / 3.0))
        {
            double sum = 1.0e-12;
            for (auto k = (size_t) (hz * size / fs); k < (size_t) (hz * std::pow (2.0, 1.0 / 3.0) * size / fs); ++k)
                sum += power[k];
            levels.push_back (10.0 * std::log10 (sum));
        }
        total = 0.0;
        for (auto p : power)
            total += p;
        total = 10.0 * std::log10 (total);
        return levels;
    };

    double worstShape = 0.0, worstLevel = 0.0, modern = 100.0;
    for (double pitch : { 110.0, 220.0 })
    {
        const auto x = sing (pitch);
        double before = 0.0;
        bands (x, before);
        for (float st : { -7.0f, -4.0f, 3.0f, 7.0f })
        {
            double ignored = 0.0;
            const auto ideal = bands (sing (pitch * std::pow (2.0, st / 12.0)), ignored); // somebody singing that note
            for (int mode : { (int) Shifter::vocal, (int) Shifter::modern })
            {
                Render r;
                r.mode = mode;
                r.semitones = [st] (int64_t) { return st; };
                double after = 0.0;
                const auto got = bands (render (r, x), after);
                double mean = 0.0, error = 0.0;
                for (size_t b = 0; b < got.size(); ++b)
                    mean += (got[b] - ideal[b]) / (double) got.size();
                for (size_t b = 0; b < got.size(); ++b)
                    error += std::pow (got[b] - ideal[b] - mean, 2.0) / (double) got.size();
                error = std::sqrt (error);
                const bool dense = pitch < 150.0; // (the harmonics of a high voice are too far apart to measure formants with)
                if (mode == Shifter::vocal)
                {
                    if (dense)
                        worstShape = juce::jmax (worstShape, error);
                    if (std::abs (after - before) > std::abs (worstLevel))
                        worstLevel = after - before;
                }
                else if (dense)
                {
                    modern = juce::jmin (modern, error);
                }
            }
        }
    }
    check (worstShape < 1.8 && worstShape < 0.7 * modern,
           ("Pitch Vocal: the formants stay (dB off in thirds of an octave; Modern, which moves them: " + juce::String (modern, 1) + " or more)").toRawUTF8(),
           worstShape, 0.0, 1.8);
    near ("Pitch Vocal: a voice stays as loud, -7 to +7 st (dB)", worstLevel, 0.0, 0.5);
}

/** Hits are found to the sample - also under a chord, and very quiet ones - and nothing else is one. */
static void hitFinder()
{
    for (double fs : { 44100.0, 48000.0, 96000.0 })
    {
        std::mt19937 random (17);
        std::uniform_real_distribution<float> uniform (-1.0f, 1.0f);
        ml::pitch::Input input;
        input.prepare (fs);
        auto x = sine (fs, 4.0, 220.0, 0.05), tremolo = sine (fs, 4.0, 5.0, 0.03);
        for (size_t i = 0; i < x.size(); ++i)
            x[i] += (0.05f + tremolo[i]) * std::sin (0.02f * (float) i); // moving, but no hit
        std::vector<int64_t> at;
        const float level[] = { 0.6f, 0.2f, 0.8f, 0.05f, 0.4f };
        for (double t = 0.2; t < 3.9; t += 0.0911)
        {
            at.push_back ((int64_t) (t * fs));
            for (size_t i = 0; i < (size_t) (0.02 * fs); ++i)
                x[(size_t) at.back() + i] += level[at.size() % 5] * (i == 0 ? 1.0f : uniform (random)) * (float) std::exp (-(double) i / (0.004 * fs));
        }
        int found = 0, extra = 0;
        int64_t worst = 0;
        size_t next = 0;
        for (size_t pos = 0; pos < x.size(); pos += 256)
        {
            input.push (x.data() + pos, nullptr, (int) std::min ((size_t) 256, x.size() - pos));
            for (int i = 0; i < input.getNumHitsForTesting(); ++i)
            {
                const auto h = input.getHitForTesting (i);
                if (next > 0 && h <= at[next - 1] + (int64_t) (0.03 * fs))
                    continue; // seen already
                if (next < at.size() && std::abs (h - at[next]) < (int64_t) (0.03 * fs))
                {
                    worst = juce::jmax (worst, std::abs (h - at[next]));
                    ++next;
                    ++found;
                }
                else if (h > (next > 0 ? at[next - 1] : 0) && (next == at.size() || h < at[next]))
                    ++extra;
            }
        }
        check (found == (int) at.size() && extra == 0 && worst <= 1,
               ("Pitch: finds all " + juce::String ((int) at.size()) + " hits under a moving chord, to the sample @ " + juce::String (fs / 1000.0, 1)
                + " kHz (samples off; " + juce::String (found) + " found, " + juce::String (extra) + " false)").toRawUTF8(), (double) worst, 0.0, 1.0);
    }
}

/** Noise bursts over a held chord: every one stays at its own moment, as loud and as sharp as it was. */
static void hits()
{
    constexpr double fs = 48000.0;
    std::mt19937 random (9);
    std::normal_distribution<float> noise (0.0f, 0.12f);
    auto x = sine (fs, 2.4, 220.0, 0.03);
    std::vector<size_t> at;
    for (double t = 0.31; t < 2.2; t += 0.137)
        at.push_back ((size_t) (t * fs));
    for (auto a : at)
        for (size_t i = 0; i < 2400; ++i)
            x[a + i] += noise (random) * (float) std::exp (-(double) i / 500.0);
    auto energy = [] (const Samples& s, size_t from, size_t to)
    {
        double e = 0.0;
        for (size_t i = from; i < to; ++i)
            e += (double) (s[i] - s[i - 1]) * (s[i] - s[i - 1]); // (without the chord)
        return e / (double) (to - from) + 1.0e-12;
    };
    const auto delay = (size_t) Shifter::latencyFor (fs);
    x.resize (x.size() + delay, 0.0f);
    for (int mode : { (int) Shifter::vocal, (int) Shifter::melody, (int) Shifter::modern, (int) Shifter::classic, (int) Shifter::beats })
    {
        double worstBefore = -200.0, worstLevel = 0.0, sumLevel = 0.0;
        int count = 0;
        for (float st : { -7.0f, -3.0f, 3.0f, 7.0f, 12.0f })
        {
            Render r;
            r.mode = mode;
            r.semitones = [st] (int64_t) { return st; };
            const auto y = render (r, x);
            for (auto a : at)
            {
                const auto h = a + delay;
                // the 3 ms from the hit on, against the 10 ms that end 1 ms before it
                const double hit = energy (y, h, h + 144), before = energy (y, h - 528, h - 48);
                worstBefore = juce::jmax (worstBefore, 10.0 * std::log10 (before / hit));
                // white noise at another speed fills a narrower band (slower) or loses what leaves it (faster)
                const double v = std::pow (2.0, st / 12.0);
                const double expected = energy (x, a, a + 144) * (v < 1.0 ? 1.0 - std::sin (ml::pi * v) / (ml::pi * v) : 1.0 / v);
                const double off = 10.0 * std::log10 (hit / expected);
                worstLevel = juce::jmax (worstLevel, std::abs (off));
                sumLevel += off;
                ++count;
            }
        }
        const auto name = juce::String ("Pitch ") + Shifter::modeName (mode);
        check (worstBefore < -18.0, (name + ": nothing of a hit is heard before it (dB, 14 hits x 5 pitches)").toRawUTF8(), worstBefore, -30.0, 12.0);
        if (mode != Shifter::vocal) // (its formants change the noise's colour)
            check (std::abs (sumLevel / count) < 1.5 && worstLevel < 6.0, // (3 ms of noise vary by some dB, and at a higher pitch it fades faster)
                   (name + ": hits stay as loud (mean of 70, dB)").toRawUTF8(), sumLevel / count, 0.0, 1.5);
    }
}

/** The result is the same however the host cuts the audio, and mono is stereo with two equal channels. */
static void blocksAndChannels()
{
    std::mt19937 random (21);
    std::normal_distribution<float> noise (0.0f, 0.1f);
    for (double fs : { 44100.0, 96000.0 })
    {
        auto x = sine (fs, 0.9, 196.0, 0.3);
        for (size_t i = 0; i < x.size(); ++i)
            x[i] += noise (random) * ((i % (size_t) (fs / 6.0)) < (size_t) (fs / 60.0) ? 1.0f : 0.05f);
        const auto delay = (size_t) Shifter::latencyFor (fs);
        for (int mode = 0; mode < Shifter::numModes; ++mode)
        {
            Render r;
            r.fs = fs;
            r.mode = mode;
            r.semitones = [] (int64_t) { return 4.0f; };
            auto right = x;
            const auto usual = render (r, x, &right);
            const auto mono = render (r, x);
            r.block = 1;
            const auto single = render (r, x);
            r.block = 0;
            const auto mixed = render (r, x);
            double worst = 0.0, sides = 0.0;
            for (size_t i = delay; i < x.size(); ++i)
            {
                worst = juce::jmax (worst, (double) std::abs (mono[i] - single[i]), (double) std::abs (mono[i] - mixed[i]));
                sides = juce::jmax (sides, (double) std::abs (usual[i] - right[i]), (double) std::abs (usual[i] - mono[i]));
            }
            check (worst < 1.0e-6 && sides < 1.0e-5,
                   ("Pitch " + juce::String (Shifter::modeName (mode)) + ": the same with blocks of 1, 512 and random sizes, mono = stereo @ "
                    + juce::String (fs / 1000.0, 1)).toRawUTF8(), juce::jmax (worst, sides), 0.0, 1.0e-6);
        }
    }
}

/** The stereo image stays: levels and phases between the channels are those of the input. */
static void stereoImage()
{
    constexpr double fs = 48000.0;
    for (int mode : { (int) Shifter::vocal, (int) Shifter::melody, (int) Shifter::modern, (int) Shifter::classic, (int) Shifter::beats })
    {
        Render r;
        r.mode = mode;
        r.semitones = [] (int64_t) { return -4.0f; };
        auto right = sine (fs, 1.2, 330.0, 0.1, 0.5 * ml::pi); // half as loud and a quarter turn ahead
        const auto left = render (r, sine (fs, 1.2, 330.0, 0.2), &right);
        const double wanted = 330.0 * std::pow (2.0, -4.0 / 12.0);
        const auto l = findTone (left, 24000, 24000, wanted, fs), rr = findTone (right, 24000, 24000, wanted, fs);
        double turn = (rr.phase - l.phase) * 180.0 / ml::pi;
        turn -= 360.0 * std::round (turn / 360.0);
        check (std::abs (decibels (rr.level / l.level) + 6.02) < 0.1 && std::abs (turn - 90.0) < 1.0,
               ("Pitch " + juce::String (Shifter::modeName (mode)) + ": right stays 6 dB below and 90 deg ahead of left (deg)").toRawUTF8(), turn, 90.0, 1.0);
    }
}

/** Nothing clicks: other algorithms, the knob, the switch and the bypass, all while a tone plays. */
static void noClicks()
{
    constexpr double fs = 48000.0;
    const auto x = sine (fs, 3.0, 300.0, 0.25);
    // the roughest a 300 Hz tone gets an octave up, plus a jump of -46 dB
    const double limit = 0.25 * std::pow (2.0 * ml::pi * 600.0 / fs, 2.0) * 1.3 + 0.005;
    struct Case { const char* what; std::function<void (int64_t, Shifter::Settings&)> also; bool on; };
    const Case cases[] = {
        { "Pitch: no click when the algorithm changes (every 100 ms, all of them)",
          [] (int64_t pos, Shifter::Settings& s) { s.semitones = 5.0f; s.mode = (int) (pos / 4800) % (int) Shifter::sampler; }, true },
        { "Pitch: no click when the knob jumps (0, +12, -12, +3 ...)",
          [] (int64_t pos, Shifter::Settings& s) { const float v[] = { 0.0f, 12.0f, -12.0f, 3.0f, 0.0f, -1.0f }; s.semitones = v[(pos / 9600) % 6]; }, true },
        { "Pitch: no click when the knob is turned slowly through 0",
          [] (int64_t pos, Shifter::Settings& s) { s.semitones = -2.0f + 4.0f * (float) pos / (3.0f * 48000.0f); }, true },
        { "Pitch: no click from the bypass",
          [] (int64_t pos, Shifter::Settings& s) { s.semitones = 4.0f; s.bypass = (pos / 14400) % 2 == 1; }, true },
        { "Pitch: no click when it is switched on and off",
          [] (int64_t pos, Shifter::Settings& s) { s.semitones = 4.0f; s.on = (pos / 14400) % 2 == 1; }, false },
    };
    for (const auto& c : cases)
    {
        double worst = 0.0;
        for (int mode : { (int) Shifter::modern, (int) Shifter::classic, (int) Shifter::vocal, (int) Shifter::beats, (int) Shifter::melody })
        {
            Render r;
            r.on = c.on;
            r.mode = mode;
            r.block = 0;
            r.also = c.also;
            worst = juce::jmax (worst, roughness (render (r, x), 12000, x.size()));
        }
        check (worst < limit, c.what, worst, 0.0, limit);
    }
}

/** The knob is followed in song time: a move of the automation is heard at the note it was drawn at. */
static void automation()
{
    constexpr double fs = 48000.0;
    const auto x = sine (fs, 2.0, 500.0, 0.25);
    const auto delay = (size_t) Shifter::latencyFor (fs);
    for (int mode : { (int) Shifter::modern, (int) Shifter::classic })
    {
        for (bool fromZero : { true, false })
        {
            Render r;
            r.mode = mode;
            r.block = 64;
            r.semitones = [fromZero] (int64_t pos) { return pos >= 48000 ? 12.0f : fromZero ? 0.0f : -12.0f; };
            const auto y = render (r, x);
            const double low = fromZero ? 500.0 : 250.0;
            // when does the octave above take over?
            double moved = -1.0;
            for (size_t t = 48000 - 4800; t < 48000 + 4800 && moved < 0.0; t += 48)
                if (findTone (y, t + delay - 480, 960, 1000.0, fs).level > findTone (y, t + delay - 480, 960, low, fs).level)
                    moved = ((double) t - 48000.0) / 48.0;
            check (std::abs (moved) < 14.0, (juce::String ("Pitch ") + Shifter::modeName (mode) + ": automation "
                                             + (fromZero ? "0 -> +12" : "-12 -> +12") + " is heard where it was drawn (ms off)").toRawUTF8(), moved, 0.0, 14.0);
        }
    }
}

static void robustness()
{
    // silence stays silence, whatever came before a reset
    bool silent = true, finite = true;
    double worst = 0.0;
    for (int mode = 0; mode < Shifter::numModes; ++mode)
    {
        auto shifter = std::make_unique<Shifter>();
        shifter->prepare (48000.0, true);
        std::mt19937 random (1);
        std::uniform_real_distribution<float> loud (-8.0f, 8.0f);
        Shifter::Settings s;
        s.on = true;
        s.mode = mode;
        s.semitones = 7.0f;
        Samples l (4096), r (4096);
        for (int k = 0; k < 12; ++k)
        {
            for (auto* v : { &l, &r })
                for (auto& y : *v)
                    y = loud (random);
            if (k == 6) s.semitones = std::numeric_limits<float>::quiet_NaN();
            if (k == 7) s.semitones = 1.0e9f;
            if (k == 8) s.mode = 99;
            if (k == 9) s.mode = -5;
            shifter->process (l.data(), r.data(), 4096, s);
            for (auto v : l)
            {
                finite = finite && std::isfinite (v);
                worst = juce::jmax (worst, (double) std::abs (v));
            }
        }
        s.mode = mode;
        s.semitones = 7.0f;
        shifter->reset();
        for (int k = 0; k < 6; ++k)
        {
            std::fill (l.begin(), l.end(), 0.0f);
            std::fill (r.begin(), r.end(), 0.0f);
            shifter->process (l.data(), r.data(), 4096, s);
            silent = silent && std::all_of (l.begin(), l.end(), [] (float v) { return std::abs (v) < 1.0e-9f; });
        }
    }
    check (finite && worst < 60.0, "Pitch: full-scale noise x 8, NaN and nonsense settings: finite output (peak)", worst, 20.0, 40.0);
    check (silent, "Pitch: after a reset, silence is silent - nothing of the song before", silent ? 0.0 : 1.0, 0.0, 0.0);

    // any sample rate a host may come up with
    bool fine = true;
    for (double fs : { 8000.0, 11025.0, 22050.0, 32000.0, 50000.0, 88200.0, 176400.0, 384000.0 })
        for (int mode = 0; mode < Shifter::numModes; ++mode)
        {
            Render r;
            r.fs = fs;
            r.mode = mode;
            r.semitones = [] (int64_t) { return -3.0f; };
            const auto y = render (r, sine (fs, 0.5, 440.0));
            const auto t = findTone (y, (size_t) (0.25 * fs), (int) (0.2 * fs), 440.0 * std::pow (2.0, -0.25), fs);
            // (the sampler chops the tone: only roughly there)
            if (! std::isfinite (t.level) || (mode != Shifter::sampler && (std::abs (cents (t.hz, 440.0 * std::pow (2.0, -0.25))) > 3.0 || std::abs (decibels (t.level / 0.25)) > 1.0)))
            {
                fine = false;
                std::printf ("      %s at %.0f Hz: %.2f Hz, %.2f dB\n", Shifter::modeName (mode), fs, t.hz, decibels (t.level / 0.25));
            }
        }
    check (fine, "Pitch: all algorithms at 8 to 384 kHz", fine ? 0.0 : 1.0, 0.0, 0.0);
}

/** The whole utility chain with the pitch in it. */
static void inTheChain()
{
    constexpr double fs = 48000.0;
    constexpr int block = 512;
    const auto delay = (size_t) Shifter::latencyFor (fs);
    auto run = [&] (std::function<void (int64_t, ml::UtilityChain::Settings&)> set, Samples l, Samples r)
    {
        auto chain = std::make_unique<ml::UtilityChain>();
        ml::UtilityChain::Settings s;
        set (0, s);
        chain->prepare (fs, block, s.pitch.on);
        for (size_t pos = 0; pos + block <= l.size(); pos += block)
        {
            set ((int64_t) pos, s);
            chain->process (l.data() + pos, r.data() + pos, block, s);
        }
        return std::make_pair (l, r);
    };
    std::mt19937 random (31);
    std::normal_distribution<float> noise (0.0f, 0.02f);
    auto l = sine (fs, 12.0, 70.0, 0.3), r = l;
    for (size_t i = 0; i < l.size(); ++i)
    {
        l[i] += noise (random);
        r[i] += noise (random);
    }

    // bypassed: the input, delayed by what the host was told, bit for bit
    {
        const auto out = run ([] (int64_t, ml::UtilityChain::Settings& s)
                              { s.pitch.on = true; s.pitch.semitones = 5.0f; s.inputGainDb = 6.0f; s.bypass = true; }, l, r);
        bool same = true;
        for (size_t i = 4800; i + block < l.size() - delay; ++i)
            same = same && out.first[i + delay] == l[i] && out.second[i + delay] == r[i];
        check (same, "Utility bypass with PITCH on: the input 120 ms later, bit for bit", same ? 0.0 : 1.0, 0.0, 0.0);
    }

    // unity gain takes the pitch into account: a bass an octave up is much louder to the ear
    {
        auto lufs = [&] (const std::pair<Samples, Samples>& x)
        {
            auto meter = std::make_unique<ml::LoudnessMeter>();
            meter->prepare (fs);
            for (size_t pos = (size_t) (8.0 * fs); pos + block <= x.first.size(); pos += block)
                meter->process (x.first.data() + pos, x.second.data() + pos, block);
            return (double) meter->getIntegrated();
        };
        auto with = [] (bool unity)
        {
            return [unity] (int64_t, ml::UtilityChain::Settings& s)
            {
                s.pitch.on = true;
                s.pitch.semitones = 12.0f;
                s.inputGainDb = 4.0f;
                s.gainDb = -4.0f;
                s.gainMatch = unity;
            };
        };
        const double in = lufs ({ l, r }), plain = lufs (run (with (false), l, r)), matched = lufs (run (with (true), l, r));
        check (plain - in > 1.0, "An octave up without unity gain: louder (LU)", plain - in, 2.5, 1.5);
        near ("... with unity gain: as loud as the input (LU)", matched - in, 0.0, 0.3);
    }
}

static void typedValues()
{
    struct Case { const char* typed; double semitones; };
    const Case cases[] = { { "3", 3.0 }, { "-5 st", -5.0 }, { "+2,5", 2.5 }, { "50 ct", 0.5 }, { "-30 cents", -0.3 }, { "1 oct", 12.0 },
                           { "\xe2\x88\x92" "7", -7.0 }, { "0.01", 0.01 } };
    int wrong = 0;
    for (const auto& c : cases)
        if (std::abs (ml::parseSemitones (juce::String::fromUTF8 (c.typed)).value_or (99.0) - c.semitones) > 1.0e-9)
        {
            ++wrong;
            std::printf ("      '%s' reads as %.3f\n", c.typed, ml::parseSemitones (juce::String::fromUTF8 (c.typed)).value_or (99.0));
        }
    if (ml::parseSemitones ("up").has_value())
        ++wrong;
    for (auto [v, t] : { std::pair<double, const char*> { 3.0, "+3" }, { 0.0, "0" }, { -2.5, "-2.50" }, { 0.0004, "0" }, { -12.0, "-12" }, { 0.07, "+0.07" }, { 3.201, "+3.201" } })
        if (ml::semitonesToText (v) != t)
        {
            ++wrong;
            std::printf ("      %.3f shows as '%s'\n", v, ml::semitonesToText (v).toRawUTF8());
        }
    for (auto [typed, value] : { std::pair<const char*, double> { "20", 20.0 }, { "-7,5 ct", -7.5 }, { "0.2 st", 20.0 }, { "+31.8 cents", 31.8 } })
        if (std::abs (ml::parseCents (typed).value_or (999.0) - value) > 1.0e-9)
        {
            ++wrong;
            std::printf ("      '%s' reads as %.3f cents\n", typed, ml::parseCents (typed).value_or (999.0));
        }
    for (auto [v, t] : { std::pair<double, const char*> { 20.0, "+20" }, { 0.0, "0" }, { -7.5, "-7.5" }, { 0.04, "0" }, { -100.0, "-100" } })
        if (ml::centsToText (v) != t)
        {
            ++wrong;
            std::printf ("      %.3f cents show as '%s'\n", v, ml::centsToText (v).toRawUTF8());
        }
    check (wrong == 0, "Pitch: typed semitones, cents and octaves, and how they are shown", wrong, 0, 0);
}

/** Not a test of speed (machines differ), but a word in the log when something gets out of hand. */
static void cost()
{
    std::printf ("      cost at 48 kHz in stereo, %% of one core:");
    double worst = 0.0;
    for (int mode = 0; mode < Shifter::numModes; ++mode)
    {
        Render r;
        r.mode = mode;
        r.block = 64;
        auto x = sine (48000.0, 4.0, 220.0), right = x;
        const auto start = juce::Time::getMillisecondCounterHiRes();
        render (r, x, &right);
        const double percent = (juce::Time::getMillisecondCounterHiRes() - start) / 40.0;
        worst = juce::jmax (worst, percent);
        std::printf (" %s %.1f", Shifter::modeName (mode), percent);
    }
    std::printf ("\n");
    check (worst < 100.0, "Pitch: runs in real time (% of one core, worst algorithm)", worst, 0.0, 100.0);
}

static void run()
{
    transform();
    offAndZero();
    tones();
    together();
    precision();
    voices();
    hitFinder();
    hits();
    blocksAndChannels();
    stereoImage();
    noClicks();
    automation();
    robustness();
    inTheChain();
    typedValues();
    cost();
}
} // namespace pitchtests
