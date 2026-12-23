#pragma once

#include "Theme.h"
#include "../coach/GenreTaxonomy.h"
#include <functional>
#include <vector>

/** The genre library on one readable page over the window: the big families on the left ("Hip-Hop &
    Rap", "Rock & Metal"...), a family's few big groups as tabs, and every genre of the group at
    once, in columns under small captions - no nested menus. The strip at the bottom explains the
    genre under the mouse (who makes it, what to aim for, how to master it). Typing searches genres
    and artists in the whole library; arrow keys and Enter work too. Esc, CLOSE or a click outside
    leaves everything as it was. */
class GenreBrowser : public juce::Component,
                     private juce::KeyListener
{
public:
    /** Something to pick. Genres have the key "preset:<name>". */
    struct Item
    {
        juce::String key, name, detail; // detail: a short remark after the name
    };
    struct Section
    {
        juce::String caption;
        std::vector<Item> items;
        juce::Colour colour {}; // of the caption (transparent = the page's)
    };
    struct Request
    {
        juce::String title, subtitle; // "Judge against", and a line under it
        juce::String current;         // key of the current choice
        juce::String ownTitle;        // a first page with the user's own entries ("Your references") ...
        std::vector<Section> own;     // ... if there are any
        std::function<void (const Item&)> onPick;
    };

    GenreBrowser();
    ~GenreBrowser() override;

    /** Opens over 'host' (its parent) and fills it. */
    void open (Request r, juce::Component& host);
    void close();
    bool isOpen() const noexcept { return isVisible(); }

    /** Pages: your own entries (if any), then the families. */
    void showPage (int page);
    void showGroup (int group);
    void setSearch (const juce::String& text);

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    void mouseDown (const juce::MouseEvent&) override;

    // for tests: what is on the page, and where
    int numPages() const noexcept                 { return pageButtons.size(); }
    int numGroups() const noexcept                { return groupTabs.size(); }
    int currentPage() const noexcept              { return page; }
    const std::vector<Item>& visibleItems() const { return grid.items; }
    const Item* highlightedItem() const           { return juce::isPositiveAndBelow (grid.hot, (int) grid.items.size()) ? &grid.items[(size_t) grid.hot] : nullptr; }
    const Item* markedItem() const
    {
        for (auto& i : grid.items)
            if (i.key == marked)
                return &i;
        return nullptr;
    }
    juce::Component& gridForTesting() noexcept    { return grid; }
    juce::Rectangle<int> itemArea (int index) const
    {
        return juce::isPositiveAndBelow (index, (int) grid.areas.size()) ? grid.areas[(size_t) index] : juce::Rectangle<int>();
    }
    bool fitsWithoutScrolling() const noexcept    { return grid.getHeight() <= viewport.getHeight(); }
    int getPaintsSoFar() const noexcept           { return paintsSoFar; }

private:
    //==========================================================================
    /** Genres in columns under captions. */
    class Grid : public juce::Component
    {
    public:
        explicit Grid (GenreBrowser& b) : owner (b) {}

        /** As many sections as there are columns stand side by side (a bigger one gets the spare
            columns); more of them are stacked, each in the column that is shortest so far. When that
            is too tall for the page, the rows move closer; only then are sections broken across
            columns. */
        void setContent (const std::vector<Section>& sections, juce::Colour pageColour, int numColumns, int width, int visibleHeight);
        void setHot (int item);
        int itemAt (juce::Point<int> p) const;

        void paint (juce::Graphics&) override;
        void mouseMove (const juce::MouseEvent& e) override { if (pointerMoved (e)) setHot (itemAt (e.getPosition())); }
        void mouseDrag (const juce::MouseEvent& e) override { mouseMove (e); }
        void mouseExit (const juce::MouseEvent& e) override { if (pointerMoved (e)) setHot (-1); }
        void mouseUp (const juce::MouseEvent& e) override;

        /** The page changing under a resting pointer also reports a "move": that must not take the
            highlight away from the best match or from the arrow keys. */
        bool pointerMoved (const juce::MouseEvent& e);
        juce::Point<int> pointer;

        static constexpr int maxRowH = 28, minRowH = 25, captionH = 30, blockGap = 16, columnGap = 22;

        std::vector<Item> items;                 // in reading order
        std::vector<juce::Rectangle<int>> areas; // of the items
        int hot = -1;

    private:
        struct Caption { juce::Rectangle<int> area; juce::String text; juce::Colour colour; };
        void clear();
        int columnX (int column) const noexcept { return column * (columnW + columnGap); }
        void addCaption (const Section& s, juce::Rectangle<int> area, bool continued);
        void layOutSideBySide (const std::vector<Section>& sections);
        void layOutStacked (const std::vector<Section>& sections);
        /** One after another in columns no taller than 'limit'; false if they don't fit. */
        bool layOutBroken (const std::vector<Section>& sections, int limit);
        void paintItem (juce::Graphics&, int index) const;

        GenreBrowser& owner;
        std::vector<Caption> captions;
        juce::Colour colour;
        int columns = 4, columnW = 100, rowH = maxRowH, contentH = 0;
    };

    /** A family on the left: colour bar, name, number of genres. */
    class PageButton : public juce::Button
    {
    public:
        PageButton (const juce::String& n, int c, juce::Colour col) : juce::Button (n), count (c), colour (col) {}
        void paintButton (juce::Graphics&, bool highlighted, bool down) override;

        const int count;
        const juce::Colour colour;
    };

    struct Page
    {
        juce::String name;
        juce::Colour colour;
        int family = -1;               // index into the library's families, or -1
        std::vector<Section> sections; // for pages that aren't a family
        int count = 0;
        int columns = 4;
        int group = 0;                 // the tab shown last
    };

    bool keyPressed (const juce::KeyPress&, juce::Component*) override; // keys while the search field has the focus
    bool isSearching() const { return shownSearch.isNotEmpty(); }
    void searchChanged();
    void rebuildTabs();
    void rebuildGrid();
    void layOutTabs();
    void reveal (int item);
    void pick (int item);
    void moveHot (int dx, int dy);
    std::vector<Section> pageSections (const Page& p) const;
    std::vector<Section> searchResults (const juce::String& query, juce::String& bestKey) const;
    void paintInfo (juce::Graphics&) const;
    static juce::Colour familyColour (int family) noexcept;
    static Item genreItem (const coach::GenreEntry& e, const juce::String& detail = {});

    Request request;
    juce::String marked; // key of the entry marked as the current choice
    std::vector<Page> pages;
    int page = 0, paintsSoFar = 0;
    juce::Rectangle<int> box, titleArea, headingArea, infoArea;
    juce::Image backdrop;

    juce::OwnedArray<PageButton> pageButtons;
    juce::OwnedArray<juce::TextButton> groupTabs;
    /** Keeps its hint visible while it has the focus (which it always has here), with a lens. */
    struct SearchField : juce::TextEditor
    {
        void paintOverChildren (juce::Graphics&) override;
    };
    SearchField search;
    juce::String shownSearch; // what the grid shows results for
    juce::TextButton closeButton { "CLOSE" };
    juce::Viewport viewport;
    Grid grid { *this };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GenreBrowser)
};

/** A combo box that opens something else (the genre browser) instead of a pop-up menu. */
class PickerBox : public juce::ComboBox
{
public:
    std::function<void()> onOpen;

    void showPopup() override
    {
        hidePopup(); // the base class has marked its menu as open: it must open again next time
        if (onOpen)
            onOpen();
    }
};
