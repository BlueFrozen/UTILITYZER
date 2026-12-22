#pragma once

#include <juce_dsp/juce_dsp.h>
#include "ButterworthFilter.h"
#include <array>
#include <atomic>
#include <memory>
#include <algorithm>
#include <vector>

namespace ml
{
/** Key and scale of the music, part 1: the measurement.

    A chromagram - how much of the tonal energy sits on each of the 12 pitch classes - built
    from the spectral peaks between 50 Hz and 4.5 kHz, plus a bass chromagram from the peaks
    between 28 and 200 Hz (the 808 / bass line usually says which note is home). The mono sum is low-passed and decimated
    to ~11-12 kHz, analysed with a Hann-windowed 8192-point FFT every 2048 samples (~0.18 s,
    1.4 Hz bins - fine enough to separate semitones down at 55 Hz), and every local maximum is
    placed exactly by parabolic interpolation. Its pitch relative to equal temperament gives two
    things: the tuning (the circular mean of where peaks sit between semitones, in cents - songs
    tuned to A = 432 Hz or slightly sharp still map to the right notes) and its pitch class.

    Each frame's chroma is normalised and averaged: over the whole song (since reset) and over
    the last ~6 seconds. Runs on the audio thread so whole songs are measured even with the
    window closed; KeyFinder turns the chroma into a key and a scale on the message thread. */
class KeyDetector
{
public:
    static constexpr int fftOrder = 13, fftSize = 1 << fftOrder, hop = fftSize / 4;

    void prepare (double hostRate)
    {
        decim = juce::jmax (1, (int) std::round (hostRate / 11025.0));
        rate = hostRate / decim;
        publishedRate.store (rate, std::memory_order_relaxed);
        aa.setup (hostRate, 0.42 * rate, 8);
        fft = std::make_unique<juce::dsp::FFT> (fftOrder);
        window.resize ((size_t) fftSize);
        for (int i = 0; i < fftSize; ++i)
            window[(size_t) i] = (float) (0.5 - 0.5 * std::cos (2.0 * juce::MathConstants<double>::pi * i / (fftSize - 1)));
        work.assign ((size_t) (2 * fftSize), 0.0f);
        ring.assign ((size_t) fftSize, 0.0f);
        shortDecay = std::exp (-((double) hop / rate) / 6.0);
        reset();
    }

    /** Message thread or audio thread (between blocks): forget everything. */
    void reset() noexcept
    {
        resetRequested.store (true);
    }

    /** Audio thread. right == nullptr for mono. */
    void process (const float* left, const float* right, int n) noexcept
    {
        if (fft == nullptr)
            return;
        if (resetRequested.exchange (false))
            clear();

        for (int i = 0; i < n; ++i)
        {
            const double x = right != nullptr ? 0.5 * ((double) left[i] + (double) right[i]) : (double) left[i];
            const double y = aa.processSample (0, x);
            if (++phase < decim)
                continue;
            phase = 0;
            ring[(size_t) writePos] = (float) y;
            writePos = (writePos + 1) & (fftSize - 1);
            filled = juce::jmin (fftSize, filled + 1);
            if (++sinceFrame >= hop && filled >= fftSize)
            {
                sinceFrame = 0;
                analyseFrame();
            }
        }
    }

    // ---- results (any thread) ----
    struct Snapshot
    {
        std::array<float, 12> wholeSong {}, recent {}; // C = 0 ... B = 11, each sums to 1 (or all 0)
        std::array<float, 12> bassWhole {}, bassRecent {};
        float tuningCents = 0.0f;                     // where the music sits relative to A = 440 Hz
        int frames = 0;                               // analysed (non-silent) frames since reset
        double seconds = 0.0;                         // their duration
    };

    Snapshot getSnapshot() const noexcept
    {
        Snapshot s;
        for (int k = 0; k < 12; ++k)
        {
            s.wholeSong[(size_t) k] = pubLong[(size_t) k].load (std::memory_order_relaxed);
            s.recent[(size_t) k] = pubShort[(size_t) k].load (std::memory_order_relaxed);
            s.bassWhole[(size_t) k] = pubBassLong[(size_t) k].load (std::memory_order_relaxed);
            s.bassRecent[(size_t) k] = pubBassShort[(size_t) k].load (std::memory_order_relaxed);
        }
        s.tuningCents = pubTuning.load (std::memory_order_relaxed);
        s.frames = pubFrames.load (std::memory_order_relaxed);
        s.seconds = s.frames * (double) hop / juce::jmax (1.0, publishedRate.load (std::memory_order_relaxed));
        return s;
    }

    double getAnalysisRate() const noexcept { return publishedRate.load (std::memory_order_relaxed); }

private:
    void clear() noexcept
    {
        aa.reset();
        std::fill (ring.begin(), ring.end(), 0.0f);
        writePos = filled = sinceFrame = phase = 0;
        longSum.fill (0.0);
        shortAcc.fill (0.0);
        bassLong.fill (0.0);
        bassShort.fill (0.0);
        tuneC = tuneS = 0.0;
        tuningSemis = 0.0;
        frames = 0;
        for (int k = 0; k < 12; ++k)
        {
            pubLong[(size_t) k].store (0.0f);
            pubShort[(size_t) k].store (0.0f);
            pubBassLong[(size_t) k].store (0.0f);
            pubBassShort[(size_t) k].store (0.0f);
        }
        pubTuning.store (0.0f);
        pubFrames.store (0);
    }

    static double frequencyWeight (double f) noexcept
    {
        // tonal content lives roughly 80 Hz - 2 kHz; fade in from 50 Hz, out towards 4.5 kHz
        return juce::jlimit (0.0, 1.0, (f - 50.0) / 30.0) * juce::jlimit (0.0, 1.0, (4500.0 - f) / 2500.0);
    }

    void analyseFrame() noexcept
    {
        double energy = 0.0;
        for (int i = 0; i < fftSize; ++i)
        {
            const float v = ring[(size_t) ((writePos + i) & (fftSize - 1))];
            energy += (double) v * v;
            work[(size_t) i] = v * window[(size_t) i];
        }
        std::fill (work.begin() + fftSize, work.end(), 0.0f);
        if (energy / fftSize < 1.0e-6) // below about -60 dBFS: silence, nothing to learn
            return;

        fft->performFrequencyOnlyForwardTransform (work.data(), true);
        const float* mag = work.data();
        const double binHz = rate / fftSize;
        const int k0 = juce::jmax (3, (int) (28.0 / binHz));
        const int k1 = juce::jmin (fftSize / 2 - 3, (int) (4500.0 / binHz));

        float strongest = 0.0f;
        for (int k = k0; k <= k1; ++k)
            strongest = juce::jmax (strongest, mag[k]);
        const float floor = strongest * 0.0178f; // peaks within 35 dB of the strongest one
        if (strongest <= 0.0f)
            return;

        // 1) every spectral peak, placed exactly (parabola through the log magnitudes)
        int numPeaks = 0;
        for (int k = k0; k <= k1 && numPeaks < maxPeaks; ++k)
        {
            const float m = mag[k];
            if (m < floor || m <= mag[k - 1] || m < mag[k + 1] || m <= mag[k - 2] || m < mag[k + 2])
                continue;
            const double a = std::log (mag[k - 1] + 1.0e-12), b = std::log (m + 1.0e-12), c = std::log (mag[k + 1] + 1.0e-12);
            const double den = a - 2.0 * b + c;
            const double delta = den < 0.0 ? juce::jlimit (-0.5, 0.5, 0.5 * (a - c) / den) : 0.0;
            peaks[(size_t) numPeaks++] = { (k + delta) * binHz, (double) m, 1.0 };
        }

        // 2) harmonic sieve: the 3rd, 5th and 7th harmonics of a note land on other pitch classes
        //    (a fifth, a major third, a flat seventh above). A peak that sits on such a harmonic of
        //    a lower peak and is no louder than a harmonic would be (natural tones fall off about
        //    1/h) mostly belongs to that note, so it counts much less; a real note played there
        //    is louder than that and keeps its weight. The peaks are in ascending frequency, so a
        //    binary search finds the candidate fundamental.
        const auto* first = peaks.data();
        const auto* last = peaks.data() + numPeaks;
        for (int i = 0; i < numPeaks; ++i)
            for (int h : { 3, 5, 7 })
            {
                const double target = peaks[(size_t) i].f / h;
                const double harmonicLevel = h == 3 ? 0.45 : h == 5 ? 0.30 : 0.22; // vs the fundamental
                const auto* j = std::lower_bound (first, last, target * 0.975, [] (const Peak& pk, double f) { return pk.f < f; });
                for (; j < last && j->f <= target * 1.025; ++j)
                    if (peaks[(size_t) i].m <= harmonicLevel * j->m)
                    {
                        peaks[(size_t) i].keep *= 0.08;
                        break;
                    }
            }

        // 3) pitch classes and tuning
        std::array<double, 12> frame {}, bass {};
        double frameSum = 0.0, bassSum = 0.0;
        for (int i = 0; i < numPeaks; ++i)
        {
            const double f = peaks[(size_t) i].f;
            const double amp = std::pow (peaks[(size_t) i].m, 0.7); // mildly compressed: loud notes count more, not overwhelmingly
            const double w = amp * frequencyWeight (f);
            const double wb = f < 200.0 ? amp * juce::jlimit (0.0, 1.0, (200.0 - f) / 60.0) : 0.0;
            if (w <= 0.0 && wb <= 0.0)
                continue;

            const double pitch = 69.0 + 12.0 * std::log2 (f / 440.0);
            const double dev = pitch - std::round (pitch); // vs equal temperament at A = 440
            tuneC += w * std::cos (juce::MathConstants<double>::twoPi * dev);
            tuneS += w * std::sin (juce::MathConstants<double>::twoPi * dev);

            const double p = pitch - tuningSemis;
            const double nearest = std::round (p);
            const double d = p - nearest;
            const double member = std::cos (juce::MathConstants<double>::pi * d); // 1 on the note, 0 halfway
            const int pc = (((int) nearest % 12) + 12) % 12;
            const double keep = peaks[(size_t) i].keep;
            frame[(size_t) pc] += keep * w * member * member;
            frameSum += keep * w * member * member;
            bass[(size_t) pc] += keep * wb * member * member;
            bassSum += keep * wb * member * member;
        }
        if (frameSum <= 0.0)
            return;

        ++frames;
        if (frames >= 8) // a few frames before the tuning estimate steers the note mapping
            tuningSemis = std::atan2 (tuneS, tuneC) / juce::MathConstants<double>::twoPi;

        double longTotal = 0.0, shortTotal = 0.0, bassLongTotal = 0.0, bassShortTotal = 0.0;
        for (int k = 0; k < 12; ++k)
        {
            const double v = frame[(size_t) k] / frameSum;
            longSum[(size_t) k] += v;
            shortAcc[(size_t) k] = shortAcc[(size_t) k] * shortDecay + v * (1.0 - shortDecay);
            longTotal += longSum[(size_t) k];
            shortTotal += shortAcc[(size_t) k];
            const double vb = bassSum > 0.0 ? bass[(size_t) k] / bassSum : 0.0;
            if (bassSum > 0.0)
            {
                bassLong[(size_t) k] += vb;
                bassShort[(size_t) k] = bassShort[(size_t) k] * shortDecay + vb * (1.0 - shortDecay);
            }
            bassLongTotal += bassLong[(size_t) k];
            bassShortTotal += bassShort[(size_t) k];
        }
        for (int k = 0; k < 12; ++k)
        {
            pubLong[(size_t) k].store ((float) (longSum[(size_t) k] / juce::jmax (1.0e-12, longTotal)), std::memory_order_relaxed);
            pubShort[(size_t) k].store ((float) (shortAcc[(size_t) k] / juce::jmax (1.0e-12, shortTotal)), std::memory_order_relaxed);
            pubBassLong[(size_t) k].store ((float) (bassLong[(size_t) k] / juce::jmax (1.0e-12, bassLongTotal)), std::memory_order_relaxed);
            pubBassShort[(size_t) k].store ((float) (bassShort[(size_t) k] / juce::jmax (1.0e-12, bassShortTotal)), std::memory_order_relaxed);
        }
        pubTuning.store ((float) (tuningSemis * 100.0), std::memory_order_relaxed);
        pubFrames.store (frames, std::memory_order_relaxed);
    }

    struct Peak { double f, m, keep; };
    static constexpr int maxPeaks = 512;
    std::array<Peak, maxPeaks> peaks {};

    ButterworthLowpass<1> aa;
    std::unique_ptr<juce::dsp::FFT> fft;
    std::vector<float> window, work, ring;
    double rate = 12000.0, shortDecay = 0.97;
    std::atomic<double> publishedRate { 12000.0 }; // for the window (prepare() runs on the host's thread)
    int decim = 4, phase = 0, writePos = 0, filled = 0, sinceFrame = 0, frames = 0;
    std::array<double, 12> longSum {}, shortAcc {}, bassLong {}, bassShort {};
    double tuneC = 0.0, tuneS = 0.0, tuningSemis = 0.0;

    std::atomic<bool> resetRequested { true };
    std::array<std::atomic<float>, 12> pubLong {}, pubShort {}, pubBassLong {}, pubBassShort {};
    std::atomic<float> pubTuning { 0.0f };
    std::atomic<int> pubFrames { 0 };
};

//==============================================================================
/** Key and scale of the music, part 2: the decision (pure functions, any thread).

    Key: the chroma is compared (Pearson correlation) with the 24 rotations of two published
    sets of key profiles - Krumhansl & Kessler's probe-tone ratings and Temperley's corpus-derived
    profiles - and the two correlations are averaged. Relative keys share all their notes (A minor
    and C major), so the bass decides between them: each candidate gains in proportion to how
    much of the bass sits on its tonic. The best of the 24 is the key; the runner-up is shown when
    it comes close.

    Scale: with the key's tonic fixed, each scale in the table (with a third that agrees with the
    key) is scored on the notes that are actually present (see scaleScore) - natural minor,
    harmonic minor, Dorian, Phrygian, pentatonic... */
struct KeyFinder
{
    struct Scale
    {
        const char* name;
        std::array<bool, 12> notes;
        bool minorThird;
        const char* letters; // letter step of each note from the tonic's letter: "0123456" = one letter per degree
    };

    static const std::vector<Scale>& scales()
    {
        auto make = [] (const char* name, std::initializer_list<int> steps, const char* letters = "0123456")
        {
            Scale s { name, {}, false, letters };
            for (int st : steps)
                s.notes[(size_t) st] = true;
            s.minorThird = s.notes[3] && ! s.notes[4];
            return s;
        };
        static const std::vector<Scale> table {
            make ("Major", { 0, 2, 4, 5, 7, 9, 11 }),
            make ("Natural minor", { 0, 2, 3, 5, 7, 8, 10 }),
            make ("Harmonic minor", { 0, 2, 3, 5, 7, 8, 11 }),
            make ("Melodic minor", { 0, 2, 3, 5, 7, 9, 11 }),
            make ("Dorian", { 0, 2, 3, 5, 7, 9, 10 }),
            make ("Phrygian", { 0, 1, 3, 5, 7, 8, 10 }),
            make ("Phrygian dominant", { 0, 1, 4, 5, 7, 8, 10 }),
            make ("Lydian", { 0, 2, 4, 6, 7, 9, 11 }),
            make ("Mixolydian", { 0, 2, 4, 5, 7, 9, 10 }),
            make ("Minor pentatonic", { 0, 3, 5, 7, 10 }, "02346"),   // 1 b3 4 5 b7
            make ("Major pentatonic", { 0, 2, 4, 7, 9 }, "01245"),    // 1 2 3 5 6
            make ("Blues", { 0, 3, 5, 6, 7, 10 }, "023446"),          // 1 b3 4 b5 5 b7
        };
        return table;
    }

    struct Result
    {
        bool valid = false;
        int tonic = 0;           // pitch class, C = 0
        bool minor = false;
        float score = 0.0f;      // key correlation, -1..1
        int altTonic = 0;
        bool altMinor = false;
        float altScore = 0.0f;
        int scale = 0;           // index into scales()
        float scaleFit = 0.0f;
        int altScale = -1;
        float altScaleFit = 0.0f;
        bool useFlats = false;
    };

    static float pearson (const std::array<float, 12>& x, const float* y, int rotate) noexcept
    {
        double mx = 0.0, my = 0.0;
        for (int i = 0; i < 12; ++i)
        {
            mx += x[(size_t) i];
            my += y[i];
        }
        mx /= 12.0;
        my /= 12.0;
        double sxy = 0.0, sxx = 0.0, syy = 0.0;
        for (int i = 0; i < 12; ++i)
        {
            const double a = x[(size_t) ((i + rotate) % 12)] - mx, b = y[i] - my;
            sxy += a * b;
            sxx += a * a;
            syy += b * b;
        }
        return (float) (sxy / std::sqrt (juce::jmax (1.0e-20, sxx * syy)));
    }

    /** Key profile correlation of a chroma with tonic t (major or minor). */
    static float keyScore (const std::array<float, 12>& chroma, int t, bool minor) noexcept
    {
        static constexpr float kkMajor[12] = { 6.35f, 2.23f, 3.48f, 2.33f, 4.38f, 4.09f, 2.52f, 5.19f, 2.39f, 3.66f, 2.29f, 2.88f };
        static constexpr float kkMinor[12] = { 6.33f, 2.68f, 3.52f, 5.38f, 2.60f, 3.53f, 2.54f, 4.75f, 3.98f, 2.69f, 3.34f, 3.17f };
        static constexpr float tMajor[12] = { 5.0f, 2.0f, 3.5f, 2.0f, 4.5f, 4.0f, 2.0f, 4.5f, 2.0f, 3.5f, 1.5f, 4.0f };
        static constexpr float tMinor[12] = { 5.0f, 2.0f, 3.5f, 4.5f, 2.0f, 4.0f, 2.0f, 4.5f, 3.5f, 2.0f, 1.5f, 4.0f };
        return 0.5f * (pearson (chroma, minor ? kkMinor : kkMajor, t) + pearson (chroma, minor ? tMinor : tMajor, t));
    }

    /** How well a scale explains the notes that are actually there. A pitch class counts as
        present once it clearly rises above the chroma's own floor (the 3rd-quietest pitch class:
        leakage, transients and stray harmonics put some energy everywhere) and fully from 12 %
        of the strongest one above that. A scale earns its present notes, pays 1.5 for every
        present note it lacks and 0.6 for each of its own notes that is missing - so a
        pentatonic wins only when the two notes it leaves out are really absent. */
    static float scaleScore (const std::array<float, 12>& chroma, int tonic, const Scale& s) noexcept
    {
        std::array<float, 12> sorted = chroma;
        std::sort (sorted.begin(), sorted.end());
        const float cmax = sorted[11], floorLevel = sorted[2];
        if (cmax <= 0.0f)
            return -100.0f;
        const float start = 2.0f * floorLevel + 0.02f * cmax, span = 0.12f * cmax;

        float score = 0.0f;
        float tpl[12];
        for (int i = 0; i < 12; ++i)
        {
            const float presence = juce::jlimit (0.0f, 1.0f, (chroma[(size_t) ((tonic + i) % 12)] - start) / span);
            const bool in = s.notes[(size_t) i];
            score += in ? presence - 0.6f * (1.0f - presence) : -1.5f * presence;
            tpl[i] = in ? 1.0f : 0.0f;
        }
        tpl[0] = 1.6f;
        if (s.notes[7])
            tpl[7] = 1.3f;
        if (s.notes[3] != s.notes[4])
            tpl[s.notes[3] ? 3 : 4] = 1.2f;
        return score + 0.3f * pearson (chroma, tpl, tonic); // the energy profile breaks near-ties
    }

    /** Share of the tonal energy that falls on a scale's notes (0..1). */
    static float scaleCoverage (const std::array<float, 12>& chroma, int tonic, int scaleIndex) noexcept
    {
        const auto& sc = scales()[(size_t) juce::jlimit (0, (int) scales().size() - 1, scaleIndex)];
        float in = 0.0f, total = 0.0f;
        for (int i = 0; i < 12; ++i)
        {
            const float v = chroma[(size_t) ((tonic + i) % 12)];
            total += v;
            if (sc.notes[(size_t) i])
                in += v;
        }
        return total > 0.0f ? in / total : 0.0f;
    }

    /** How much the bass's share on a candidate tonic adds to that key's score. */
    static constexpr float bassWeight = 0.4f;

    static Result analyse (const std::array<float, 12>& chroma, const std::array<float, 12>& bass = {}) noexcept
    {
        Result r;
        float total = 0.0f;
        for (float v : chroma)
            total += v;
        if (total <= 0.0f)
            return r;

        float best = -2.0f, second = -2.0f;
        int bestK = 0, secondK = 0;
        float bassTotal = 0.0f;
        for (float v : bass)
            bassTotal += v;
        for (int k = 0; k < 24; ++k)
        {
            float s = keyScore (chroma, k % 12, k >= 12);
            if (bassTotal > 0.0f)
                s += bassWeight * (bass[(size_t) (k % 12)] / bassTotal - 1.0f / 12.0f);
            if (s > best)
            {
                second = best;
                secondK = bestK;
                best = s;
                bestK = k;
            }
            else if (s > second)
            {
                second = s;
                secondK = k;
            }
        }
        r.valid = true;
        r.tonic = bestK % 12;
        r.minor = bestK >= 12;
        r.score = best;
        r.altTonic = secondK % 12;
        r.altMinor = secondK >= 12;
        r.altScore = second;

        // the scale around the tonic: scales whose third agrees with the key
        float bestFit = -2.0f, secondFit = -2.0f;
        int bestIdx = -1, secondIdx = -1;
        const auto& table = scales();
        for (int i = 0; i < (int) table.size(); ++i)
        {
            const auto& sc = table[(size_t) i];
            const bool hasThird = sc.notes[3] || sc.notes[4];
            if (hasThird && sc.minorThird != r.minor)
                continue;
            const float fit = scaleScore (chroma, r.tonic, sc);
            if (fit > bestFit)
            {
                secondFit = bestFit;
                secondIdx = bestIdx;
                bestFit = fit;
                bestIdx = i;
            }
            else if (fit > secondFit)
            {
                secondFit = fit;
                secondIdx = i;
            }
        }
        r.scale = juce::jmax (0, bestIdx);
        r.scaleFit = bestFit;
        r.altScale = secondIdx;
        r.altScaleFit = secondFit;
        r.useFlats = prefersFlats (r.tonic, r.minor);
        return r;
    }

    /** Conventional spelling: the key signature with fewer accidentals (F major, Bb, Eb... use flats). */
    static bool prefersFlats (int tonic, bool minor) noexcept
    {
        // major keys written with flats: F Bb Eb Ab Db (Gb vs F#: sharps); minor: D G C F Bb Eb
        static constexpr bool majorFlats[12] = { false, true, false, true, false, true, false, false, true, false, true, false };
        static constexpr bool minorFlats[12] = { true, false, true, true, false, true, false, true, false, false, true, false };
        return minor ? minorFlats[tonic % 12] : majorFlats[tonic % 12];
    }

    static juce::String noteName (int pc, bool flats)
    {
        static const char* sharps[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        static const char* flatNames[12] = { "C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B" };
        const int i = ((pc % 12) + 12) % 12;
        return flats ? flatNames[i] : sharps[i]; // (not "(flats ? a : b)[i]": GCC 13 with -fsanitize=undefined gets that wrong)
    }

    static juce::String keyName (int tonic, bool minor)
    {
        return noteName (tonic, prefersFlats (tonic, minor)) + (minor ? " minor" : " major");
    }

    /** Names of all 12 pitch classes for a scale: its own notes spelled as written music does (one
        letter per degree, so A Phrygian is A Bb C D E F G and A harmonic minor ends on G#), the other
        notes by the key's sharps or flats. Index = pitch class (0 = C). */
    static std::array<juce::String, 12> spelling (int tonic, int scaleIndex, bool flats)
    {
        static constexpr char letterNames[] = "CDEFGAB";
        static constexpr int naturalPc[7] = { 0, 2, 4, 5, 7, 9, 11 };
        std::array<juce::String, 12> names;
        for (int pc = 0; pc < 12; ++pc)
            names[(size_t) pc] = noteName (pc, flats);

        tonic = ((tonic % 12) + 12) % 12;
        const auto& sc = scales()[(size_t) juce::jlimit (0, (int) scales().size() - 1, scaleIndex)];
        const int tonicLetter = juce::jmax (0, juce::String (letterNames).indexOfChar (noteName (tonic, flats)[0]));
        int degree = 0;
        for (int i = 0; i < 12; ++i)
        {
            if (! sc.notes[(size_t) i])
                continue;
            const char step = sc.letters[degree] != 0 ? sc.letters[degree] : '0';
            ++degree;
            const int letter = (tonicLetter + (step - '0')) % 7;
            const int pc = (tonic + i) % 12;
            int diff = ((pc - naturalPc[letter]) % 12 + 12) % 12;
            if (diff > 6)
                diff -= 12;
            if (std::abs (diff) > 2)
                continue; // not writable on this letter: keep the plain name
            juce::String name = juce::String::charToString ((juce::juce_wchar) letterNames[letter]);
            for (int k = 0; k < std::abs (diff); ++k)
                name << (diff > 0 ? "#" : "b");
            names[(size_t) pc] = name;
        }
        return names;
    }

    /** The notes of a scale from its tonic, spelled for the key. */
    static juce::StringArray scaleNotes (int tonic, int scaleIndex, bool flats)
    {
        juce::StringArray out;
        const auto& sc = scales()[(size_t) juce::jlimit (0, (int) scales().size() - 1, scaleIndex)];
        const auto names = spelling (tonic, scaleIndex, flats);
        for (int i = 0; i < 12; ++i)
            if (sc.notes[(size_t) i])
                out.add (names[(size_t) ((tonic + i) % 12 + 12) % 12]);
        return out;
    }
};
} // namespace ml
