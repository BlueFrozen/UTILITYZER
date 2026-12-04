#pragma once

#include "GenreProfiles.h"
#include "../dsp/BassCoachAnalyzer.h"
#include <vector>

/** Turns the measured low-end statistics into plain-language feedback, judged against a
    genre profile. Written for producers working in untreated rooms: every check is a number
    the room can't fake (levels, mono-compatibility, dynamics, consistency, note balance). */
namespace coach
{
struct Finding
{
    enum Level { good = 0, info, warn, problem };
    Level level = info;
    juce::String title, detail;
};

struct Metrics
{
    bool valid = false;
    double seconds = 0.0, needSeconds = 0.0;
    double sub = 0, lowBass = 0, upperBass = 0, lowMid = 0; // per-octave dB vs 500-2k reference
    double rumbleVsSub = -100.0;
    double lowSideDb = -100.0, lowCorr = 1.0;
    double crest = 0.0, lowStd = 0.0;
};

/** Long-term note energies (semitones from B0) gathered by the editor's AnalysisHub. */
struct NoteEnergies
{
    int firstMidi = 23;
    std::vector<double> energy;
    int frames = 0;
};

inline Metrics computeMetrics (const ml::CoachSnapshot& s, bool live)
{
    using B = ml::CoachBands;
    Metrics m;
    const auto& mid = live ? s.liveMid : s.longMid;
    const auto& side = live ? s.liveSide : s.longSide;

    m.seconds = live ? s.liveSeconds : s.analysedSeconds;
    m.needSeconds = live ? 3.0 : 8.0;

    auto perOct = [&] (int b) { return ml::powerToDb (mid[(size_t) b] / B::octaves (b)); };
    const double ref = perOct (B::mid);
    m.valid = m.seconds >= m.needSeconds && ref > -90.0;
    if (! m.valid)
        return m;

    m.sub = perOct (B::sub) - ref;
    m.lowBass = perOct (B::lowBass) - ref;
    m.upperBass = perOct (B::upperBass) - ref;
    m.lowMid = perOct (B::lowMid) - ref;
    m.rumbleVsSub = perOct (B::rumble) - perOct (B::sub);

    const double lowM = mid[B::sub] + mid[B::lowBass];
    const double lowS = side[B::sub] + side[B::lowBass];
    m.lowSideDb = ml::powerToDb (lowS) - ml::powerToDb (lowM);
    m.lowCorr = (lowM + lowS) > 1.0e-14 ? (lowM - lowS) / (lowM + lowS) : 1.0;
    m.crest = live ? s.liveCrestDb : s.longCrestDb;
    m.lowStd = live ? s.liveLowStdDb : s.longLowStdDb;
    return m;
}

inline GenreProfile profileFromMetrics (const Metrics& m, const juce::String& name)
{
    GenreProfile p;
    p.name = name;
    p.sub = { m.sub - 2.0, m.sub + 2.0 };
    p.lowBass = { m.lowBass - 2.0, m.lowBass + 2.0 };
    p.upperBass = { m.upperBass - 2.0, m.upperBass + 2.0 };
    p.lowMid = { m.lowMid - 2.0, m.lowMid + 2.0 };
    p.maxLowSideDb = juce::jmax (m.lowSideDb + 4.0, -40.0);
    p.crest = { m.crest - 2.0, m.crest + 2.0 };
    p.maxLowStdDb = m.lowStd + 1.5;
    p.maxRumbleDb = m.rumbleVsSub + 4.0;
    p.tip = "Judged against your captured reference. Level-match your mix to the reference before comparing by ear.";
    return p;
}

inline juce::String fmt (double v, int decimals)
{
    return decimals <= 0 ? juce::String (juce::roundToInt (v)) : juce::String (v, decimals);
}

inline juce::String signedDb (double v, int decimals = 1)
{
    return (v >= 0 ? "+" : "") + fmt (v, decimals) + " dB";
}

inline std::vector<Finding> evaluate (const Metrics& m, const GenreProfile& p, const NoteEnergies& notes)
{
    std::vector<Finding> out;

    if (! m.valid)
    {
        out.push_back ({ Finding::info, "Listening...",
                         "Analysed " + juce::String (m.seconds, 1) + " s of music (need " + fmt (m.needSeconds, 0)
                             + " s). Play the loudest representative part of the song - silence and quiet intros are ignored." });
        return out;
    }

    auto levelOf = [] (double distance) { return std::abs (distance) < 2.0 ? Finding::warn : Finding::problem; };

    // ---- band balance ----
    struct BandCheck
    {
        const char* name; double value; Range range;
        const char* lowTitle; const char* lowText; const char* highTitle; const char* highText;
    };

    const BandCheck checks[] = {
        { "Sub 30-60 Hz", m.sub, p.sub,
          "Sub is light",
          "Below the usual range for this genre. Small monitors and untreated rooms often hide the sub; trust the number, add a sub layer or less upper-bass masking.",
          "Sub is heavy",
          "Above the usual range. Typical when your listening spot sits in a room-mode null: you keep turning up what you can't hear. It costs headroom and loudness." },
        { "Low bass 60-120 Hz", m.lowBass, p.lowBass,
          "Bass body is thin",
          "Kick fundamentals and bass weight live here. Add 70-100 Hz on the bass, or pick a sound with more body.",
          "Low bass is boomy",
          "Room modes are strongest here, so this is the easiest region to misjudge. Cut 2-4 dB around the loudest note (see the note map) or use a dynamic EQ." },
        { "Upper bass 120-250 Hz", m.upperBass, p.upperBass,
          "Upper bass is lean",
          "Can sound cold on phones and laptops, which can't play the sub. A touch of 120-200 Hz on bass/kick adds weight that translates.",
          "Upper bass build-up",
          "Several instruments usually overlap here. High-pass the non-bass elements and carve 150-250 Hz where parts compete." },
        { "Low mids 250-500 Hz", m.lowMid, p.lowMid,
          "Low mids are scooped",
          "Can sound hollow. Restore some 250-400 Hz body on the main elements.",
          "Muddy low mids",
          "Untreated rooms often build up here too. Try cutting 250-400 Hz on pads, guitars and vocals." },
    };

    for (const auto& c : checks)
    {
        const double d = c.range.distance (c.value);
        const juce::String measured = signedDb (c.value) + " vs mids (target " + signedDb (c.range.lo, 0) + " to " + signedDb (c.range.hi, 0) + ")";
        if (d == 0.0)
            out.push_back ({ Finding::good, juce::String (c.name) + " in range", measured });
        else
            out.push_back ({ levelOf (d), juce::String (d < 0 ? c.lowTitle : c.highTitle) + " (" + signedDb (d) + ")",
                             measured + ". " + (d < 0 ? c.lowText : c.highText) });
    }

    // ---- low-end mono compatibility ----
    if (m.lowCorr < 0.0)
        out.push_back ({ Finding::problem, "Low end cancels in mono",
                         "Correlation below 120 Hz is " + juce::String (m.lowCorr, 2)
                             + ". Look for polarity-flipped layers, stereo wideners or chorus on bass/kick." });
    else if (m.lowSideDb > p.maxLowSideDb)
        out.push_back ({ m.lowSideDb - p.maxLowSideDb > 6.0 ? Finding::problem : Finding::warn,
                         "Stereo bass below 120 Hz (side " + signedDb (m.lowSideDb) + ")",
                         "Clubs, vinyl and mono phone speakers sum the low end, and wide bass wanders between speakers in an untreated room. "
                         "Make 30-120 Hz mono (target below " + signedDb (p.maxLowSideDb, 0) + ")." });
    else
        out.push_back ({ Finding::good, "Low end is mono-safe", "Side " + signedDb (m.lowSideDb) + " below 120 Hz, correlation " + juce::String (m.lowCorr, 2) + "." });

    // ---- dynamics of the low end ----
    if (m.crest > 0.0)
    {
        const double d = p.crest.distance (m.crest);
        const juce::String measured = "Crest " + juce::String (m.crest, 1) + " dB (target " + fmt (p.crest.lo, 0) + "-" + fmt (p.crest.hi, 0) + " dB)";
        if (d < 0.0)
            out.push_back ({ levelOf (d), "Low end is squashed",
                             measured + ". Kick transients may be buried by the bass or heavy limiting. Ease off sub saturation/limiting or sidechain the bass to the kick." });
        else if (d > 0.0)
            out.push_back ({ levelOf (d), "Low end is very peaky",
                             measured + ". Hits stick out far above the bass body; compress the bass bus or even out the kick/808 levels." });
        else
            out.push_back ({ Finding::good, "Low-end punch in range", measured + "." });
    }

    // ---- consistency (classic untreated-room symptom) ----
    if (m.lowStd > p.maxLowStdDb)
        out.push_back ({ m.lowStd - p.maxLowStdDb > 2.0 ? Finding::problem : Finding::warn,
                         "Bass level is uneven (+/-" + juce::String (m.lowStd, 1) + " dB)",
                         "A classic untreated-room symptom: notes that land on room modes sound louder, so they get turned down and others up. "
                         "Check the note map and even out the bass notes." });

    // ---- infrasonic ----
    if (m.rumbleVsSub > p.maxRumbleDb)
        out.push_back ({ Finding::warn, "Energy below 30 Hz",
                         "Rumble is " + signedDb (m.rumbleVsSub) + " vs the sub band. Mostly inaudible but it eats headroom: high-pass at 25-30 Hz and check for DC offset." });

    // ---- note map ----
    if (notes.frames >= 10 && ! notes.energy.empty())
    {
        std::vector<std::pair<double, int>> played;
        double maxE = 0.0;
        for (auto e : notes.energy)
            maxE = juce::jmax (maxE, e);
        for (size_t i = 0; i < notes.energy.size(); ++i)
            if (notes.energy[i] > maxE * 0.001) // within 30 dB of the strongest note
                played.push_back ({ ml::powerToDb (notes.energy[i]), (int) i });

        if (played.size() >= 4)
        {
            std::sort (played.begin(), played.end(), [] (auto& a, auto& b) { return a.first > b.first; });
            std::vector<double> levels;
            for (auto& pl : played) levels.push_back (pl.first);
            const double median = levels[levels.size() / 2];

            auto name = [&] (int idx)
            {
                static const char* n[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
                const int midi = notes.firstMidi + idx;
                const double hz = 440.0 * std::pow (2.0, (midi - 69) / 12.0);
                return juce::String (n[midi % 12]) + juce::String (midi / 12 - 1) + " (" + fmt (hz, 0) + " Hz)";
            };

            juce::String top;
            for (size_t i = 0; i < juce::jmin<size_t> (3, played.size()); ++i)
                top << (i > 0 ? ", " : "") << name (played[i].second);

            const double lead = played[0].first - median;
            if (lead > 6.0)
                out.push_back ({ Finding::warn, name (played[0].second) + " stands out " + signedDb (lead),
                                 "Louder than your other bass notes. Fine if it's the root of the song; otherwise it may be a resonant 808/synth note "
                                 "that your room hides. Check on headphones and notch it 2-4 dB if needed." });
            out.push_back ({ Finding::info, "Strongest bass notes: " + top,
                             "From " + juce::String (notes.frames / 2) + " s of analysis while the window is open." });
        }
    }

    out.push_back ({ Finding::info, "Genre note", p.tip });
    out.push_back ({ Finding::info, "Untreated room?",
                     "Judge the low end with these numbers, cross-check on headphones, and compare against a reference: play it through UTILITYZER and press Capture." });

    std::stable_sort (out.begin(), out.end(), [] (const Finding& a, const Finding& b)
    {
        auto rank = [] (Finding::Level l) { return l == Finding::problem ? 0 : l == Finding::warn ? 1 : l == Finding::good ? 2 : 3; };
        return rank (a.level) < rank (b.level);
    });
    return out;
}
} // namespace coach
