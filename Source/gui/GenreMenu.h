#pragma once

#include "../coach/GenreTaxonomy.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace genremenu
{
/** Adds the genre library to a menu as nested submenus: family > group > genre, with the family's
    sections ("Underground", "Classic & regional"...) as headings between its groups (a family with
    a single group lists its genres directly). Every genre gets the next id; onItem (id, name) lets
    the caller remember what the id stands for. */
template <typename OnItem>
void addLibrary (juce::PopupMenu& root, int& nextId, OnItem&& onItem)
{
    const auto& lib = coach::GenreLibrary::get();
    for (const auto& fam : lib.families())
    {
        juce::PopupMenu famMenu;
        const bool flat = fam.groups.size() == 1;
        int count = 0;
        juce::String section;
        for (const auto& grp : fam.groups)
        {
            if (! flat && grp.section.isNotEmpty() && grp.section != section)
                famMenu.addSectionHeader (grp.section);
            section = grp.section;
            juce::PopupMenu grpMenu;
            auto& into = flat ? famMenu : grpMenu;
            for (int idx : grp.entries)
            {
                const auto& e = lib.entries()[(size_t) idx];
                const int id = nextId++;
                into.addItem (id, e.name);
                onItem (id, e.name);
            }
            count += (int) grp.entries.size();
            if (! flat)
                famMenu.addSubMenu (grp.name + "  (" + juce::String ((int) grp.entries.size()) + ")", grpMenu);
        }
        root.addSubMenu (fam.name + "  (" + juce::String (count) + ")", famMenu);
    }
}
} // namespace genremenu
