#pragma once

#include "BassCoach.h"
#include "GenreTaxonomy.h"
#include "ReferenceLinks.h"
#include "../dsp/BassImpactMeter.h"
#include <juce_data_structures/juce_data_structures.h>

/** Reference library: songs you captured (any genre, however niche), stored once per computer
    and shared by every project, plus the "target" logic used by both the coach and the
    Compare view (genre preset, the average of your captures for one genre tag, or one song). */
namespace coach
{
//==============================================================================
struct ReferenceMetrics
{
    // band balance (coach), per-octave dB vs the 500 Hz-2 kHz reference
    double sub = 0, lowBass = 0, upperBass = 0, lowMid = 0;
    double lowSide = -60, lowCrest = 6, lowStd = 3, rumble = -30;
    // bass impact (bass = below 120 Hz)
    double mixLufs = -200, bassLufs = -200, mixRms = -200, bassRms = -200;
    double mixPeak = -200, bassPeak = -200, bassCrest = 0, mixTruePeak = -200;
    double seconds = 0;

    double bassToMix() const noexcept { return bassLufs - mixLufs; }
    double peakVsMix() const noexcept { return bassPeak - mixPeak; }
    double rmsVsMix() const noexcept  { return bassRms - mixRms; }
    double share() const noexcept     { return std::pow (10.0, juce::jlimit (-60.0, -0.05, bassToMix()) / 10.0); }
    double impact() const noexcept    { return -10.0 * std::log10 (juce::jmax (1.0e-6, 1.0 - share())); }
};

inline double impactFromBassToMix (double lu)
{
    const double s = std::pow (10.0, juce::jlimit (-60.0, -0.05, lu) / 10.0);
    return -10.0 * std::log10 (juce::jmax (1.0e-6, 1.0 - s));
}

struct Reference
{
    juce::String id, name, tag;
    juce::String artist;
    juce::String source; // "daw", "file", a streaming service key ("spotify", "youtube", ...), the key + "-preview"
                         // when measured from the official 30-second preview, "preview" (found by name), or "system"
    juce::String url;    // streaming link, when the song came from one
    juce::String path;   // the audio file, when the song came from one (for A/B listening)
    juce::int64 created = 0;
    ReferenceMetrics m;

    juce::String displayName() const { return artist.isNotEmpty() ? name + " - " + artist : name; }
    bool isPreview() const { return source == "preview" || source.endsWith ("-preview"); }
};

//==============================================================================
class ReferenceLibrary
{
public:
    static juce::File& fileOverride()
    {
        static juce::File f;
        return f;
    }

    static juce::File libraryFile()
    {
        if (fileOverride() != juce::File())
            return fileOverride();
        // Windows: %APPDATA%\AudioColor, Linux: ~/.config/AudioColor,
        // macOS: ~/Library/Application Support/AudioColor (where macOS apps keep their data)
        auto base = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
       #if JUCE_MAC
        base = base.getChildFile ("Application Support");
       #endif
        return base.getChildFile ("AudioColor").getChildFile ("References.xml");
    }

    void load()
    {
        refs.clear();
        const auto file = libraryFile();
        if (! file.existsAsFile())
            return;

        if (auto xml = juce::XmlDocument::parse (file))
        {
            const auto tree = juce::ValueTree::fromXml (*xml);
            for (const auto& r : tree)
            {
                Reference ref;
                ref.id = r.getProperty ("id").toString();
                ref.name = links::oneLine (r.getProperty ("name").toString());
                ref.tag = links::oneLine (r.getProperty ("tag").toString());
                ref.artist = links::oneLine (r.getProperty ("artist").toString());
                ref.source = r.getProperty ("source", "daw").toString();
                ref.url = r.getProperty ("url").toString();
                ref.path = r.getProperty ("path").toString();
                ref.created = (juce::int64) r.getProperty ("created", 0);
                auto& m = ref.m;
                auto get = [&r] (const char* key, double def)
                {
                    const double v = r.getProperty (key, def);
                    return std::isfinite (v) ? v : def; // (a damaged or hand-edited file)
                };
                m.sub = get ("sub", 0); m.lowBass = get ("lowBass", 0); m.upperBass = get ("upperBass", 0); m.lowMid = get ("lowMid", 0);
                m.lowSide = get ("lowSide", -60); m.lowCrest = get ("lowCrest", 6); m.lowStd = get ("lowStd", 3); m.rumble = get ("rumble", -30);
                m.mixLufs = get ("mixLufs", -200); m.bassLufs = get ("bassLufs", -200); m.mixRms = get ("mixRms", -200);
                m.bassRms = get ("bassRms", -200); m.mixPeak = get ("mixPeak", -200); m.bassPeak = get ("bassPeak", -200);
                m.bassCrest = get ("bassCrest", 0); m.mixTruePeak = get ("mixTruePeak", -200); m.seconds = get ("seconds", 0);
                if (ref.id.isNotEmpty())
                    refs.push_back (ref);
            }
        }
    }

    bool save() const
    {
        juce::ValueTree tree ("AudioColorReferences");
        tree.setProperty ("version", 2, nullptr);
        for (auto& ref : refs)
        {
            juce::ValueTree r ("Reference");
            r.setProperty ("id", ref.id, nullptr);
            r.setProperty ("name", ref.name, nullptr);
            r.setProperty ("tag", ref.tag, nullptr);
            if (ref.artist.isNotEmpty()) r.setProperty ("artist", ref.artist, nullptr);
            if (ref.source.isNotEmpty()) r.setProperty ("source", ref.source, nullptr);
            if (ref.url.isNotEmpty())    r.setProperty ("url", ref.url, nullptr);
            if (ref.path.isNotEmpty())   r.setProperty ("path", ref.path, nullptr);
            r.setProperty ("created", ref.created, nullptr);
            const auto& m = ref.m;
            auto set = [&r] (const char* key, double v) { r.setProperty (key, v, nullptr); };
            set ("sub", m.sub); set ("lowBass", m.lowBass); set ("upperBass", m.upperBass); set ("lowMid", m.lowMid);
            set ("lowSide", m.lowSide); set ("lowCrest", m.lowCrest); set ("lowStd", m.lowStd); set ("rumble", m.rumble);
            set ("mixLufs", m.mixLufs); set ("bassLufs", m.bassLufs); set ("mixRms", m.mixRms); set ("bassRms", m.bassRms);
            set ("mixPeak", m.mixPeak); set ("bassPeak", m.bassPeak); set ("bassCrest", m.bassCrest);
            set ("mixTruePeak", m.mixTruePeak); set ("seconds", m.seconds);
            tree.appendChild (r, nullptr);
        }

        const auto file = libraryFile();
        file.getParentDirectory().createDirectory();
        // A library that can't be read (edited by hand, a disk error) loads as empty: saving would
        // replace every song in it with the one just added. Keep it beside the new one instead.
        if (file.existsAsFile() && file.getSize() > 0 && juce::XmlDocument::parse (file) == nullptr)
            file.copyFileTo (file.getSiblingFile ("References (unreadable, "
                                                 + juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H.%M.%S") + ").xml"));
        if (auto xml = tree.createXml())
            return xml->writeTo (file);
        return false;
    }

    juce::String add (Reference r)
    {
        r.id = juce::Uuid().toString();
        r.created = juce::Time::currentTimeMillis();
        refs.push_back (r);
        return r.id;
    }

    void remove (const juce::String& id)
    {
        refs.erase (std::remove_if (refs.begin(), refs.end(), [&id] (const Reference& r) { return r.id == id; }), refs.end());
    }

    const Reference* find (const juce::String& id) const
    {
        for (auto& r : refs)
            if (r.id == id)
                return &r;
        return nullptr;
    }

    const std::vector<Reference>& getAll() const noexcept { return refs; }

    juce::StringArray getTags() const
    {
        juce::StringArray tags;
        for (auto& r : refs)
            if (r.tag.isNotEmpty())
                tags.addIfNotAlreadyThere (r.tag);
        tags.sort (true);
        return tags;
    }

    std::vector<const Reference*> withTag (const juce::String& tag) const
    {
        std::vector<const Reference*> out;
        for (auto& r : refs)
            if (r.tag == tag)
                out.push_back (&r);
        return out;
    }

private:
    std::vector<Reference> refs;
};

//==============================================================================
struct Target
{
    enum Kind { preset, average, song };
    Kind kind = preset;
    juce::String key, label;
    GenreProfile profile;
    bool estimate = true;
    int songs = 0;
    bool hasRefValues = false;
    ReferenceMetrics refValues; // mean of the songs (average) or the song itself
};

/** Targets from captured songs: the spread of your captures plus a tolerance per metric. */
inline Target targetFromReferences (const std::vector<const Reference*>& songs, Target::Kind kind,
                                    const juce::String& key, const juce::String& label)
{
    Target t;
    t.kind = kind;
    t.key = key;
    t.label = label;
    t.estimate = false;
    t.songs = (int) songs.size();
    if (songs.empty())
        return t;

    auto range = [&songs] (auto getter, double tol)
    {
        double lo = 1.0e9, hi = -1.0e9;
        for (auto* s : songs) { const double v = getter (s->m); lo = juce::jmin (lo, v); hi = juce::jmax (hi, v); }
        return Range { lo - tol, hi + tol };
    };
    auto mean = [&songs] (auto getter)
    {
        double sum = 0.0;
        for (auto* s : songs) sum += getter (s->m);
        return sum / (double) songs.size();
    };

    auto& p = t.profile;
    p.name = label;
    p.sub = range ([] (const ReferenceMetrics& m) { return m.sub; }, 2.0);
    p.lowBass = range ([] (const ReferenceMetrics& m) { return m.lowBass; }, 2.0);
    p.upperBass = range ([] (const ReferenceMetrics& m) { return m.upperBass; }, 2.0);
    p.lowMid = range ([] (const ReferenceMetrics& m) { return m.lowMid; }, 2.0);
    p.maxLowSideDb = juce::jmax (-40.0, range ([] (const ReferenceMetrics& m) { return m.lowSide; }, 4.0).hi);
    p.crest = range ([] (const ReferenceMetrics& m) { return m.lowCrest; }, 2.0);
    p.maxLowStdDb = range ([] (const ReferenceMetrics& m) { return m.lowStd; }, 1.5).hi;
    p.maxRumbleDb = range ([] (const ReferenceMetrics& m) { return m.rumble; }, 4.0).hi;
    p.tip = "Judged against " + label + ". Loudness-match your mix to the reference before comparing by ear.";

    auto& b = p.bass;
    b.mixLufs = range ([] (const ReferenceMetrics& m) { return m.mixLufs; }, 1.5);
    b.bassToMix = range ([] (const ReferenceMetrics& m) { return m.bassToMix(); }, 1.0);
    b.bassToMix.hi = juce::jmin (b.bassToMix.hi, -0.05); // the bass can't be louder than the whole song
    b.peakVsMix = range ([] (const ReferenceMetrics& m) { return m.peakVsMix(); }, 1.5);
    b.crest = range ([] (const ReferenceMetrics& m) { return m.bassCrest; }, 1.5);
    b.rmsVsMix = range ([] (const ReferenceMetrics& m) { return m.rmsVsMix(); }, 1.0);

    t.hasRefValues = true;
    auto& r = t.refValues;
    r.mixLufs = mean ([] (const ReferenceMetrics& m) { return m.mixLufs; });
    r.bassLufs = mean ([] (const ReferenceMetrics& m) { return m.bassLufs; });
    r.mixRms = mean ([] (const ReferenceMetrics& m) { return m.mixRms; });
    r.bassRms = mean ([] (const ReferenceMetrics& m) { return m.bassRms; });
    r.mixPeak = mean ([] (const ReferenceMetrics& m) { return m.mixPeak; });
    r.bassPeak = mean ([] (const ReferenceMetrics& m) { return m.bassPeak; });
    r.bassCrest = mean ([] (const ReferenceMetrics& m) { return m.bassCrest; });
    r.mixTruePeak = mean ([] (const ReferenceMetrics& m) { return m.mixTruePeak; });
    r.seconds = mean ([] (const ReferenceMetrics& m) { return m.seconds; });
    return t;
}

/** key: "preset:<name>", "avg:<tag>" or "ref:<id>". Songs that aren't in this computer's library (a
    session from another one) fall back to the genre their tag names, anything else to the first preset. */
inline Target resolveTarget (const juce::String& key, const ReferenceLibrary& lib)
{
    auto name = key.fromFirstOccurrenceOf ("preset:", false, false);
    if (key.startsWith ("avg:"))
    {
        const auto tag = key.fromFirstOccurrenceOf ("avg:", false, false);
        const auto songs = lib.withTag (tag);
        if (! songs.empty())
            return targetFromReferences (songs, Target::average, key,
                                         "your " + juce::String ((int) songs.size()) + " '" + tag + "' reference" + (songs.size() == 1 ? "" : "s"));
        name = tag;
    }
    else if (key.startsWith ("ref:"))
    {
        if (auto* r = lib.find (key.fromFirstOccurrenceOf ("ref:", false, false)))
            return targetFromReferences ({ r }, Target::song, key, "'" + r->name + "'");
    }

    Target t;
    const auto* preset = findGenre (name);
    if (preset == nullptr)
        preset = &builtInProfiles().front();
    t.kind = Target::preset;
    t.key = "preset:" + preset->name;
    t.label = preset->name + " (preset estimate)";
    t.profile = *preset;
    t.estimate = true;
    return t;
}

//==============================================================================
/** Your measurements in the units of the reference library. */
inline ReferenceMetrics measure (const Metrics& band, const ml::BassImpactSnapshot::Values& v, double mixTruePeak)
{
    ReferenceMetrics m;
    m.sub = band.sub; m.lowBass = band.lowBass; m.upperBass = band.upperBass; m.lowMid = band.lowMid;
    m.lowSide = band.lowSideDb; m.lowCrest = band.crest; m.lowStd = band.lowStd; m.rumble = band.rumbleVsSub;
    m.mixLufs = v.mixLufs; m.bassLufs = v.bassLufs; m.mixRms = v.mixRmsDb; m.bassRms = v.bassRmsDb;
    m.mixPeak = v.mixPeakDb; m.bassPeak = v.bassPeakDb; m.bassCrest = v.bassCrestDb; m.mixTruePeak = mixTruePeak;
    m.seconds = v.seconds;
    return m;
}

struct CompareRow
{
    juce::String label, unit, help;
    double value = 0.0;
    bool hasTarget = false;
    Range target;
    bool hasRef = false;
    double refValue = 0.0;
    Finding::Level level = Finding::info;
    int decimals = 1;
    bool counts = true; // false for derived / context rows (not tallied as separate problems)
};

inline Finding::Level judge (double v, const Range& r, double warnBand)
{
    const double d = std::abs (r.distance (v));
    return d == 0.0 ? Finding::good : d <= warnBand ? Finding::warn : Finding::problem;
}

inline std::vector<CompareRow> compareRows (const ReferenceMetrics& you, const Target& t)
{
    const auto& b = t.profile.bass;
    const auto& r = t.refValues;
    std::vector<CompareRow> rows;

    auto add = [&rows] (const juce::String& label, const juce::String& unit, double value, const Range& target,
                        double warnBand, bool hasRef, double refValue, const juce::String& help, int decimals = 1)
    {
        CompareRow row;
        row.label = label; row.unit = unit; row.value = value; row.help = help; row.decimals = decimals;
        row.hasTarget = target.isSet();
        row.target = target;
        row.hasRef = hasRef;
        row.refValue = refValue;
        row.level = row.hasTarget ? judge (value, target, warnBand) : Finding::info;
        rows.push_back (row);
    };

    const bool ref = t.hasRefValues;
    add ("Mix loudness", "LUFS", you.mixLufs, b.mixLufs, 1.5, ref, r.mixLufs,
         "Integrated loudness of the whole song (context: streaming normalises it)");
    rows.back().counts = false;
    if (rows.back().level == Finding::problem)
        rows.back().level = Finding::warn;
    add ("Bass loudness", "LUFS", you.bassLufs, {}, 0, ref, r.bassLufs, "Integrated loudness of the bass (<120 Hz) alone");
    add ("Bass vs mix", "LU", you.bassToMix(), b.bassToMix, 1.5, ref, r.bassToMix(), "Bass loudness minus mix loudness");

    Range impactRange;
    if (b.bassToMix.isSet())
        impactRange = { impactFromBassToMix (b.bassToMix.lo), impactFromBassToMix (b.bassToMix.hi) };
    add ("Bass impact", "LU", you.impact(), impactRange, 1.0, ref, r.impact(),
         "How much louder the song is because of the bass (mix vs mix without bass)");
    rows.back().counts = false; // same information as 'Bass vs mix', shown in LU of loudness gained
    add ("Bass share", "%", 100.0 * you.share(), {}, 0, ref, 100.0 * r.share(), "Share of the song's loudness energy in the bass", 0);
    add ("Bass RMS", "dBFS", you.bassRms, {}, 0, ref, r.bassRms, "Unweighted RMS of the bass (sine = -3 dB)");
    add ("Bass RMS vs mix", "dB", you.rmsVsMix(), b.rmsVsMix, 1.5, ref, r.rmsVsMix(), "Bass RMS minus mix RMS");
    add ("Bass peak", "dBFS", you.bassPeak, {}, 0, ref, r.bassPeak, "Highest sample peak of the bass alone");
    add ("Bass peak vs mix", "dB", you.peakVsMix(), b.peakVsMix, 1.5, ref, r.peakVsMix(),
         "0 = the bass uses all the headroom, above 0 = squared/clipped bass");
    add ("Bass crest", "dB", you.bassCrest, b.crest, 1.5, ref, r.bassCrest, "Peak-to-RMS of the bass: 3 = steady 808, higher = punchier");
    add ("Mix true peak", "dBTP", you.mixTruePeak, {}, 0, ref, r.mixTruePeak, "Highest inter-sample peak of the song");
    return rows;
}

inline std::vector<Finding> compareFindings (const ReferenceMetrics& you, const Target& t, bool valid,
                                             double seconds, double needSeconds)
{
    std::vector<Finding> out;
    if (! valid)
    {
        out.push_back ({ Finding::info, "Listening...",
                         "Analysed " + fmt (seconds, 1) + " s of music (need " + fmt (needSeconds, 0) + " s). "
                         "Press RESET, then play the song from the start for a whole-song comparison." });
        return out;
    }

    const auto& b = t.profile.bass;
    const juce::String who = t.kind == Target::preset ? t.profile.name : t.label;

    if (b.bassToMix.isSet())
    {
        const double d = b.bassToMix.distance (you.bassToMix());
        if (d < 0.0)
            out.push_back ({ std::abs (d) <= 1.5 ? Finding::warn : Finding::problem,
                             "Bass carries less of the song (" + signedDb (d).replace ("dB", "LU") + ")",
                             "Your bass is quieter relative to the mix than " + who + ": it adds " + fmt (you.impact(), 1)
                                 + " LU to the song's loudness vs " + fmt (impactFromBassToMix (b.bassToMix.lo), 1) + "-"
                                 + fmt (impactFromBassToMix (b.bassToMix.hi), 1) + " LU there. Untreated rooms often make bass "
                                 "sound bigger than it is - trust the number, then raise the bass or tame the mids/highs." });
        else if (d > 0.0)
            out.push_back ({ d <= 1.5 ? Finding::warn : Finding::problem,
                             "Bass dominates the mix (" + signedDb (d).replace ("dB", "LU") + ")",
                             "More of your loudness comes from the bass than in " + who + " (" + fmt (100.0 * you.share(), 0)
                                 + " % of the loudness energy). The limiter will grab the bass first, so the rest of the mix "
                                 "can't get as loud. Often a room-mode null at your seat makes you over-feed the bass." });
        else
            out.push_back ({ Finding::good, "Bass vs mix matches " + who,
                             "Bass " + signedDb (you.bassToMix()).replace ("dB", "LU") + " vs the mix, adding "
                                 + fmt (you.impact(), 1) + " LU of the song's loudness." });
    }

    if (b.peakVsMix.isSet())
    {
        const double d = b.peakVsMix.distance (you.peakVsMix());
        if (d > 0.0)
            out.push_back ({ d <= 1.5 ? Finding::warn : Finding::problem, "Bass eats the headroom",
                             "Bass peaks sit " + signedDb (you.peakVsMix()) + " vs the mix peak"
                                 + juce::String (you.peakVsMix() > 0.0 ? " - the bass waveform is being squared off by clipping/limiting." : ".")
                                 + " Shorten 808 tails, sidechain the bass to the kick or saturate the bass before the limiter." });
        else if (d < 0.0)
            out.push_back ({ Finding::info, "Bass leaves more headroom than " + who,
                             "Bass peaks are " + signedDb (you.peakVsMix()) + " vs the mix peak; the genre usually pushes the bass harder into the limiter." });
    }

    if (b.crest.isSet())
    {
        const double d = b.crest.distance (you.bassCrest);
        if (d < 0.0)
            out.push_back ({ std::abs (d) <= 1.5 ? Finding::warn : Finding::problem, "Bass is flatter than " + who,
                             "Bass crest " + fmt (you.bassCrest, 1) + " dB: more compressed/saturated. Kick hits may not punch through." });
        else if (d > 0.0)
            out.push_back ({ d <= 1.5 ? Finding::warn : Finding::problem, "Bass is peakier than " + who,
                             "Bass crest " + fmt (you.bassCrest, 1) + " dB: hits jump out above the bass body. Compress or saturate the bass bus." });
    }

    if (b.mixLufs.isSet())
    {
        const double d = b.mixLufs.distance (you.mixLufs);
        if (d != 0.0)
            out.push_back ({ Finding::info, "Master is " + fmt (std::abs (d), 1) + " LU " + (d < 0 ? "quieter" : "louder") + " than " + who,
                             "Streaming normalises loudness, so judge the bass balance rows above, not this one. "
                             "Loudness-match before comparing by ear." });
    }

    if (t.estimate)
        out.push_back ({ Finding::info, "Preset targets are estimates",
                         "For exact numbers, capture 3-5 real songs of the genre (RESET, play the whole song, CAPTURE) and pick 'your ... references' as the target." });

    std::stable_sort (out.begin(), out.end(), [] (const Finding& a, const Finding& c)
    {
        auto rank = [] (Finding::Level l) { return l == Finding::problem ? 0 : l == Finding::warn ? 1 : l == Finding::good ? 2 : 3; };
        return rank (a.level) < rank (c.level);
    });
    return out;
}
} // namespace coach
