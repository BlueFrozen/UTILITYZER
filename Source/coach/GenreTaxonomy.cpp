#include "GenreTaxonomy.h"
#include "AudioColorAssets.h"
#include <algorithm>

namespace coach
{
namespace
{
/** The archetypes: the 13 built-in presets plus base profiles for the families they don't
    cover. Same units as builtInProfiles() (see GenreProfiles.h). Informed estimates. */
const std::map<juce::String, GenreProfile>& archetypes()
{
    static const std::map<juce::String, GenreProfile> table = []
    {
        std::map<juce::String, GenreProfile> t;
        const std::pair<const char*, const char*> builtIns[] = {
            { "edm", "EDM / Big Room / Future Bass" }, { "trap", "Hip-Hop / Trap" }, { "house", "House / Techno" },
            { "dnb", "Drum & Bass / Dubstep" },         { "pop", "Pop" },            { "rock", "Rock / Metal" },
            { "acoustic", "Acoustic / Jazz / Folk" },   { "lofi", "Lo-fi / Chill" },  { "rage", "Rage" },
            { "digicore", "Digicore" },                 { "trapmetal", "Trap Metal" }, { "psycore", "Psycore" },
            { "psybient", "Psybient" },
        };
        for (auto& b : builtIns)
            if (auto* p = findPreset (b.second))
                t[b.first] = *p;

        //            id                 sub        lowBass    upperBass  lowMid     side    crest      std   rumble
        //            tip
        //            mixLufs     bassToMix     peakVsMix    crest
        const std::pair<const char*, GenreProfile> extra[] = {
            { "plugg",     { "Plugg",     { 6, 13 }, { 2, 8 },  { 0, 6 },  { -1, 4 }, -18.0, { 4, 9 },  4.5, -6.0,
                             "Plugg is soft and bouncy: a clean, sine-like 808 with long glides under airy bells and pads. Don't over-compress - the space is the sound.",
                             { { -9, -6 }, { -5, -2 }, { -3, 1 }, { 3.5, 8 }, {} } } },
            { "drill",     { "Drill",     { 8, 15 }, { 3, 10 }, { -1, 5 }, { -2, 3 }, -20.0, { 3, 8 },  4.5, -6.0,
                             "Drill lives on sliding 808s: check the low end on several notes, keep the 808 mono and duck its upper harmonics under the vocal.",
                             { { -8, -5 }, { -4, -1 }, { -2.5, 1.5 }, { 3, 7 }, {} } } },
            { "phonk",     { "Phonk",     { 6, 13 }, { 4, 11 }, { 2, 8 },  { 0, 5 },  -16.0, { 3, 7 },  4.5, -6.0,
                             "Phonk is meant to be loud and dirty: saturate or clip the 808 on its own bus (not the master) and keep cowbells from piercing at 2-4 kHz.",
                             { { -6, -3 }, { -5, -1.5 }, { -2, 2.5 }, { 2.5, 6 }, {} } } },
            { "hyper",     { "Hyperpop",  { 4, 11 }, { 3, 9 },  { 1, 7 },  { 0, 5 },  -16.0, { 3, 9 },  5.0, -8.0,
                             "Clipping and distortion are part of the sound, but choose where it happens and keep the pitched vocal stack readable.",
                             { { -7, -3 }, { -7, -3 }, { -4, 1.5 }, { 3, 7 }, {} } } },
            { "crushed",   { "Crushed",   { 3, 10 }, { 2, 9 },  { 1, 8 },  { 0, 6 },  -14.0, { 2.5, 7 }, 5.0, -6.0,
                             "Bitcrushing and brickwall limiting are the aesthetic: apply them as effects by ear, then finish with a clean true-peak limiter.",
                             { { -8, -4 }, { -7, -3 }, { -3, 2 }, { 2.5, 6 }, {} } } },
            { "jerk",      { "Jerk",      { 5, 12 }, { 4, 11 }, { 2, 8 },  { 0, 5 },  -16.0, { 3, 7 },  4.5, -6.0,
                             "Snare-driven bounce over a bass that rattles the speakers: let it distort, but keep the snare above it.",
                             { { -6, -3 }, { -5, -1.5 }, { -2, 2.5 }, { 2.5, 6 }, {} } } },
            { "boombap",   { "Boom bap",  { 1, 8 },  { 3, 9 },  { 1, 7 },  { 0, 5 },  -16.0, { 6, 12 }, 5.0, -8.0,
                             "Sampled drums and bass with real dynamics: keep the kick's punch, glue gently, don't chase trap-level sub.",
                             { { -11, -8 }, { -7, -3.5 }, { -5, -1 }, { 5, 10 }, {} } } },
            { "cloud",     { "Cloud rap", { 4, 11 }, { 2, 8 },  { 1, 7 },  { 0, 5 },  -14.0, { 4, 10 }, 5.0, -8.0,
                             "Hazy, reverb-soaked beats: control the reverb build-up at 150-400 Hz and keep the 808 under the haze, not inside it.",
                             { { -11, -7 }, { -6, -3 }, { -4, 0.5 }, { 3.5, 8 }, {} } } },
            { "harddance", { "Hard dance", { 3, 9 }, { 6, 12 }, { 2, 8 },  { 0, 5 },  -22.0, { 4, 8 },  3.0, -8.0,
                             "The distorted, tuned kick is the bass instrument: keep it mono and leave room for its tail between hits.",
                             { { -6, -3 }, { -5, -2 }, { -3, 1 }, { 3.5, 7 }, {} } } },
            { "rnb",       { "R&B",       { 4, 11 }, { 3, 9 },  { 1, 6 },  { 0, 4 },  -16.0, { 5, 10 }, 4.5, -8.0,
                             "Smooth low end under a lead vocal: keep the bass warm and controlled and de-mud 200-400 Hz around the vocal.",
                             { { -11, -8 }, { -6.5, -3 }, { -5, -1 }, { 4.5, 9 }, {} } } },
            { "metal",     { "Metal",     { 0, 7 },  { 2, 8 },  { 1, 7 },  { 0, 5 },  -14.0, { 4, 9 },  4.0, -10.0,
                             "Kick, bass guitar and down-tuned guitars crowd 60-250 Hz: let the kick own the sub and high-pass the guitars.",
                             { { -8, -5.5 }, { -8, -4.5 }, { -8, -3 }, { 4.5, 9 }, {} } } },
            { "classical", { "Classical", { -8, 2 }, { -2, 5 }, { 0, 6 },  { 0, 5 },  -8.0,  { 8, 16 }, 7.0, -10.0,
                             "Preserve dynamics and natural tone: control only real problems (rumble, hall boom), no loudness chasing.",
                             { { -23, -14 }, { -14, -7 }, { -14, -4 }, { 8, 16 }, {} } } },
            { "latin",     { "Latin urban", { 5, 12 }, { 3, 10 }, { 0, 6 }, { -1, 4 }, -18.0, { 4, 9 }, 4.0, -8.0,
                             "Dembow drives everything: keep the kick and 808 tight and mono, the percussion bright and the vocal on top.",
                             { { -8, -5 }, { -5, -2 }, { -3, 1 }, { 3.5, 8 }, {} } } },
            { "afro",      { "Afro",      { 4, 11 }, { 3, 10 }, { 0, 6 },  { -1, 4 }, -18.0, { 4, 9 },  4.0, -8.0,
                             "Percussion-driven groove over a deep bass: keep the percussion crisp and the low end mono.",
                             { { -9, -6 }, { -5, -2 }, { -3, 1 }, { 3.5, 8 }, {} } } },
            { "funkbr",    { "Funk BR",   { 6, 13 }, { 4, 11 }, { 1, 7 },  { 0, 5 },  -16.0, { 3, 7 },  4.5, -6.0,
                             "Loud and saturated by tradition: push the bass, but keep the vocal chant readable and the deepest sub controlled.",
                             { { -6, -3 }, { -5, -1.5 }, { -2, 2.5 }, { 2.5, 6 }, {} } } },
            { "ambient",   { "Ambient",   { -2, 7 }, { 0, 6 },  { 0, 6 },  { 0, 5 },  -10.0, { 6, 14 }, 6.0, -10.0,
                             "Space and dynamics come first: control reverb tails piling up at 100-300 Hz, keep sub drones mono, don't limit hard.",
                             { { -20, -12 }, { -12, -5 }, { -10, -2 }, { 6, 14 }, {} } } },
            { "trance",    { "Trance",    { 4, 10 }, { 4, 10 }, { 0, 5 },  { -1, 4 }, -22.0, { 4, 9 },  3.0, -8.0,
                             "Kick and rolling bass share the bottom: short kick, bass between kicks and mono, supersaws above 200 Hz.",
                             { { -8, -5 }, { -6, -3 }, { -4, 0.5 }, { 4, 8.5 }, {} } } },
            { "garage",    { "UK garage", { 6, 13 }, { 3, 9 },  { 0, 6 },  { -1, 4 }, -20.0, { 4, 9 },  4.0, -8.0,
                             "Swung drums over sub bass: keep the sub clean and mono and make sure the bassline reads on small speakers.",
                             { { -8, -5 }, { -5, -2 }, { -3, 1 }, { 3.5, 8 }, {} } } },
            { "reggae",    { "Reggae",    { 5, 12 }, { 4, 10 }, { 0, 6 },  { -1, 4 }, -18.0, { 5, 10 }, 4.5, -8.0,
                             "Bass is the lead instrument: keep it round and mono and let the riddim breathe.",
                             { { -10, -7 }, { -5, -2 }, { -4, 0 }, { 4, 9 }, {} } } },
        };
        for (auto& e : extra)
            t[e.first] = e.second;
        return t;
    }();
    return table;
}

void shift (Range& r, double d) noexcept { r.lo += d; r.hi += d; }

GenreProfile buildProfile (const GenreProfile& base, const GenreEntry& e, const juce::String& groupNote)
{
    GenreProfile p = base;
    p.name = e.name;

    if (! e.alias)
    {
        shift (p.bass.mixLufs, e.loud);
        p.bass.mixLufs.hi = juce::jmin (p.bass.mixLufs.hi, -3.5); // louder than this is a square wave
        p.bass.mixLufs.lo = juce::jmin (p.bass.mixLufs.lo, p.bass.mixLufs.hi - 1.5);

        shift (p.sub, e.sub);
        shift (p.lowBass, e.sub * 0.6);
        shift (p.bass.bassToMix, e.sub * 0.5);
        p.bass.bassToMix.hi = juce::jmin (p.bass.bassToMix.hi, -0.3); // the bass can't be louder than the song
        p.bass.bassToMix.lo = juce::jmin (p.bass.bassToMix.lo, p.bass.bassToMix.hi - 1.0);

        for (auto* r : { &p.crest, &p.bass.crest })
        {
            shift (*r, e.crest);
            r->lo = juce::jmax (1.0, r->lo);
            r->hi = juce::jmax (r->lo + 2.0, r->hi);
        }
    }

    juce::String tip;
    if (e.alias)
        tip = base.tip + (e.note.isNotEmpty() ? " " + e.note : juce::String());
    else if (e.note.isNotEmpty())
        tip = e.note + (groupNote.isNotEmpty() && e.note.length() < 160 && ! groupNote.startsWith (e.note) ? " " + groupNote : juce::String());
    else
        tip = groupNote.isNotEmpty() ? groupNote : base.tip;
    if (e.refs.isNotEmpty())
        tip << " Reference artists: " << e.refs << ".";
    p.tip = tip.trim();
    return p;
}

juce::StringArray splitFields (const juce::String& line)
{
    juce::StringArray f;
    f.addTokens (line, "|", {});
    for (auto& s : f)
        s = s.trim();
    return f;
}
} // namespace

//==============================================================================
const GenreProfile* archetypeProfile (const juce::String& id)
{
    const auto& t = archetypes();
    const auto it = t.find (id.trim().toLowerCase());
    return it != t.end() ? &it->second : nullptr;
}

juce::StringArray archetypeIds()
{
    juce::StringArray ids;
    for (auto& a : archetypes())
        ids.add (a.first);
    return ids;
}

GenreLibrary GenreLibrary::parse (const juce::StringArray& files)
{
    GenreLibrary lib;
    juce::String archetype, note; // the current style's, inherited by its genres
    size_t fam = 0, grp = 0;      // the current family (in lib.fams) and group (in its groups)

    // the entry called 'name' in a list of families / groups / styles, added if it isn't there yet
    auto openIn = [] (auto& list, const juce::String& name)
    {
        for (size_t i = 0; i < list.size(); ++i)
            if (list[i].name == name)
                return i;
        list.push_back ({});
        list.back().name = name;
        return list.size() - 1;
    };
    auto currentFamily = [&]() -> GenreFamily&
    {
        if (lib.fams.empty())
            fam = openIn (lib.fams, "Other");
        return lib.fams[fam];
    };
    auto currentGroup = [&]() -> GenreGroup&
    {
        auto& f = currentFamily();
        if (f.groups.empty())
            grp = openIn (f.groups, f.name);
        return f.groups[grp];
    };

    for (const auto& text : files)
    {
        juce::StringArray lines;
        lines.addLines (text);
        for (int ln = 0; ln < lines.size(); ++ln)
        {
            const auto line = lines[ln].trim();
            if (line.isEmpty())
                continue;
            // comments: "#" followed by a space, another "#" or nothing ("#chugg" is a genre)
            if (line[0] == '#' && (line.length() == 1 || line[1] == ' ' || line[1] == '#'))
                continue;

            if (line.startsWith ("FAMILY:"))
            {
                fam = openIn (lib.fams, line.fromFirstOccurrenceOf ("FAMILY:", false, false).trim());
                grp = 0;
                archetype = note = {};
                continue;
            }
            if (line.startsWith ("GROUP:"))
            {
                grp = openIn (currentFamily().groups, line.fromFirstOccurrenceOf ("GROUP:", false, false).trim());
                archetype = note = {};
                continue;
            }
            if (line.startsWith ("STYLE:"))
            {
                const auto f = splitFields (line.fromFirstOccurrenceOf ("STYLE:", false, false));
                auto& g = currentGroup();
                g.styles.push_back ({ f[0], {} });
                archetype = f[1];
                note = f[2];
                if (archetype.isNotEmpty() && archetypeProfile (archetype) == nullptr)
                    lib.issues.add ("unknown archetype '" + archetype + "' for style " + f[0]);
                continue;
            }

            const auto f = splitFields (line);
            GenreEntry e;
            e.name = f[0];
            if (e.name.isEmpty())
                continue;
            if (lib.byName.count (e.name.toLowerCase()) > 0)
            {
                lib.issues.add ("duplicate genre '" + e.name + "'");
                continue;
            }
            auto& group = currentGroup();
            if (group.styles.empty())
                group.styles.push_back ({ group.name, {} });

            e.family = currentFamily().name;
            e.group = group.name;
            e.style = group.styles.back().name;
            e.archetype = f[1].isNotEmpty() ? f[1] : archetype;
            juce::StringArray offs;
            offs.addTokens (f[2], " \t", {});
            offs.removeEmptyStrings();
            e.loud = offs.size() > 0 ? offs[0].getDoubleValue() : 0.0;
            e.sub = offs.size() > 1 ? offs[1].getDoubleValue() : 0.0;
            e.crest = offs.size() > 2 ? offs[2].getDoubleValue() : 0.0;
            e.note = f[3];
            e.refs = f[4];

            const GenreProfile* base = nullptr;
            if (e.archetype.startsWith ("="))
            {
                e.alias = true;
                base = findPreset (e.archetype.substring (1).trim());
                if (base == nullptr)
                    lib.issues.add ("'" + e.name + "': unknown preset " + e.archetype);
            }
            else
            {
                base = archetypeProfile (e.archetype);
                if (base == nullptr)
                    lib.issues.add ("'" + e.name + "': unknown archetype '" + e.archetype + "'");
            }
            if (base == nullptr)
                continue;

            e.profile = buildProfile (*base, e, note);
            lib.byName[e.name.toLowerCase()] = (int) lib.all.size();
            group.styles.back().entries.push_back ((int) lib.all.size());
            lib.all.push_back (std::move (e));
        }
    }

    // drop what ended up empty (e.g. a style whose genres all failed)
    auto drop = [] (auto& list, auto isEmpty) { list.erase (std::remove_if (list.begin(), list.end(), isEmpty), list.end()); };
    for (auto& f : lib.fams)
    {
        for (auto& g : f.groups)
            drop (g.styles, [] (const GenreStyle& s) { return s.entries.empty(); });
        drop (f.groups, [] (const GenreGroup& g) { return g.styles.empty(); });
    }
    drop (lib.fams, [] (const GenreFamily& f) { return f.groups.empty(); });
    return lib;
}

const GenreLibrary& GenreLibrary::get()
{
    static const GenreLibrary lib = []
    {
        std::vector<std::pair<juce::String, juce::String>> files;
        for (int i = 0; i < AudioColorAssets::namedResourceListSize; ++i)
        {
            const juce::String original (AudioColorAssets::originalFilenames[i]);
            if (! (original.startsWith ("genres_") && original.endsWithIgnoreCase (".txt")))
                continue;
            int size = 0;
            if (const auto* data = AudioColorAssets::getNamedResource (AudioColorAssets::namedResourceList[i], size))
                files.push_back ({ original, juce::String::fromUTF8 (data, size) });
        }
        std::sort (files.begin(), files.end(), [] (const auto& a, const auto& b) { return a.first < b.first; });
        juce::StringArray texts;
        for (auto& f : files)
            texts.add (f.second);
        return parse (texts);
    }();
    return lib;
}

const GenreEntry* GenreLibrary::find (const juce::String& name) const
{
    const auto it = byName.find (name.trim().toLowerCase());
    return it != byName.end() ? &all[(size_t) it->second] : nullptr;
}

const GenreProfile* findGenre (const juce::String& name)
{
    if (const auto* e = GenreLibrary::get().find (name))
        return &e->profile;
    return findPreset (name);
}
} // namespace coach
