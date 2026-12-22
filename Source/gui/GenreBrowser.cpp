#include "GenreBrowser.h"
#include <algorithm>
#include <array>
#include <limits>

namespace
{
const juce::String dot (juce::CharPointer_UTF8 ("  \xc2\xb7  "));

juce::Font nameFont()    { return theme::font (15.0f); }
juce::Font remarkFont()  { return theme::font (12.0f); }
juce::Font captionFont() { return theme::label (11.5f); }

/** "Psytrance (goa)" -> "Psytrance" and "(goa)": the remark is printed quieter. */
void splitRemark (const GenreBrowser::Item& item, juce::String& name, juce::String& remark)
{
    name = item.name;
    remark = {};
    const int open = item.name.lastIndexOfChar ('(');
    if (open > 2 && item.name.endsWithChar (')'))
    {
        name = item.name.substring (0, open).trimEnd();
        remark = item.name.substring (open);
    }
    if (item.detail.isNotEmpty())
        remark << (remark.isNotEmpty() ? "  " : "") << item.detail;
}

/** Lower case without accents, so "forro" finds "Forro" however it is spelled (independent of the
    computer's language settings). */
juce::String folded (const juce::String& s)
{
    // the plain letters behind U+00C0 ... U+017F
    static constexpr char plain[] = "aaaaaaaceeeeiiiidnoooooxouuuuyts"   // C0 - DF
                                    "aaaaaaaceeeeiiiidnooooo ouuuuyty"   // E0 - FF
                                    "aaaaaaccccccccddddeeeeeeeeeegggg"   // 100 - 11F
                                    "gggghhhhiiiiiiiiiiiijjkkklllllll"   // 120 - 13F
                                    "lllnnnnnnnnnoooooooorrrrrrssssss"   // 140 - 15F
                                    "ssttttttuuuuuuuuuuuuwwyyyzzzzzzs";  // 160 - 17F
    static_assert (sizeof (plain) == 6 * 32 + 1, "one letter per code point");

    juce::String out;
    out.preallocateBytes (s.getNumBytesAsUTF8());
    for (auto p = s.getCharPointer(); ! p.isEmpty();)
    {
        const auto c = p.getAndAdvance();
        out += c >= 0xc0 && c <= 0x17f ? (juce::juce_wchar) plain[(int) c - 0xc0] : juce::CharacterFunctions::toLowerCase (c);
    }
    return out;
}

juce::String rangeText (const coach::Range& r, int decimals, const juce::String& unit)
{
    auto num = [decimals] (double v) { return theme::num (v, std::abs (v - std::round (v)) < 0.05 ? 0 : decimals); };
    return num (r.lo) + " to " + num (r.hi) + " " + unit;
}
} // namespace

//==============================================================================
GenreBrowser::GenreBrowser()
{
    setOpaque (true); // (paints a frosted copy of the window; the view stops drawing what is under it)
    setWantsKeyboardFocus (true);

    search.setColour (juce::TextEditor::backgroundColourId, theme::bg);
    search.setColour (juce::TextEditor::outlineColourId, theme::edge);
    search.setColour (juce::TextEditor::focusedOutlineColourId, theme::cyan);
    search.setFont (theme::font (14.0f));
    search.setIndents (34, 0);
    search.setJustification (juce::Justification::centredLeft);
    search.setInputRestrictions (60);
    search.setSelectAllWhenFocused (true);
    search.onTextChange = [this] { searchChanged(); };
    search.addKeyListener (this);
    addAndMakeVisible (search);

    closeButton.getProperties().set ("noLed", true);
    closeButton.onClick = [this] { close(); };
    addAndMakeVisible (closeButton);

    viewport.setViewedComponent (&grid, false);
    viewport.setScrollBarsShown (true, false);
    viewport.setScrollBarThickness (10);
    addAndMakeVisible (viewport);
    setVisible (false);
}

GenreBrowser::~GenreBrowser()
{
    search.removeKeyListener (this);
}

juce::Colour GenreBrowser::familyColour (int family) noexcept
{
    static const juce::Colour colours[] = {
        juce::Colour (0xffff3d7f), // Hip-Hop & Rap
        juce::Colour (0xff00e5ff), // Electronic & Dance
        juce::Colour (0xffe07bff), // Pop, R&B & Soul
        juce::Colour (0xffff6a3d), // Rock & Metal
        juce::Colour (0xffffc400), // Latin & Caribbean
        juce::Colour (0xff3dff8f), // Africa & World
        juce::Colour (0xff5aa9ff), // Jazz, Blues & Country
        juce::Colour (0xffb9a2ff), // Classical & Soundtrack
    };
    return colours[(size_t) juce::jmax (0, family) % std::size (colours)];
}

GenreBrowser::Item GenreBrowser::genreItem (const coach::GenreEntry& e, const juce::String& detail)
{
    return { "preset:" + e.name, e.name, detail };
}

//==============================================================================
void GenreBrowser::open (Request r, juce::Component& host)
{
    setVisible (false);
    backdrop = theme::frostedCopy (host); // (taken while this is hidden)
    request = std::move (r);

    // ---- the pages ----
    pages.clear();
    auto count = [] (const std::vector<Section>& sections)
    {
        size_t n = 0;
        for (auto& s : sections)
            n += s.items.size();
        return (int) n;
    };
    if (count (request.own) > 0)
    {
        Page p;
        p.name = request.ownTitle;
        p.colour = theme::text;
        p.columns = 2; // song titles are long
        p.sections = request.own;
        p.count = count (p.sections);
        pages.push_back (std::move (p));
    }
    const auto& lib = coach::GenreLibrary::get();
    for (size_t i = 0; i < lib.families().size(); ++i)
    {
        Page p;
        p.name = lib.families()[i].name;
        p.colour = familyColour ((int) i);
        p.family = (int) i;
        p.count = lib.families()[i].numEntries();
        pages.push_back (std::move (p));
    }
    pageButtons.clear();
    for (size_t i = 0; i < pages.size(); ++i)
    {
        auto* b = pageButtons.add (new PageButton (pages[i].name, pages[i].count, pages[i].colour));
        b->setRadioGroupId (3001);
        b->setWantsKeyboardFocus (false); // typing keeps going to the search field
        b->onClick = [this, i] { showPage ((int) i); };
        addAndMakeVisible (b);
    }

    // ---- start where the current choice is ----
    marked = request.current;
    int startPage = 0;
    if (marked.startsWith ("preset:"))
    {
        const auto name = marked.fromFirstOccurrenceOf (":", false, false);
        const auto* e = lib.find (name);
        if (e == nullptr) // one of the original presets: the library has each of them under a genre's name
            for (auto& entry : lib.entries())
                if (e == nullptr && entry.alias && entry.archetype.fromFirstOccurrenceOf ("=", false, false).trim() == name)
                    e = &entry;
        if (e != nullptr)
        {
            marked = "preset:" + e->name;
            for (size_t i = 0; i < pages.size(); ++i)
                if (pages[i].family >= 0 && pages[i].name == e->family)
                {
                    startPage = (int) i;
                    const auto& groups = lib.families()[(size_t) pages[i].family].groups;
                    for (size_t g = 0; g < groups.size(); ++g)
                        if (groups[g].name == e->group)
                            pages[i].group = (int) g;
                }
        }
    }
    else
    {
        for (size_t i = 0; i < pages.size(); ++i)
            for (auto& s : pages[i].sections)
                for (auto& item : s.items)
                    if (item.key == marked)
                        startPage = (int) i;
    }

    setBounds (host.getLocalBounds());
    showPage (startPage);
    resized();
    for (int i = 0; i < (int) grid.items.size(); ++i)
        if (grid.items[(size_t) i].key == marked)
            reveal (i);
    grid.pointer = juce::Desktop::getMousePosition();
    setVisible (true);
    toFront (false);
    if (search.isShowing())
        search.grabKeyboardFocus();
}

void GenreBrowser::close()
{
    if (! isVisible())
        return;
    if (hasKeyboardFocus (true))
        giveAwayKeyboardFocus(); // the DAW's keys (space bar...) work again
    setVisible (false);
    backdrop = {};
    request = {};
}

void GenreBrowser::showPage (int newPage)
{
    search.setText ({}, false);
    shownSearch = {};
    page = juce::jlimit (0, juce::jmax (0, (int) pages.size() - 1), newPage);
    for (int i = 0; i < pageButtons.size(); ++i)
        pageButtons[i]->setToggleState (i == page, juce::dontSendNotification);
    rebuildTabs();
    rebuildGrid();
    repaint();
}

void GenreBrowser::showGroup (int group)
{
    if (pages.empty())
        return;
    pages[(size_t) page].group = juce::jlimit (0, juce::jmax (0, groupTabs.size() - 1), group);
    for (int i = 0; i < groupTabs.size(); ++i)
        groupTabs[i]->setToggleState (i == pages[(size_t) page].group, juce::dontSendNotification);
    rebuildGrid();
    repaint();
}

void GenreBrowser::rebuildTabs()
{
    groupTabs.clear();
    const bool searching = isSearching();
    for (auto* b : pageButtons)
        b->setAlpha (searching ? 0.55f : 1.0f);
    if (! pages.empty() && ! searching && pages[(size_t) page].family >= 0)
    {
        const auto& p = pages[(size_t) page];
        const auto& groups = coach::GenreLibrary::get().families()[(size_t) p.family].groups;
        for (size_t i = 0; i < groups.size(); ++i)
        {
            auto* t = groupTabs.add (new juce::TextButton (groups[i].name.toUpperCase()));
            t->getProperties().set ("tab", true);
            t->setRadioGroupId (3002);
            t->setWantsKeyboardFocus (false);
            t->setColour (juce::TextButton::buttonOnColourId, p.colour);
            t->setToggleState ((int) i == p.group, juce::dontSendNotification);
            t->onClick = [this, i] { showGroup ((int) i); };
            addAndMakeVisible (t);
        }
    }
    layOutTabs();
}

std::vector<GenreBrowser::Section> GenreBrowser::pageSections (const Page& p) const
{
    if (p.family < 0)
        return p.sections;

    std::vector<Section> sections;
    const auto& lib = coach::GenreLibrary::get();
    const auto& groups = lib.families()[(size_t) p.family].groups;
    if (groups.empty())
        return sections;
    const auto& group = groups[(size_t) juce::jlimit (0, (int) groups.size() - 1, p.group)];
    for (const auto& style : group.styles)
    {
        Section s;
        if (group.styles.size() > 1) // (a single caption would only repeat the tab)
            s.caption = style.name;
        for (int i : style.entries)
            s.items.push_back (genreItem (lib.entries()[(size_t) i]));
        sections.push_back (std::move (s));
    }
    return sections;
}

std::vector<GenreBrowser::Section> GenreBrowser::searchResults (const juce::String& query, juce::String& bestKey) const
{
    const auto text = folded (query.trim());
    juce::StringArray words;
    words.addTokens (text, " ", {});
    words.removeEmptyStrings();
    auto hasAll = [&words] (const juce::String& s)
    {
        for (auto& w : words)
            if (! s.contains (w))
                return false;
        return true;
    };
    // best matches first: that very name, a name that starts with it, a name with all the words, an artist
    enum Rank { exact = 0, starts, contains, artist, none };
    auto rankOf = [&] (const Item& item)
    {
        const auto name = folded (item.name + " " + item.detail);
        if (! hasAll (name))
            return none;
        juce::String plain, remark;
        splitRemark (item, plain, remark);
        return folded (plain) == text ? exact : name.startsWith (text) ? starts : contains;
    };

    const auto& lib = coach::GenreLibrary::get();
    std::vector<Section> results;
    int best = none;
    for (const auto& p : pages)
    {
        std::array<std::vector<Item>, none> found;
        auto add = [&] (const Item& item, int rank)
        {
            if (rank < best)
            {
                best = rank;
                bestKey = item.key;
            }
            found[(size_t) rank].push_back (item);
        };
        for (auto& s : p.sections)
            for (auto& item : s.items)
                if (const auto rank = rankOf (item); rank != none)
                    add (item, rank);
        if (p.family >= 0)
            for (auto& g : lib.families()[(size_t) p.family].groups)
                for (auto& style : g.styles)
                    for (int i : style.entries)
                    {
                        const auto& e = lib.entries()[(size_t) i];
                        if (const auto rank = rankOf (genreItem (e)); rank != none)
                        {
                            add (genreItem (e), rank);
                            continue;
                        }
                        juce::StringArray names;
                        names.addTokens (e.refs, ",", {});
                        for (auto& name : names)
                            if (hasAll (folded (name)))
                            {
                                add (genreItem (e, name.trim()), artist);
                                break;
                            }
                    }

        Section s;
        s.caption = p.name;
        s.colour = p.colour;
        for (auto& part : found)
            s.items.insert (s.items.end(), part.begin(), part.end());
        if (! s.items.empty())
            results.push_back (std::move (s));
    }
    return results;
}

void GenreBrowser::setSearch (const juce::String& text)
{
    search.setText (text, false);
    searchChanged();
}

void GenreBrowser::searchChanged()
{
    const auto text = search.getText().trim();
    if (text == shownSearch)
        return;
    shownSearch = text;
    rebuildTabs();
    rebuildGrid();
    repaint();
}

void GenreBrowser::rebuildGrid()
{
    if (pages.empty() || viewport.getWidth() <= 0)
        return;
    juce::String best;
    const auto& p = pages[(size_t) page];
    const auto sections = isSearching() ? searchResults (shownSearch, best) : pageSections (p);
    grid.setContent (sections, p.colour, isSearching() ? 4 : p.columns,
                     viewport.getWidth() - viewport.getScrollBarThickness() - 4, viewport.getHeight());
    viewport.setViewPosition (0, 0);
    if (best.isNotEmpty())
        for (int i = 0; i < (int) grid.items.size(); ++i)
            if (grid.items[(size_t) i].key == best)
            {
                grid.setHot (i); // Enter takes it
                reveal (i);
                break;
            }
}

void GenreBrowser::reveal (int item)
{
    const auto a = grid.areas[(size_t) item];
    const auto view = viewport.getViewArea();
    if (a.getY() < view.getY())
        viewport.setViewPosition (0, juce::jmax (0, a.getY() - Grid::captionH));
    else if (a.getBottom() > view.getBottom())
        viewport.setViewPosition (0, a.getBottom() - view.getHeight());
}

void GenreBrowser::pick (int item)
{
    if (! juce::isPositiveAndBelow (item, (int) grid.items.size()))
        return;
    const auto chosen = grid.items[(size_t) item];
    const auto callback = request.onPick;
    close();
    if (callback)
        callback (chosen);
}

//==============================================================================
bool GenreBrowser::keyPressed (const juce::KeyPress& k)
{
    return keyPressed (k, this);
}

bool GenreBrowser::keyPressed (const juce::KeyPress& k, juce::Component*)
{
    if (! isVisible())
        return false;
    searchChanged(); // (the field reports what was typed a moment later)
    if (k == juce::KeyPress::escapeKey)
    {
        if (isSearching())
            setSearch ({});
        else
            close();
        return true;
    }
    if (k == juce::KeyPress::returnKey)
    {
        pick (grid.hot);
        return true;
    }
    if (k == juce::KeyPress::upKey || k == juce::KeyPress::downKey)
    {
        moveHot (0, k == juce::KeyPress::downKey ? 1 : -1);
        return true;
    }
    if ((k == juce::KeyPress::leftKey || k == juce::KeyPress::rightKey) && ! isSearching()) // (else: the text cursor)
    {
        moveHot (k == juce::KeyPress::rightKey ? 1 : -1, 0);
        return true;
    }
    if ((k == juce::KeyPress::pageUpKey || k == juce::KeyPress::pageDownKey) && ! isSearching() && ! pages.empty())
    {
        const int n = (int) pages.size();
        showPage ((page + (k == juce::KeyPress::pageDownKey ? 1 : n - 1)) % n);
        return true;
    }
    return false;
}

void GenreBrowser::moveHot (int dx, int dy)
{
    if (grid.items.empty())
        return;
    int from = grid.hot;
    if (from < 0) // start at the current choice, or at the top
    {
        for (size_t i = 0; i < grid.items.size() && from < 0; ++i)
            if (grid.items[i].key == marked)
                from = (int) i;
        if (from < 0)
        {
            grid.setHot (0);
            viewport.setViewPosition (0, 0);
            return;
        }
    }

    const auto here = grid.areas[(size_t) from];
    int best = from;
    int bestDistance = std::numeric_limits<int>::max();
    for (int i = 0; i < (int) grid.areas.size(); ++i)
    {
        const auto a = grid.areas[(size_t) i];
        const int cx = (a.getX() - here.getX()) * dx, cy = (a.getY() - here.getY()) * dy;
        int distance;
        if (dy != 0)
        {
            if (a.getX() != here.getX() || cy <= 0)
                continue;
            distance = cy;
        }
        else
        {
            if (cx <= 0)
                continue;
            distance = cx * 1000 + std::abs (a.getY() - here.getY()); // the next column, then the nearest row
        }
        if (distance < bestDistance)
        {
            bestDistance = distance;
            best = i;
        }
    }
    grid.setHot (best);
    reveal (best);
}

void GenreBrowser::mouseDown (const juce::MouseEvent& e)
{
    if (! box.contains (e.getPosition()))
        close();
}

//==============================================================================
void GenreBrowser::resized()
{
    const auto b = getLocalBounds();
    box = b.withSizeKeepingCentre (juce::jmin (1250, b.getWidth() - 60), juce::jmin (780, b.getHeight() - 40));

    auto r = box.reduced (26, 18);
    auto header = r.removeFromTop (46);
    closeButton.setBounds (header.removeFromRight (92).withSizeKeepingCentre (92, 30));
    header.removeFromRight (12);
    search.setBounds (header.removeFromRight (300).withSizeKeepingCentre (300, 32));
    titleArea = header;
    r.removeFromTop (12);

    infoArea = r.removeFromBottom (112);
    r.removeFromBottom (14);

    auto nav = r.removeFromLeft (236);
    r.removeFromLeft (26);
    const int n = juce::jmax (1, pageButtons.size());
    const int pitch = juce::jmin (56, nav.getHeight() / n);
    for (auto* p : pageButtons)
        p->setBounds (nav.removeFromTop (pitch).withTrimmedBottom (6));

    headingArea = r.removeFromTop (36);
    r.removeFromTop (14);
    viewport.setBounds (r);
    layOutTabs();
    rebuildGrid();
}

void GenreBrowser::layOutTabs()
{
    if (groupTabs.isEmpty() || headingArea.isEmpty())
        return;
    // as wide as their names, shrunk together if the row is too short
    const auto font = theme::label (12.5f);
    std::vector<float> widths;
    float total = 0.0f;
    for (auto* t : groupTabs)
    {
        widths.push_back (juce::jmax (120.0f, theme::textWidth (font, t->getButtonText()) + 44.0f));
        total += widths.back() + 4.0f;
    }
    const float squeeze = juce::jmin (1.0f, (float) headingArea.getWidth() / total);
    float x = (float) headingArea.getX();
    for (int i = 0; i < groupTabs.size(); ++i)
    {
        const float w = widths[(size_t) i] * squeeze;
        groupTabs[i]->setBounds (juce::Rectangle<float> (x, (float) headingArea.getY(), w, (float) headingArea.getHeight()).toNearestInt());
        x += w + 4.0f * squeeze;
    }
}

void GenreBrowser::paint (juce::Graphics& g)
{
    ++paintsSoFar;
    theme::paintFrosted (g, getLocalBounds().toFloat(), backdrop);
    const auto card = box.toFloat();
    theme::cardShadow (g, card);
    {
        juce::Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (theme::chamfer (card, 12.0f));
        theme::drawPanel (g, card, {}, theme::cyan);
    }
    if (pages.empty())
        return;

    // ---- header ----
    auto t = titleArea.toFloat();
    g.setFont (theme::font (22.0f, true));
    g.setColour (theme::text);
    g.drawText (request.title, t.removeFromTop (28.0f), juce::Justification::centredLeft, true);
    g.setFont (theme::font (12.5f));
    g.setColour (theme::dim);
    g.drawText (request.subtitle, t, juce::Justification::centredLeft, true);

    // ---- between the families and the genres ----
    const auto colour = pages[(size_t) page].colour;
    const auto body = juce::Rectangle<float> ((float) headingArea.getX(), (float) headingArea.getBottom(),
                                              (float) headingArea.getWidth(), 1.0f);
    const bool searching = isSearching();
    g.setColour (searching ? theme::cyan.withAlpha (0.5f) : colour.withAlpha (0.5f));
    g.fillRect (body);
    if (searching || groupTabs.isEmpty())
    {
        juce::String heading = pages[(size_t) page].name;
        if (searching)
            heading = grid.items.empty() ? "Nothing found for \"" + search.getText().trim() + "\""
                                         : juce::String ((int) grid.items.size()) + (grid.items.size() == 1 ? " match" : " matches");
        g.setFont (theme::font (17.0f, true));
        g.setColour (searching ? theme::cyan : colour);
        g.drawText (heading, headingArea.toFloat().withTrimmedBottom (4.0f), juce::Justification::centredLeft, true);
    }

    paintInfo (g);
}

void GenreBrowser::paintInfo (juce::Graphics& g) const
{
    const auto area = infoArea.toFloat();
    theme::drawInset (g, area);

    // the genre under the mouse, else the current choice
    const Item* item = nullptr;
    bool isCurrent = false;
    if (juce::isPositiveAndBelow (grid.hot, (int) grid.items.size()))
        item = &grid.items[(size_t) grid.hot];
    Item current;
    if (item == nullptr && request.current.isNotEmpty())
    {
        for (auto& p : pages)
            for (auto& s : p.sections)
                for (auto& i : s.items)
                    if (i.key == request.current)
                        current = i;
        if (current.name.isEmpty() && request.current.startsWith ("preset:"))
            current = { request.current, request.current.fromFirstOccurrenceOf (":", false, false), {} };
        if (current.name.isNotEmpty())
        {
            item = &current;
            isCurrent = true;
        }
    }

    auto r = area.reduced (18.0f, 12.0f);
    if (item == nullptr)
    {
        g.setFont (theme::font (14.0f));
        g.setColour (theme::dim);
        g.drawText ("Point at a genre to see who makes it and what to aim for.", r, juce::Justification::centredLeft, true);
        return;
    }

    const auto genreName = item->key.startsWith ("preset:") ? item->key.fromFirstOccurrenceOf (":", false, false) : juce::String();
    const auto* e = genreName.isNotEmpty() ? coach::GenreLibrary::get().find (genreName) : nullptr;
    const auto* profile = e != nullptr ? &e->profile : genreName.isNotEmpty() ? coach::findPreset (genreName) : nullptr;
    auto colour = theme::text;
    if (e != nullptr)
    {
        const auto& fams = coach::GenreLibrary::get().families();
        for (size_t i = 0; i < fams.size(); ++i)
            if (fams[i].name == e->family)
                colour = familyColour ((int) i);
    }
    else if (profile != nullptr)
    {
        colour = theme::cyan;
    }

    // ---- left: what it is, and its targets ----
    auto left = r.removeFromLeft (r.getWidth() * 0.36f);
    r.removeFromLeft (24.0f);
    g.setColour (colour);
    g.fillRect (area.getX() + 6.0f, area.getY() + 12.0f, 3.0f, area.getHeight() - 24.0f);
    g.setFont (theme::font (19.0f, true));
    g.setColour (theme::text);
    g.drawText (item->name, left.removeFromTop (26.0f), juce::Justification::centredLeft, true);
    g.setFont (theme::font (12.5f));
    g.setColour (colour);
    juce::String where = e != nullptr ? e->group + (e->style.equalsIgnoreCase (e->group) ? juce::String() : dot + e->style)
                       : profile != nullptr ? juce::String ("Classic preset") : item->detail;
    if (isCurrent)
        where = "Current choice" + (where.isNotEmpty() ? dot + where : juce::String());
    g.drawText (where, left.removeFromTop (19.0f), juce::Justification::centredLeft, true);
    left.removeFromTop (5.0f);
    if (profile != nullptr)
    {
        const std::pair<const char*, juce::String> rows[] = {
            { "LOUDNESS", rangeText (profile->bass.mixLufs, 1, "LUFS") },
            { "BASS VS MIX", rangeText (profile->bass.bassToMix, 1, "LU") },
        };
        for (auto& row : rows)
        {
            auto line = left.removeFromTop (18.0f);
            g.setFont (theme::label (10.0f));
            g.setColour (theme::dim);
            g.drawText (row.first, line.removeFromLeft (96.0f), juce::Justification::centredLeft, false);
            g.setFont (theme::font (13.0f, true));
            g.setColour (theme::text);
            g.drawText (row.second, line, juce::Justification::centredLeft, true);
        }
    }

    // ---- right: who makes it, how to master it ----
    juce::AttributedString s;
    s.setWordWrap (juce::AttributedString::byWord);
    s.setLineSpacing (2.5f);
    if (profile != nullptr)
    {
        const auto tip = profile->tip.upToFirstOccurrenceOf (" Reference artists: ", false, false);
        if (e != nullptr && e->refs.isNotEmpty())
        {
            s.append ("LISTEN TO  ", theme::label (10.0f), theme::dim);
            s.append (e->refs + "\n", theme::font (13.5f, true), theme::text);
        }
        s.append ("MASTERING  ", theme::label (10.0f), theme::dim);
        s.append (tip, theme::font (13.0f), theme::text.withAlpha (0.8f));
    }
    else
    {
        s.append ("Measured from your own songs: exact targets instead of estimates.", theme::font (13.0f), theme::text.withAlpha (0.8f));
    }
    juce::TextLayout layout;
    layout.createLayout (s, r.getWidth());
    juce::Graphics::ScopedSaveState clip (g);
    g.reduceClipRegion (r.expanded (0.0f, 2.0f).toNearestInt());
    layout.draw (g, r.withHeight (juce::jmax (r.getHeight(), layout.getHeight())));
}

//==============================================================================
void GenreBrowser::SearchField::paintOverChildren (juce::Graphics& g)
{
    juce::TextEditor::paintOverChildren (g);
    const auto c = juce::Rectangle<float> (12.0f, (float) getHeight() * 0.5f - 6.5f, 10.0f, 10.0f);
    g.setColour (theme::cyan.withAlpha (0.85f));
    g.drawEllipse (c, 1.6f);
    g.drawLine (c.getRight() - 1.2f, c.getBottom() - 1.2f, c.getRight() + 3.6f, c.getBottom() + 3.6f, 2.0f);
    if (isEmpty())
    {
        g.setFont (getFont());
        g.setColour (theme::dim);
        g.drawText ("Search genres or artists", getLocalBounds().withTrimmedLeft (38), juce::Justification::centredLeft, true);
    }
}

//==============================================================================
void GenreBrowser::PageButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    const bool on = getToggleState();
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    const auto shape = theme::chamfer (r, 8.0f);
    g.setGradientFill (juce::ColourGradient (on ? theme::capTop.interpolatedWith (colour, 0.28f) : theme::panelHi.brighter (highlighted ? 0.10f : 0.03f),
                                             0.0f, r.getY(),
                                             on ? theme::capBottom.interpolatedWith (colour, 0.16f) : theme::panel.brighter (highlighted ? 0.06f : 0.0f),
                                             0.0f, r.getBottom(), false));
    g.fillPath (shape);
    g.setColour (on ? colour.withAlpha (0.9f) : highlighted ? colour.withAlpha (0.5f) : theme::edge);
    g.strokePath (shape, juce::PathStrokeType (on ? 1.4f : 1.0f));
    g.setColour (colour.withAlpha (on ? 1.0f : 0.75f));
    g.fillRect (r.getX() + 9.0f, r.getY() + 11.0f, 4.0f, r.getHeight() - 22.0f);

    auto t = r.withTrimmedLeft (24.0f).withTrimmedRight (12.0f).translated (0.0f, down ? 1.0f : 0.0f);
    g.setFont (theme::mono (12.0f));
    g.setColour (on ? colour.brighter (0.4f) : theme::dim);
    g.drawText (juce::String (count), t.removeFromRight (32.0f), juce::Justification::centredRight, false);
    g.setFont (theme::font (15.5f, true));
    g.setColour (on || highlighted ? theme::text : theme::text.withAlpha (0.82f));
    g.drawFittedText (getName(), t.toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
}

//==============================================================================
void GenreBrowser::Grid::clear()
{
    items.clear();
    areas.clear();
    captions.clear();
    contentH = 0;
}

void GenreBrowser::Grid::addCaption (const Section& s, juce::Rectangle<int> area, bool continued)
{
    captions.push_back ({ area.withHeight (captionH), s.caption + (continued ? " (cont.)" : ""), s.colour.isTransparent() ? colour : s.colour });
}

void GenreBrowser::Grid::layOutSideBySide (const std::vector<Section>& sections)
{
    clear();
    const int n = (int) sections.size();
    std::vector<int> cols ((size_t) n, 1);
    auto rows = [&] (int i) { const int c = cols[(size_t) i]; return ((int) sections[(size_t) i].items.size() + c - 1) / c; };
    for (int spare = columns - n; spare > 0; --spare)
    {
        int tallest = 0;
        for (int i = 1; i < n; ++i)
            if (rows (i) > rows (tallest))
                tallest = i;
        if (rows (tallest) <= 3)
            break; // three rows are short enough
        ++cols[(size_t) tallest];
    }

    int col = 0;
    for (int i = 0; i < n; ++i)
    {
        const auto& s = sections[(size_t) i];
        const int last = col + cols[(size_t) i] - 1, perColumn = juce::jmax (1, rows (i));
        const int top = s.caption.isNotEmpty() ? captionH : 0;
        if (top > 0)
            addCaption (s, { columnX (col), 0, columnX (last) + columnW - columnX (col), captionH }, false);
        for (int k = 0; k < (int) s.items.size(); ++k)
        {
            items.push_back (s.items[(size_t) k]);
            areas.push_back ({ columnX (col + k / perColumn), top + (k % perColumn) * rowH, columnW, rowH });
        }
        contentH = juce::jmax (contentH, top + perColumn * rowH);
        col = last + 1;
    }
}

void GenreBrowser::Grid::layOutStacked (const std::vector<Section>& sections)
{
    clear();
    std::vector<int> heights ((size_t) columns, 0);
    for (const auto& s : sections)
    {
        const auto col = (int) (std::min_element (heights.begin(), heights.end()) - heights.begin());
        int y = heights[(size_t) col];
        if (y > 0)
            y += blockGap;
        if (s.caption.isNotEmpty())
        {
            addCaption (s, { columnX (col), y, columnW, captionH }, false);
            y += captionH;
        }
        for (const auto& item : s.items)
        {
            items.push_back (item);
            areas.push_back ({ columnX (col), y, columnW, rowH });
            y += rowH;
        }
        heights[(size_t) col] = y;
        contentH = juce::jmax (contentH, y);
    }
}

bool GenreBrowser::Grid::layOutBroken (const std::vector<Section>& sections, int limit)
{
    clear();
    int col = 0, y = 0;
    for (const auto& s : sections)
    {
        const int top = s.caption.isNotEmpty() ? captionH : 0;
        const int start = top + rowH * juce::jmin (2, (int) s.items.size()); // a caption never stands alone at the foot
        if (y > 0)
            y += blockGap;
        if (y + start > limit)
        {
            ++col;
            y = 0;
        }
        if (col >= columns || start > limit)
            return false;
        if (top > 0)
            addCaption (s, { columnX (col), y, columnW, captionH }, false);
        y += top;
        for (const auto& item : s.items)
        {
            if (y + rowH > limit)
            {
                if (++col >= columns)
                    return false;
                if (top > 0)
                    addCaption (s, { columnX (col), 0, columnW, captionH }, true);
                y = top;
            }
            items.push_back (item);
            areas.push_back ({ columnX (col), y, columnW, rowH });
            y += rowH;
            contentH = juce::jmax (contentH, y);
        }
    }
    return true;
}

void GenreBrowser::Grid::setContent (const std::vector<Section>& all, juce::Colour pageColour, int numColumns, int width, int visibleHeight)
{
    colour = pageColour;
    hot = -1;
    columns = juce::jmax (1, numColumns);
    columnW = juce::jmax (40, (width - (columns - 1) * columnGap) / columns);
    clear();

    std::vector<Section> sections;
    int entries = 0;
    for (auto& s : all)
        if (! s.items.empty())
        {
            sections.push_back (s);
            entries += (int) s.items.size();
        }

    for (rowH = maxRowH; rowH >= minRowH; --rowH)
    {
        if ((int) sections.size() > columns)
            layOutStacked (sections);
        else if (! sections.empty())
            layOutSideBySide (sections);
        if (contentH <= visibleHeight)
            break;
    }
    if (contentH > visibleHeight) // still too tall: the shortest columns that hold everything
    {
        rowH = maxRowH;
        const int total = entries * rowH + (int) sections.size() * (captionH + blockGap);
        for (int limit = juce::jmax (captionH + 2 * rowH, total / columns); ! layOutBroken (sections, limit); limit += rowH / 4)
        {
        }
    }

    setSize (juce::jmax (1, width), juce::jmax (contentH, 1));
    repaint();
}

bool GenreBrowser::Grid::pointerMoved (const juce::MouseEvent& e)
{
    const auto now = e.getScreenPosition();
    const bool moved = now != pointer;
    pointer = now;
    return moved;
}

int GenreBrowser::Grid::itemAt (juce::Point<int> p) const
{
    for (size_t i = 0; i < areas.size(); ++i)
        if (areas[i].contains (p))
            return (int) i;
    return -1;
}

void GenreBrowser::Grid::setHot (int item)
{
    if (item == hot)
        return;
    for (int i : { hot, item })
        if (juce::isPositiveAndBelow (i, (int) areas.size()))
            repaint (areas[(size_t) i].expanded (4, 1));
    hot = item;
    setMouseCursor (hot >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    owner.repaint (owner.infoArea);
}

void GenreBrowser::Grid::mouseUp (const juce::MouseEvent& e)
{
    const int i = itemAt (e.getPosition());
    if (i >= 0 && e.mods.isLeftButtonDown() && i == itemAt (e.getMouseDownPosition()))
        owner.pick (i);
}

void GenreBrowser::Grid::paintItem (juce::Graphics& g, int index) const
{
    const auto& item = items[(size_t) index];
    const auto r = areas[(size_t) index].toFloat();
    const bool isHot = index == hot, isCurrent = item.key == owner.marked;
    const auto shape = theme::chamfer (r.reduced (0.0f, 1.0f), 5.0f);
    if (isHot || isCurrent)
    {
        g.setColour (colour.withAlpha (isHot ? 0.24f : 0.12f));
        g.fillPath (shape);
        g.setColour (colour.withAlpha (isHot ? 0.9f : 0.55f));
        g.strokePath (shape, juce::PathStrokeType (1.0f));
    }

    juce::String name, remark;
    splitRemark (item, name, remark);
    auto t = r.withTrimmedLeft (10.0f).withTrimmedRight (6.0f);
    if (isCurrent)
    {
        g.setColour (colour.brighter (0.3f));
        theme::diamond (g, { t.getX() + 4.0f, t.getCentreY() }, 4.0f);
        t.removeFromLeft (15.0f);
    }
    const auto font = nameFont();
    const float nameW = theme::textWidth (font, name) + 2.0f;
    g.setFont (font);
    g.setColour (isHot ? juce::Colours::white : isCurrent ? colour.brighter (0.55f) : theme::text.withAlpha (0.94f));
    g.drawText (name, t.removeFromLeft (juce::jmin (nameW, t.getWidth())), juce::Justification::centredLeft, true);
    if (remark.isNotEmpty() && t.getWidth() > 30.0f)
    {
        g.setFont (remarkFont());
        g.setColour (theme::dim.withAlpha (isHot ? 1.0f : 0.85f));
        g.drawText (remark, t.withTrimmedLeft (6.0f).translated (0.0f, 1.0f), juce::Justification::centredLeft, true);
    }
}

void GenreBrowser::Grid::paint (juce::Graphics& g)
{
    const auto clip = g.getClipBounds();
    for (const auto& c : captions)
        if (c.area.intersects (clip))
        {
            const auto a = c.area.toFloat();
            g.setFont (captionFont());
            g.setColour (c.colour);
            g.drawText (c.text.toUpperCase(), a.withTrimmedLeft (10.0f).withTrimmedBottom (8.0f), juce::Justification::centredLeft, true);
            g.setColour (c.colour.withAlpha (0.35f));
            g.fillRect (a.getX(), a.getBottom() - 6.0f, a.getWidth(), 1.0f);
        }
    for (int i = 0; i < (int) items.size(); ++i)
        if (areas[(size_t) i].intersects (clip))
            paintItem (g, i);
}
