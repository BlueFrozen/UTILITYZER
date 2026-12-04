#pragma once

#include "GenreTaxonomy.h"
#include "../dsp/LoudnessMeter.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

/** How hard the bass hits, measured two ways (bass = below 120 Hz, as everywhere in UTILITYZER):

      ENERGY   - the bass's share of the mix's raw, unweighted power: what moves the speaker cones,
                 drives limiters and eats headroom.
      LOUDNESS - the same share K-weighted like LUFS: what the ear and loudness meters perceive.
                 K-weighting discounts the deep sub (-5 dB around 40 Hz), so a sub-heavy song can carry
                 most of its energy in the bass while the bass is only a third of its loudness.

    Both are dB relative to the whole mix (0 dB = the bass is everything; -3 dB = half).
    Genres: loudness comes straight from each genre's "bass vs mix" target; energy is derived from
    the same profile's band balance through the K-weighting and the 120 Hz split filter (a spectral
    model), so the two axes stay consistent. Estimates, like every genre target. */
namespace coach
{
struct Hardness
{
    double energyDb = -200.0, loudnessDb = -200.0;
    bool valid() const noexcept { return energyDb > -150.0 && loudnessDb > -150.0; }
    static double share (double db) noexcept { return std::pow (10.0, juce::jlimit (-60.0, 0.0, db) / 10.0); }
};

struct GenreHardness
{
    const GenreEntry* entry = nullptr;
    Range energy, loudness;
    double energyMid = 0.0, loudnessMid = 0.0;
};

/** Energy share minus loudness share (dB) of a profile's modelled spectrum: how much more of the
    raw power than of the loudness sits below 120 Hz. */
inline double energyLoudnessGapDb (const GenreProfile& p)
{
    // per-octave energy (dB) relative to the 500 Hz - 2 kHz reference: the profile's band balance
    // below 500 Hz (centre of each range), a typical gentle roll-off above 2 kHz
    static constexpr int numBands = 11;
    static constexpr double edges[numBands + 1] = { 20, 30, 60, 120, 250, 500, 1000, 2000, 4000, 8000, 16000, 20000 };

    // the filters don't depend on the genre: integrate their squared magnitudes per band once
    // (48 steps per octave, 48 kHz): energy weight, K-weighted, bass split, K-weighted bass split
    struct BandWeights { double e = 0, k = 0, lp = 0, klp = 0; };
    static const auto weights = []
    {
        constexpr double fs = 48000.0;
        ml::BiquadCoeffs pre, rlb;
        ml::LoudnessMeter::designKWeighting (fs, pre, rlb);
        const auto lp1 = ml::BiquadCoeffs::lowpass (fs, 120.0, 0.54119610014619698);
        const auto lp2 = ml::BiquadCoeffs::lowpass (fs, 120.0, 1.3065629648763766);
        std::array<BandWeights, numBands> w {};
        constexpr int perOctave = 48;
        for (int b = 0; b < numBands; ++b)
        {
            const double octaves = std::log2 (edges[b + 1] / edges[b]);
            const int steps = juce::jmax (2, (int) std::lround (octaves * perOctave));
            const double width = octaves / steps;
            for (int s = 0; s < steps; ++s)
            {
                const double f = edges[b] * std::pow (edges[b + 1] / edges[b], (s + 0.5) / steps);
                const double k = pre.magnitudeAt (fs, f) * rlb.magnitudeAt (fs, f);
                const double lp = lp1.magnitudeAt (fs, f) * lp2.magnitudeAt (fs, f);
                w[(size_t) b].e += width;
                w[(size_t) b].k += width * k * k;
                w[(size_t) b].lp += width * lp * lp;
                w[(size_t) b].klp += width * k * k * lp * lp;
            }
        }
        return w;
    }();

    const double sub = 0.5 * (p.sub.lo + p.sub.hi), low = 0.5 * (p.lowBass.lo + p.lowBass.hi);
    const double up = 0.5 * (p.upperBass.lo + p.upperBass.hi), lm = 0.5 * (p.lowMid.lo + p.lowMid.hi);
    const double level[numBands] = { sub - 12.0, sub, low, up, lm, 0.0, 0.0, -3.0, -6.0, -10.0, -14.0 };

    double eMix = 0, eBass = 0, kMix = 0, kBass = 0;
    for (int b = 0; b < numBands; ++b)
    {
        const double power = std::pow (10.0, level[b] / 10.0); // per octave
        const auto& w = weights[(size_t) b];
        eMix += power * w.e;
        eBass += power * w.lp;
        kMix += power * w.k;
        kBass += power * w.klp;
    }
    return 10.0 * std::log10 (eBass / eMix) - 10.0 * std::log10 (kBass / kMix);
}

inline GenreHardness hardnessOf (const GenreProfile& p, const GenreEntry* entry = nullptr)
{
    GenreHardness h;
    h.entry = entry;
    h.loudness = p.bass.bassToMix;
    const double gap = energyLoudnessGapDb (p);
    h.energy = { juce::jmin (-0.1, p.bass.bassToMix.lo + gap), juce::jmin (-0.05, p.bass.bassToMix.hi + gap) };
    if (p.bass.rmsVsMix.isSet()) // a profile with measured energy (captured songs) wins over the model
        h.energy = p.bass.rmsVsMix;
    h.loudnessMid = 0.5 * (h.loudness.lo + h.loudness.hi);
    h.energyMid = 0.5 * (h.energy.lo + h.energy.hi);
    return h;
}

/** Every genre of the library on both axes (cached). */
inline const std::vector<GenreHardness>& genreHardnessTable()
{
    static const std::vector<GenreHardness> table = []
    {
        std::vector<GenreHardness> t;
        for (auto& e : GenreLibrary::get().entries())
            t.push_back (hardnessOf (e.profile, &e));
        return t;
    }();
    return table;
}

/** The archetype centres, for labelled ticks on the scales (cached). */
inline const std::vector<std::pair<juce::String, GenreHardness>>& archetypeHardness()
{
    static const std::vector<std::pair<juce::String, GenreHardness>> table = []
    {
        std::vector<std::pair<juce::String, GenreHardness>> t;
        for (auto& id : archetypeIds())
            if (auto* p = archetypeProfile (id))
                t.push_back ({ id, hardnessOf (*p) });
        return t;
    }();
    return table;
}

struct HardnessRank
{
    double energyPercentile = 0.0, loudnessPercentile = 0.0; // share of genres softer than you, 0..100
    std::vector<const GenreHardness*> nearest;               // closest genres on both axes
};

inline HardnessRank rank (const Hardness& h, int nearestCount = 3)
{
    HardnessRank r;
    const auto& t = genreHardnessTable();
    if (t.empty() || ! h.valid())
        return r;
    int softerE = 0, softerL = 0;
    std::vector<std::pair<double, const GenreHardness*>> dist;
    for (auto& g : t)
    {
        softerE += g.energyMid < h.energyDb ? 1 : 0;
        softerL += g.loudnessMid < h.loudnessDb ? 1 : 0;
        const double de = g.energyMid - h.energyDb, dl = g.loudnessMid - h.loudnessDb;
        dist.push_back ({ de * de + dl * dl, &g });
    }
    r.energyPercentile = 100.0 * softerE / (double) t.size();
    r.loudnessPercentile = 100.0 * softerL / (double) t.size();
    std::sort (dist.begin(), dist.end(), [] (const auto& a, const auto& b) { return a.first < b.first; });
    for (int i = 0; i < juce::jmin (nearestCount, (int) dist.size()); ++i)
        r.nearest.push_back (dist[(size_t) i].second);
    return r;
}

/** Plain-language strength word for a loudness share (dB). */
inline juce::String hardnessWord (double loudnessDb)
{
    if (loudnessDb < -11.0) return "very light";
    if (loudnessDb < -7.5)  return "light";
    if (loudnessDb < -5.0)  return "moderate";
    if (loudnessDb < -3.0)  return "heavy";
    if (loudnessDb < -1.5)  return "very heavy";
    return "extreme";
}
} // namespace coach
