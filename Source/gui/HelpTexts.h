#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

/** Detailed explanations behind the hover help: what a control does, how the algorithm works and
    what it affects. Controls point to an entry with the component property "help" (an id). */
namespace help
{
struct Entry
{
    const char* id;
    const char* title;
    const char* body; // paragraphs separated by blank lines; "## " starts a section heading
};

/** nullptr if there is no entry. */
const Entry* find (const juce::String& id);

/** Tags a control (and through it, the hover bubble) with an entry. */
inline void tag (juce::Component& c, const char* id) { c.getProperties().set ("help", juce::String (id)); }

/** Components that explain different areas of themselves implement this (the panel decides
    from where the mouse is). The bubble then follows the mouse instead of the component. */
struct Source
{
    virtual ~Source() = default;
    virtual juce::String getHelpId (juce::Point<int> localMousePosition) = 0;
};

/** Areas of a panel that point at different entries, collected while the panel paints. */
struct RegionMap
{
    void clear() { regions.clear(); }
    void add (juce::Rectangle<float> area, const char* id) { regions.push_back ({ area, id }); }

    juce::String find (juce::Point<int> p, const char* fallback) const
    {
        for (const auto& r : regions)
            if (r.area.contains (p.toFloat()))
                return r.id;
        return fallback;
    }

private:
    struct Region { juce::Rectangle<float> area; const char* id; };
    std::vector<Region> regions;
};
} // namespace help
