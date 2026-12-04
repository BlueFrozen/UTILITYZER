#pragma once

#include "GenreProfiles.h"
#include <map>
#include <vector>

/** The genre library: hundreds of genres and subgenres grouped by family, each with low-end and
    loudness targets, a mastering note and reference artists.

    Every genre is an archetype profile (trap, plugg, drill, house, metal ...) adjusted by a few
    offsets (loudness, sub, low-end crest), so the numbers stay consistent between related styles.
    The data lives in Resources/Genres/genres_*.txt (embedded); see GENRES.md for the method and
    the sources. Like the presets, every number is an informed estimate - capture real songs of a
    genre for exact targets. */
namespace coach
{
struct GenreEntry
{
    juce::String name, family, section, group, archetype, note, refs;
    double loud = 0.0, sub = 0.0, crest = 0.0; // offsets from the archetype
    bool alias = false;                          // reuses a built-in preset unchanged
    GenreProfile profile;                        // ready to use (name, targets, tip)
};

struct GenreGroup
{
    juce::String name;
    juce::String section;     // heading inside the family ("Underground", "Classic & regional"...), may be empty
    std::vector<int> entries; // indices into GenreLibrary::entries()
};

struct GenreFamily
{
    juce::String name;
    std::vector<GenreGroup> groups;
};

class GenreLibrary
{
public:
    /** The embedded library, parsed once. */
    static const GenreLibrary& get();

    /** Parses library text; several files are read in order. "FAMILY: name" opens a family (a name
        used again continues the same family, so a family can span files), "SECTION: name" a heading
        for the groups after it, "GROUP: name | archetype | note" a group, any other line a genre. */
    static GenreLibrary parse (const juce::StringArray& files);

    const std::vector<GenreEntry>& entries() const noexcept { return all; }
    const std::vector<GenreFamily>& families() const noexcept { return fams; }
    const juce::StringArray& problems() const noexcept { return issues; }

    /** Case-insensitive lookup by genre name. */
    const GenreEntry* find (const juce::String& name) const;

private:
    std::vector<GenreEntry> all;
    std::vector<GenreFamily> fams;
    std::map<juce::String, int> byName; // lower-case name -> index
    juce::StringArray issues;
};

/** Base profile of an archetype id ("trap", "plugg", "drill" ...), or nullptr. */
const GenreProfile* archetypeProfile (const juce::String& id);
juce::StringArray archetypeIds();

/** Any genre by name: the library first, then the built-in presets (old sessions). */
const GenreProfile* findGenre (const juce::String& name);
} // namespace coach
