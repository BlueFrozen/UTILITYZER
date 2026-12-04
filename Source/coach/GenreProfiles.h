#pragma once

#include <juce_core/juce_core.h>

/** Low-end targets per genre.

    Two groups of numbers:

    1) Band balance - "per-octave" energy in dB relative to the 500 Hz - 2 kHz reference
       (per octave), measured on the mid signal with gating (BassCoachAnalyzer).
       A typical modern mix with the usual ~4.5 dB/oct FFT tilt sits around
       sub +7, low bass +5, upper bass +4, low mids +2.

    2) Bass impact - bass = below 120 Hz (BassImpactMeter):
         mixLufs    integrated loudness of the whole master
         bassToMix  bass LUFS minus mix LUFS (LU). -3 LU = the bass alone carries half the
                    K-weighted energy of the song
         peakVsMix  bass-band sample peak minus mix sample peak (dB). Near 0 = the bass uses all
                    the headroom; above 0 = squared-off / clipped bass (filtering a clipped
                    wave overshoots)
         crest      bass-band peak-to-RMS (dB), 400 ms blocks. ~3 dB = steady sine-like 808,
                    higher = punchier / more dynamic low end

    IMPORTANT: these presets are informed estimates, not measurements of a song corpus
    (nobody publishes bass statistics for niche genres). For exact targets, play real songs
    from the genre through UTILITYZER and capture them: the reference library then averages
    your captures per genre tag. */
namespace coach
{
struct Range
{
    double lo = -1.0e9, hi = 1.0e9;
    bool contains (double v) const noexcept { return v >= lo && v <= hi; }
    double distance (double v) const noexcept { return v < lo ? v - lo : v > hi ? v - hi : 0.0; }
    bool isSet() const noexcept { return lo > -1.0e8 && hi < 1.0e8; }
};

struct BassTargets
{
    Range mixLufs, bassToMix, peakVsMix, crest, rmsVsMix;
};

struct GenreProfile
{
    juce::String name;
    Range sub;            // 30-60 Hz
    Range lowBass;        // 60-120 Hz
    Range upperBass;      // 120-250 Hz
    Range lowMid;         // 250-500 Hz
    double maxLowSideDb;  // side vs mid energy, 30-120 Hz
    Range crest;          // 30-120 Hz peak-to-RMS, dB
    double maxLowStdDb;   // moment-to-moment spread of the 30-120 Hz level
    double maxRumbleDb;   // <30 Hz per-octave level vs sub per-octave level
    juce::String tip;     // genre-specific advice line
    BassTargets bass;
};

inline const std::vector<GenreProfile>& builtInProfiles()
{
    //                name                          sub        lowBass    upperBass  lowMid     side    crest      std   rumble
    static const std::vector<GenreProfile> profiles {
        { "EDM / Big Room / Future Bass", { 5, 12 }, { 4, 10 }, { 1, 6 }, { -1, 4 }, -20.0, { 4, 9 },  3.5, -8.0,
          "Give kick and sub separate moments (sidechain or envelope ducking) so the kick transient punches through the sub.",
          { { -8, -5 }, { -5, -2 }, { -4, 0.5 }, { 3.5, 8 }, {} } },
        { "Hip-Hop / Trap",               { 7, 14 }, { 3, 10 }, { 0, 6 }, { -2, 3 }, -18.0, { 3, 9 },  4.5, -6.0,
          "The 808 usually carries the low end: tune it to the key and make sure its tail doesn't swallow the kick.",
          { { -9, -6 }, { -4.5, -1.5 }, { -3, 1 }, { 3.5, 7.5 }, {} } },
        { "House / Techno",               { 4, 10 }, { 5, 11 }, { 1, 6 }, { -1, 4 }, -22.0, { 5, 10 }, 3.0, -8.0,
          "Club low end is mono and kick-driven: keep the kick fundamental (50-60 Hz) dominant and the bassline tucked around it.",
          { { -9, -6 }, { -5.5, -2.5 }, { -4, 0 }, { 5, 10 }, {} } },
        { "Drum & Bass / Dubstep",        { 6, 13 }, { 3, 9 },  { 0, 6 }, { -1, 4 }, -20.0, { 4, 9 },  3.5, -8.0,
          "Keep the sub a clean sine-like layer in mono and put the movement/distortion in a high-passed mid-bass layer.",
          { { -8, -5 }, { -5, -2 }, { -4, 0.5 }, { 4, 8.5 }, {} } },
        { "Pop",                          { 3, 9 },  { 3, 9 },  { 1, 6 }, { 0, 4 },  -16.0, { 5, 10 }, 4.0, -10.0,
          "Pop low end has to translate to phones: make sure the bass has upper harmonics (100-250 Hz) not only sub.",
          { { -10, -7 }, { -7, -3.5 }, { -6, -1 }, { 4.5, 9 }, {} } },
        { "Rock / Metal",                 { -1, 6 }, { 2, 8 },  { 1, 7 }, { 0, 5 },  -14.0, { 6, 12 }, 4.5, -10.0,
          "Kick and bass guitar share 60-120 Hz: decide which one owns the very bottom and high-pass the other a little.",
          { { -10, -7 }, { -9, -5 }, { -9, -3 }, { 6, 12 }, {} } },
        { "Acoustic / Jazz / Folk",       { -5, 3 }, { 0, 6 },  { 0, 6 }, { 0, 5 },  -10.0, { 7, 14 }, 6.0, -10.0,
          "Natural recordings: high-pass rumble, keep dynamics, and watch 150-300 Hz boom from close-miked instruments.",
          { { -16, -11 }, { -12, -6 }, { -12, -4 }, { 7, 14 }, {} } },
        { "Lo-fi / Chill",                { 1, 8 },  { 2, 8 },  { 1, 7 }, { 0, 5 },  -12.0, { 5, 11 }, 4.5, -10.0,
          "Warm but not woolly: roll off the extreme sub and let the 100-200 Hz region carry the warmth.",
          { { -14, -10 }, { -8, -4 }, { -7, -1 }, { 5, 10 }, {} } },

        // ---- niche genres ----
        { "Rage",                         { 6, 13 }, { 4, 10 }, { 1, 7 }, { -1, 4 }, -18.0, { 3, 8 },  4.5, -6.0,
          "Rage runs on a distorted 808 under bright, buzzing supersaw leads: let the 808's distortion give it presence in the mids, keep its fundamental mono, and leave the lead stack room at 1-4 kHz.",
          { { -7, -3.5 }, { -5.5, -2 }, { -2.5, 2 }, { 3, 6.5 }, {} } },
        { "Digicore",                     { 4, 11 }, { 3, 9 },  { 1, 7 }, { 0, 5 },  -16.0, { 3, 9 },  5.0, -8.0,
          "Noisy trap-style bass under maximalist synths and pitched, glitchy vocals blurs fast: high-pass the synth stack and vocal chops so the 808/bass owns the low end, and keep glitch effects out of the sub.",
          { { -8, -4.5 }, { -7, -3 }, { -4, 1.5 }, { 3, 7 }, {} } },
        { "Trap Metal",                   { 4, 12 }, { 3, 10 }, { 2, 8 }, { 0, 5 },  -16.0, { 3, 8 },  4.5, -6.0,
          "Blown-out 808s and down-tuned guitars fight over 80-250 Hz: decide whether the 808 or the guitars own the low mids, carve the other, and keep the 808 fundamental mono.",
          { { -7, -3.5 }, { -6, -2.5 }, { -2.5, 2 }, { 3, 6.5 }, {} } },
        { "Psycore",                      { 4, 10 }, { 4, 10 }, { 0, 5 }, { -2, 3 }, -22.0, { 5, 10 }, 3.0, -8.0,
          "At 160-200 BPM the kick and the rolling bass must not overlap: short kick tail, bass notes on the off-steps, everything mono below ~120 Hz.",
          { { -8, -5 }, { -6.5, -3 }, { -4, 0.5 }, { 5, 9.5 }, {} } },
        { "Psybient",                     { 2, 9 },  { 1, 7 },  { 0, 6 }, { 0, 5 },  -12.0, { 6, 12 }, 5.5, -10.0,
          "Deep sub drones under wide pads: keep the very low end mono and controlled, let the dynamics breathe, and watch long reverb tails piling up at 100-300 Hz.",
          { { -14, -9 }, { -8, -3.5 }, { -6, 0 }, { 5, 11 }, {} } },
    };
    return profiles;
}

inline const GenreProfile* findPreset (const juce::String& name)
{
    for (auto& p : builtInProfiles())
        if (p.name == name)
            return &p;
    return nullptr;
}
} // namespace coach
