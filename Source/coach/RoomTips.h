#pragma once

#include "BassCoach.h"
#include "BassHardness.h"
#include "../dsp/BassImpactMeter.h"

/** Compensating for monitoring you can't trust: what each kind of playback gear can't show you,
    tips driven by what UTILITYZER measures on your mix, and the general techniques. */
namespace coach
{
struct Gear
{
    const char* name;
    double limitHz;   // below this the gear can't be trusted (rolls off, or the seal / cabin decides)
    bool speakers;    // the room is part of the sound
    const char* note;
};

inline const std::vector<Gear>& gearList()
{
    static const std::vector<Gear> list {
        { "Not set",                0.0,   false, "" },
        { "Studio monitors 5\"",    55.0,  true,  "Small woofers roll off fast below about 55 Hz: the whole sub octave is guesswork." },
        { "Studio monitors 8\"",    40.0,  true,  "Reaches about 40 Hz, but in a small room the bass you hear depends on where you sit." },
        { "Monitors + subwoofer",   25.0,  true,  "Full range - which also means the room's peaks and nulls are fully audible." },
        { "Open headphones",        45.0,  false, "No room problems, but most open-backs fade below about 45 Hz and you don't feel the sub." },
        { "Closed headphones",      25.0,  false, "Deep and room-free, yet often bass-tilted, and the seal on your head changes the low end." },
        { "Earbuds / IEMs",         30.0,  false, "Deep when they seal well; a loose fit loses most of the bass." },
        { "Laptop speakers",        150.0, true,  "Nothing below about 150 Hz: you only hear the 808's harmonics." },
        { "Phone speaker",          300.0, false, "Nothing below about 300 Hz: a test for harmonics and translation, not for bass." },
        { "Bluetooth speaker",      80.0,  true,  "Usually rolls off below about 80 Hz with a hyped upper bass." },
        { "Car",                    30.0,  false, "Cabin gain boosts the deep bass; a good last check, a poor mixing room." },
    };
    return list;
}

struct Tip
{
    Finding::Level level = Finding::info;
    juce::String title, text;
};

/** Tips for this mix on this gear. band: the feedback metrics; v: bass impact values; target: the
    selected genre / reference profile; mono: low-end correlation (+1 mono .. -1 out of phase). */
inline std::vector<Tip> roomTips (int gearIndex, const Metrics& band, const ml::BassImpactSnapshot::Values& v,
                                  const GenreProfile& target, double monoCorr, bool haveValues)
{
    std::vector<Tip> tips;
    const auto& gears = gearList();
    const auto& gear = gears[(size_t) juce::jlimit (0, (int) gears.size() - 1, gearIndex)];
    auto db = [] (double x) { return (x >= 0.0 ? "+" : "") + juce::String (x, 1) + " dB"; };

    if (gear.limitHz <= 0.0)
        tips.push_back ({ Finding::info, "Pick what you listen on",
                          "Choose your monitors or headphones above: the bass spectrum then shades what they can't reproduce, "
                          "and these tips tell you what to trust instead." });
    else
        tips.push_back ({ Finding::info, juce::String (gear.name) + ": below about " + juce::String ((int) gear.limitHz) + " Hz, trust the meters",
                          juce::String (gear.note) + " Anything left of the shaded line in the bass spectrum is invisible to you: "
                          "judge it with the SUB level, BASS VS MIX and the genre scales, not by ear. Don't boost what your speakers "
                          "can't reproduce - you'll overdo it." });

    if (band.valid)
    {
        const double subOff = target.sub.distance (band.sub);
        const bool cantHearSub = gear.limitHz >= 50.0;
        if (subOff > 1.5)
            tips.push_back ({ cantHearSub ? Finding::problem : Finding::warn, "Sub " + db (subOff) + " above " + target.name,
                              cantHearSub ? "Classic small-speaker overcompensation: you keep turning up what you can't hear. Pull 30-60 Hz "
                                            "down until the SUB band sits in the target, then check on headphones."
                                          : "More sub than the genre carries. On full-range gear it may feel right; check it doesn't eat the "
                                            "headroom (BASS PEAK) before the limiter." });
        else if (subOff < -1.5)
            tips.push_back ({ Finding::warn, "Sub " + db (subOff) + " under " + target.name,
                              gear.limitHz >= 50.0 ? "Your speakers can't show the sub, so it's easy to leave it out. On big systems "
                                                     "this mix will feel thin: bring 30-60 Hz up by the meter, not by ear."
                                                   : "Light sub for the genre. If the 808 / bass sounds full to you, your room or "
                                                     "headphones may be boosting the deep bass." });

        const double upOff = target.upperBass.distance (band.upperBass);
        if (upOff > 1.5)
            tips.push_back ({ Finding::warn, "Upper bass " + db (upOff) + " above " + target.name,
                              "Small speakers and rooms tempt you to add 100-250 Hz to feel the bass. It sounds big here and "
                              "muddy everywhere else: cut a little and let the sub carry the weight." });
    }

    if (haveValues)
    {
        const auto h = hardnessOf (target);
        const double lu = v.bassToMixLu();
        if (lu > h.loudness.hi + 1.0)
            tips.push_back ({ Finding::warn, "Bass heavier than the target by " + juce::String (lu - h.loudness.hi, 1) + " LU",
                              "Often a sign the room is hiding bass at your seat (a null), so you add more. Compare by ear with A/B "
                              "against a reference at matched loudness before you trust your speakers." });
        else if (lu < h.loudness.lo - 1.0)
            tips.push_back ({ Finding::warn, "Bass lighter than the target by " + juce::String (h.loudness.lo - lu, 1) + " LU",
                              "Often a sign the room is boosting bass at your seat (a mode), so you hold back. Move your chair half "
                              "a metre and listen again, or check on headphones." });
        if (v.peakVsMixDb() > -1.0)
            tips.push_back ({ Finding::warn, "The bass uses all the headroom",
                              "Bass peaks reach the mix peaks: the limiter will grab the bass first. You may not hear it on small "
                              "speakers, but it costs loudness - control the 808 / sub peaks before the master." });
    }

    if (monoCorr < 0.8)
        tips.push_back ({ monoCorr < 0.3 ? Finding::problem : Finding::warn, "Low end isn't mono",
                          "Below 120 Hz the left and right differ. On a club system, a mono phone or a single speaker part of the "
                          "bass cancels. Use MONO <120 / LISTEN MID to hear it, and keep the low end mono." });

    // general techniques (always)
    if (gear.speakers || gear.limitHz <= 0.0)
        tips.push_back ({ Finding::good, "Fix the seat before the mix",
                          "Small rooms have bass modes (often around 65 and 125 Hz) that boost or cancel notes depending on where "
                          "you sit. Start with your ears about 38 % of the room's length from the front wall, centred, speakers "
                          "away from corners; bass traps go in the corners. Then play a slow bass sweep and walk the room." });
    tips.push_back ({ Finding::good, "A/B against references at matched loudness",
                      "Your ears adapt to your room within minutes; a reference resets them. Load a song you know into A/B "
                      "(MATCH on) and switch while you mix - compare the low end, not the loudness." });
    tips.push_back ({ Finding::good, "Headphones for the sub, phone for the harmonics",
                      "Check the sub on headphones, then play the mix on a phone or laptop: if the groove disappears, the "
                      "808 / bass needs more upper harmonics (saturation), not more sub." });
    tips.push_back ({ Finding::good, "Listen in mono and at one steady level",
                      "Bass perception changes with volume, so mix at a moderate level you keep constant. Check the low end in "
                      "mono (LISTEN MID) and solo the bass compartment (LISTEN in the Bass Room) to tune the 808 to the key." });
    tips.push_back ({ Finding::good, "Measure, then correct the monitoring",
                      "A measurement microphone with room-correction software (or the DSP in your monitors) flattens the worst "
                      "peaks; never EQ the mix to fix the room." });
    return tips;
}
} // namespace coach
