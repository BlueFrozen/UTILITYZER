// The genre browser: pictures of its pages, and tests of what is on them, how they are laid out, and
// the mouse and keyboard. Part of AudioColorSnapshot; on its own: AudioColorSnapshot --genre-browser <dir>
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <set>

namespace btests
{
namespace
{
int failures = 0;
const char* area = "genre browser";

void expect (bool ok, const juce::String& what)
{
    std::printf ("%s  %s: %s\n", ok ? "PASS" : "FAIL", area, what.toRawUTF8());
    failures += ok ? 0 : 1;
}

void writePng (juce::Component& c, const juce::File& dir, const juce::String& name, float scale = 1.0f)
{
    if (dir == juce::File())
        return;
    const auto f = dir.getChildFile (name);
    f.deleteFile();
    juce::FileOutputStream out (f);
    juce::PNGImageFormat().writeImageToStream (c.createComponentSnapshot (c.getLocalBounds(), true, scale), out);
}

template <typename T>
T* findShowing (juce::Component& root, const std::function<bool (T&)>& accept)
{
    if (! root.isVisible())
        return nullptr;
    if (auto* t = dynamic_cast<T*> (&root); t != nullptr && accept (*t))
        return t;
    for (auto* child : root.getChildren())
        if (auto* t = findShowing<T> (*child, accept))
            return t;
    return nullptr;
}
} // namespace

int run (const juce::File& outDir)
{
    failures = 0;
    area = "genre browser";
    const auto& lib = coach::GenreLibrary::get();
    const auto libraryFileBefore = coach::ReferenceLibrary::fileOverride();
    const auto libFile = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("audiocolor_browser_references.xml");
    libFile.deleteFile();
    coach::ReferenceLibrary::fileOverride() = libFile;

    AudioColorProcessor proc;
    proc.setPlayConfigDetails (2, 2, 48000.0, 512);
    proc.prepareToPlay (48000.0, 512);
    std::unique_ptr<juce::AudioProcessorEditor> base (proc.createEditor());
    auto* editor = dynamic_cast<AudioColorEditor*> (base.get());
    // as large as the pictures want it, but on the screen as a whole (a test machine's can be small): macOS
    // asks its window server what is under the mouse, and off the screen there is nothing
    const auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay();
    const auto screenArea = display != nullptr ? display->userArea : juce::Rectangle<int> (1360, 840);
    const double fit = juce::jlimit (0.6, 1.0, juce::jmin (screenArea.getWidth() / 1360.0, screenArea.getHeight() / 840.0));
    const juce::Point<int> fullSize (juce::roundToInt (1360 * fit), juce::roundToInt (840 * fit));
    std::printf ("      screen %s, window %s, %s\n", screenArea.toString().toRawUTF8(), fullSize.toString().toRawUTF8(),
                 juce::Process::isForegroundProcess() ? "the active app" : "not the active app");
    editor->setSize (fullSize.x, fullSize.y);
    editor->addToDesktop (juce::ComponentPeer::windowAppearsOnTaskbar);
    editor->setTopLeftPosition (screenArea.getTopLeft());
    editor->setVisible (true);
    auto pump = [] (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); };
    pump (300);

    auto& view = editor->getView();
    auto& browser = view.getGenreBrowser();
    auto target = [&proc] { return proc.uiState.getProperty (ui::target).toString(); };
    auto* targetBox = findShowing<PickerBox> (view.getCoachPanel(), [] (PickerBox&) { return true; });
    expect (targetBox != nullptr, "the Feedback panel has a target selector");
    if (targetBox == nullptr)
        return failures;

    auto mouse = [&] (juce::Point<int> screen, bool down)
    {
       #if JUCE_WINDOWS || JUCE_MAC
        if (! down) // (the OS would end a drag made of injected events)
       #endif
        juce::Desktop::setMousePosition (screen);
        if (auto* peer = editor->getPeer())
            peer->handleMouseEvent (juce::MouseInputSource::InputSourceType::mouse, peer->globalToLocal (screen.toFloat()),
                                    down ? juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier) : juce::ModifierKeys(),
                                    juce::MouseInputSource::defaultPressure, juce::MouseInputSource::defaultOrientation,
                                    juce::Time::currentTimeMillis());
    };
    auto click = [&] (juce::Point<int> screen)
    {
        mouse (screen, false);
        pump (30);
        mouse (screen, true);
        pump (60);
        mouse (screen, false);
        pump (60);
    };
    auto centre = [] (juce::Component& c) { return c.localPointToGlobal (c.getLocalBounds().getCentre()); };
    auto key = [&] (juce::KeyPress k)
    {
        // as the OS would send it: to the component with the keyboard focus, else to the browser
        if (auto* focused = juce::Component::getCurrentlyFocusedComponent(); focused != nullptr && browser.isParentOf (focused))
            editor->getPeer()->handleKeyPress (k);
        else
            browser.keyPressed (k);
        pump (20);
    };
    auto type = [&] (const juce::String& text)
    {
        for (auto p = text.getCharPointer(); ! p.isEmpty();)
        {
            const auto c = p.getAndAdvance();
            key (juce::KeyPress ((int) juce::CharacterFunctions::toLowerCase (c), {}, c));
        }
    };
    auto indexOf = [&browser] (const juce::String& name)
    {
        const auto& items = browser.visibleItems();
        for (size_t i = 0; i < items.size(); ++i)
            if (items[i].name == name)
                return (int) i;
        return -1;
    };
    auto pointOn = [&] (int item) { return browser.gridForTesting().localPointToGlobal (browser.itemArea (item).getCentre()); };

    // ---- opening it with the mouse, on the page of the current genre ----
    proc.uiState.setProperty (ui::target, "preset:Death metal", nullptr);
    pump (300);
    click (centre (*targetBox));
    pump (100);
    expect (browser.isOpen(), "a click on the target opens it");
    expect (browser.numPages() == 8 && browser.numGroups() == 3 && indexOf ("Death metal") >= 0,
            "it opens on the current genre's page (Rock & Metal > Metal)");
    writePng (*editor, outDir, "audiocolor_genres_metal.png");

    // ---- every page: each genre exactly once, in its group, nothing overlapping, no scrolling ----
    {
        std::set<juce::String> seen;
        int overlaps = 0, outside = 0, scrolling = 0, wrongCount = 0, tooLong = 0, pages = 0;
        juce::StringArray cut;
        for (int p = 0; p < (int) lib.families().size(); ++p)
        {
            const auto& family = lib.families()[(size_t) p];
            browser.showPage (p);
            for (int g = 0; g < (int) family.groups.size(); ++g)
            {
                browser.showGroup (g);
                ++pages;
                const auto& items = browser.visibleItems();
                wrongCount += (int) items.size() != family.groups[(size_t) g].numEntries() ? 1 : 0;
                scrolling += browser.fitsWithoutScrolling() ? 0 : 1;
                const auto grid = browser.gridForTesting().getLocalBounds();
                for (int i = 0; i < (int) items.size(); ++i)
                {
                    seen.insert (items[(size_t) i].key);
                    const auto a = browser.itemArea (i);
                    outside += grid.contains (a) ? 0 : 1;
                    for (int j = i + 1; j < (int) items.size(); ++j)
                        overlaps += a.intersects (browser.itemArea (j)) ? 1 : 0;
                    if (theme::textWidth (theme::font (15.0f), items[(size_t) i].name.upToFirstOccurrenceOf (" (", false, false)) > (float) a.getWidth() - 18.0f)
                    {
                        ++tooLong;
                        cut.add (items[(size_t) i].name);
                    }
                }
                pump (10);
                if (p == 0 || g == 0 || p == 1)
                    writePng (*editor, outDir, "audiocolor_genres_" + juce::String (p + 1) + "_" + juce::String (g + 1) + ".png");
            }
        }
        std::printf ("      %d pages, %d genres; %d names cut%s\n", pages, (int) seen.size(), tooLong,
                     cut.isEmpty() ? "" : (": " + cut.joinIntoString (", ")).toRawUTF8());
        expect (seen.size() == lib.entries().size() && wrongCount == 0, "all " + juce::String ((int) lib.entries().size()) + " genres are there");
        expect (overlaps == 0 && outside == 0, "no two genres overlap, none is off the page");
        expect (scrolling == 0, "every page fits without scrolling");
        expect (tooLong == 0, "no genre name is cut off");
    }

    // ---- hover, click ----
    browser.showPage (0);
    browser.showGroup (0);
    {
        const int i = indexOf ("PluggnB");
        mouse (pointOn (i), false);
        pump (50);
        writePng (*editor, outDir, "audiocolor_genres_hover.png");
        click (pointOn (i));
        expect (! browser.isOpen() && target() == "preset:PluggnB", "a click on a genre picks it and closes the page (" + target() + ")");
        expect (targetBox->getText() == "PluggnB", "the selector shows it (" + targetBox->getText() + ")");
    }

    // ---- opening again; Esc, CLOSE and a click outside change nothing ----
    click (centre (*targetBox));
    expect (browser.isOpen() && browser.currentPage() == 0, "it opens again, on Hip-Hop & Rap");
    key (juce::KeyPress (juce::KeyPress::escapeKey));
    expect (! browser.isOpen() && target() == "preset:PluggnB", "Esc closes it");
    click (centre (*targetBox));
    click (view.localPointToGlobal (juce::Point<int> (12, 420)));
    expect (! browser.isOpen() && target() == "preset:PluggnB", "a click outside closes it");

    // ---- pressing and dragging on the selector opens it once ----
    {
        const auto p = centre (*targetBox);
        mouse (p, false);
        pump (30);
        mouse (p, true);
        pump (60);
        browser.showPage (3);
        for (int k = 1; k <= 12; ++k)
        {
            mouse (p + juce::Point<int> (k, 0), true);
            pump (40);
        }
        const bool stayed = browser.isOpen() && browser.currentPage() == 3;
        mouse (p + juce::Point<int> (12, 0), false);
        pump (100);
        expect (stayed && browser.isOpen() && browser.currentPage() == 3 && target() == "preset:PluggnB",
                "holding and dragging on the selector opens it once and picks nothing");
        browser.close();
        pump (30);
    }

    // ---- the keyboard: search, arrows, pages ----
    click (centre (*targetBox));
    pump (50);
    type ("opium");
    expect (browser.visibleItems().size() >= 1 && browser.visibleItems()[0].name == "Opium sound", "typing searches: 'opium' finds Opium sound");
    key (juce::KeyPress (juce::KeyPress::escapeKey));
    expect (browser.isOpen() && indexOf ("PluggnB") >= 0, "Esc clears the search first");
    type ("playboi carti");
    {
        bool rage = false;
        for (auto& i : browser.visibleItems())
            rage = rage || (i.name == "Rage" && i.detail.containsIgnoreCase ("Playboi Carti"));
        expect (rage, "an artist finds the genres: 'playboi carti' finds Rage");
        writePng (*editor, outDir, "audiocolor_genres_search_artist.png");
    }
    browser.setSearch ("trap");
    pump (30);
    writePng (*editor, outDir, "audiocolor_genres_search.png");
    expect (browser.visibleItems()[0].name.startsWithIgnoreCase ("trap ("), "that very name comes first (" + browser.visibleItems()[0].name + ")");
    // the best match is highlighted wherever it stands, and the page changing under a resting pointer
    // (which JUCE reports as a mouse move) doesn't take the highlight away
    mouse (view.localPointToGlobal (juce::Point<int> (560, 300)), false);
    pump (50);
    browser.setSearch ("house");
    pump (300);
    expect (browser.highlightedItem() != nullptr && browser.highlightedItem()->name == "House",
            "the best match stays highlighted (" + (browser.highlightedItem() != nullptr ? browser.highlightedItem()->name : juce::String ("none")) + ")");
    browser.setSearch ("forro");
    expect (indexOf (juce::String (juce::CharPointer_UTF8 ("Forr\xc3\xb3"))) >= 0, juce::String (juce::CharPointer_UTF8 ("accents don't matter: 'forro' finds Forr\xc3\xb3")));
    browser.setSearch ("zzzz");
    expect (browser.visibleItems().empty() && browser.isOpen(), "nothing found: an empty page");
    writePng (*editor, outDir, "audiocolor_genres_search_none.png");
    key (juce::KeyPress (juce::KeyPress::returnKey));
    expect (browser.isOpen() && target() == "preset:PluggnB", "Enter with nothing found does nothing");
    browser.setSearch ("death metal");
    key (juce::KeyPress (juce::KeyPress::returnKey));
    expect (! browser.isOpen() && target() == "preset:Death metal", "Enter takes the best match (" + target() + ")");

    click (centre (*targetBox));
    key (juce::KeyPress (juce::KeyPress::downKey));
    key (juce::KeyPress (juce::KeyPress::rightKey));
    key (juce::KeyPress (juce::KeyPress::leftKey));
    key (juce::KeyPress (juce::KeyPress::returnKey));
    {
        const auto* death = lib.find ("Death metal");
        const auto* now = lib.find (target().fromFirstOccurrenceOf (":", false, false));
        expect (! browser.isOpen() && now != nullptr && now != death && now->group == "Metal", "arrow keys start at the current genre (" + target() + ")");
    }
    click (centre (*targetBox));
    {
        const int before = browser.currentPage();
        key (juce::KeyPress (juce::KeyPress::pageDownKey));
        const int next = browser.currentPage();
        key (juce::KeyPress (juce::KeyPress::pageUpKey));
        key (juce::KeyPress (juce::KeyPress::pageUpKey));
        expect (next == before + 1 && browser.currentPage() == before - 1, "Page Up / Down turn to the next family");
        for (int k = 0; k < 40; ++k)
            key (juce::KeyPress (k % 3 == 0 ? juce::KeyPress::rightKey : juce::KeyPress::downKey)); // runs into the edges
        expect (browser.isOpen(), "arrow keys stop at the edges");
    }
    browser.close();

    // ---- what is behind the page doesn't repaint while it is open ----
    if (auto* scope = findShowing<ScopeView> (view, [] (ScopeView&) { return true; }))
    {
        click (centre (*targetBox));
        pump (200);
        juce::AudioBuffer<float> b (2, 512);
        juce::MidiBuffer m;
        const auto before = scope->getPaintsSoFar(), pageBefore = browser.getPaintsSoFar();
        for (int k = 0; k < 20; ++k)
        {
            for (int i = 0; i < 512; ++i)
                b.setSample (0, i, 0.3f * std::sin ((float) (k * 512 + i) * 0.05f));
            b.copyFrom (1, 0, b, 0, 0, 512);
            proc.processBlock (b, m);
            pump (20);
        }
        const int behind = scope->getPaintsSoFar() - before, page = browser.getPaintsSoFar() - pageBefore;
        expect (browser.isOpen() && behind <= 1 && page <= 6, // (the blinking text cursor repaints a little of it)
                "while it is open the analyzers behind it rest (" + juce::String (behind) + " paints) and it isn't drawn again and again ("
                    + juce::String (page) + ")");
        browser.close();
        pump (200);
        const auto closed = scope->getPaintsSoFar();
        for (int k = 0; k < 20; ++k)
        {
            proc.processBlock (b, m);
            pump (20);
        }
        expect (scope->getPaintsSoFar() > closed, "and go on once it is closed");
    }

    // ---- your own references come first ----
    {
        coach::ReferenceLibrary mine;
        const char* songs[][3] = { { "Demo Song One", "Demo Artist", "Rage" }, { "Demo Song Two", "Demo Artist", "Rage" },
                                   { "A Rather Long Song Title (Extended Mix)", "Some Other Artist feat. A Guest", "Psytrance" } };
        for (auto& s : songs)
        {
            coach::Reference r;
            r.name = s[0];
            r.artist = s[1];
            r.tag = s[2];
            mine.add (r);
        }
        mine.save();
        click (centre (*targetBox));
        pump (50);
        expect (browser.isOpen() && browser.numPages() == 9, "saved songs get a page of their own");
        browser.showPage (0);
        writePng (*editor, outDir, "audiocolor_genres_own.png");
        const int avg = indexOf ("Rage");
        expect (avg >= 0 && browser.visibleItems()[(size_t) juce::jmax (0, avg)].key == "avg:Rage"
                    && browser.visibleItems()[(size_t) juce::jmax (0, avg)].detail == "avg of 2 songs", "it lists the averages per genre");
        click (pointOn (juce::jmax (0, avg)));
        expect (target() == "avg:Rage" && targetBox->getText().startsWith ("Rage"), "an average can be the target (" + target() + ")");
        click (centre (*targetBox));
        expect (browser.currentPage() == 0, "and the page opens there next time");
        browser.close();
    }

    // ---- a session from another computer: its reference songs aren't in this one's library ----
    {
        auto& coach = view.getCoachPanel();
        proc.uiState.setProperty (ui::target, "avg:Plugg", nullptr); // (no Plugg songs here)
        coach.refresh();
        const auto t = coach.currentTarget();
        expect (target() == "avg:Plugg" && t.kind == coach::Target::preset && t.profile.name == "Plugg",
                "songs that aren't on this computer: the session keeps its choice (" + target() + "), judged by the genre (" + t.profile.name + ")");
        expect (targetBox->getText().contains ("aren't on this computer"), "and the selector says so (" + targetBox->getText() + ")");
        click (centre (*targetBox));
        expect (browser.markedItem() != nullptr && browser.markedItem()->name == "Plugg", "the browser opens on that genre");
        browser.close();
        proc.uiState.setProperty (ui::target, "ref:0123456789abcdef", nullptr);
        coach.refresh();
        expect (target() == "ref:0123456789abcdef" && coach.currentTarget().kind == coach::Target::preset, "the same for a single song");

        // deleting what is selected: the next nearest thing is selected, not some unrelated genre
        coach::ReferenceLibrary lib2;
        lib2.load();
        juce::String rageSong;
        for (auto& r : lib2.getAll())
            if (r.tag == "Rage")
                rageSong = r.id;
        proc.uiState.setProperty (ui::target, "ref:" + rageSong, nullptr);
        coach.deleteReferences ("ref:" + rageSong);
        const auto afterSong = target();
        coach.deleteReferences ("avg:Rage");
        lib2.load();
        expect (afterSong == "avg:Rage" && target() == "preset:Rage" && lib2.withTag ("Rage").empty() && lib2.getAll().size() == 1,
                "deleting a song selects the rest of its genre (" + afterSong + "), deleting those the genre itself (" + target() + ")");
    }

    // ---- the A/B strip: another song starts with a cue point of its own; a file that can't be read
    //      doesn't take the place of the song that is still playing ----
    {
        const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory);
        const auto first = dir.getChildFile ("audiocolor_btest_first.wav"), second = dir.getChildFile ("audiocolor_btest_second.wav"),
                   broken = dir.getChildFile ("audiocolor_btest_broken.wav");
        for (auto& f : { first, second })
        {
            f.deleteFile();
            juce::AudioBuffer<float> b (2, 48000 * 3);
            for (int i = 0; i < b.getNumSamples(); ++i)
                for (int ch = 0; ch < 2; ++ch)
                    b.setSample (ch, i, 0.2f * std::sin ((float) i * 0.03f));
            juce::WavAudioFormat format;
            std::unique_ptr<juce::AudioFormatWriter> w (format.createWriterFor (new juce::FileOutputStream (f), 48000.0, 2, 24, {}, 0));
            w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
        }
        broken.replaceWithText ("this is not audio");
        auto& ab = view.getABPanel();
        auto& player = proc.getReferencePlayer();
        auto drop = [&] (const juce::File& f)
        {
            ab.filesDropped ({ f.getFullPathName() }, 0, 0);
            for (int i = 0; i < 400 && player.isLoading(); ++i)
                pump (10);
            pump (120);
        };
        auto saved = [&proc] { return juce::File (proc.uiState.getProperty (ui::abFile).toString()).getFileName(); };
        drop (first);
        player.setCue (2.0);
        proc.uiState.setProperty (ui::abCue, 2.0, nullptr);
        drop (first);
        const double same = player.getCue();
        drop (second);
        expect (same == 2.0 && player.getCue() == 0.0 && (double) proc.uiState.getProperty (ui::abCue) == 0.0,
                "A/B: another song starts with its cue at 0:00; the same song keeps it");
        drop (broken);
        expect (player.getTrack() != nullptr && player.getTrack()->file == second && saved() == second.getFileName(),
                "A/B: a file that can't be read leaves the song before it in place, in the session too (" + saved() + ")");
        player.unload();
        for (auto& f : { first, second, broken })
            f.deleteFile();
    }

    // ---- the original presets (old sessions, and the default): each opens on its genre in the library ----
    {
        int found = 0;
        for (auto& p : coach::builtInProfiles())
        {
            proc.uiState.setProperty (ui::target, "preset:" + p.name, nullptr);
            pump (10);
            view.getCoachPanel().refresh();
            click (centre (*targetBox));
            const auto* m = browser.markedItem();
            const auto* e = m != nullptr ? lib.find (m->name) : nullptr;
            if (e != nullptr && targetBox->getText().equalsIgnoreCase (p.name)
                && std::abs (e->profile.bass.mixLufs.lo - p.bass.mixLufs.lo) < 1.0e-9 && std::abs (e->profile.sub.hi - p.sub.hi) < 1.0e-9)
                ++found;
            if (p.name.startsWith ("EDM"))
                writePng (*editor, outDir, "audiocolor_genres_default.png");
            browser.close();
        }
        expect (found == 13, "the 13 original presets open on the genre with the same targets (" + juce::String (found) + ")");
    }

    // ---- the genre tag of a new reference ----
    {
        auto& dialog = view.getReferenceDialog();
        view.getCoachPanel().onAddReference ("Opium sound", { "Rage", "My own tag" });
        pump (100);
        auto* tag = findShowing<PickerBox> (dialog, [] (PickerBox&) { return true; });
        expect (tag != nullptr && tag->getText() == "Opium sound", "the reference dialog suggests a tag");
        if (tag != nullptr)
        {
            const auto arrow = tag->localPointToGlobal (juce::Point<int> (tag->getWidth() - 10, tag->getHeight() / 2));
            click (arrow);
            expect (browser.isOpen() && indexOf ("Opium sound") >= 0 && browser.numPages() == 9, "its arrow opens the browser, on that genre");
            writePng (*editor, outDir, "audiocolor_genres_tag.png");
            click (pointOn (juce::jmax (0, indexOf ("Plugg"))));
            expect (! browser.isOpen() && tag->getText() == "Plugg" && dialog.isVisible(), "picking sets the tag (" + tag->getText() + ") and returns to the dialog");
            click (arrow);
            browser.showPage (0);
            click (pointOn (juce::jmax (0, indexOf ("My own tag"))));
            expect (tag->getText() == "My own tag", "your own tags are on the first page");
        }
        dialog.close();
    }

    // ---- every window size; the window resized while it is open ----
    for (auto size : { juce::Point<int> (816, 504), juce::Point<int> (1100, 680), juce::Point<int> (2040, 1260) })
    {
        view.getCoachPanel().onBrowse ({});
        editor->setSize (size.x, size.y);
        pump (60);
        const bool covers = browser.getBounds() == view.getLocalBounds() && ! browser.visibleItems().empty();
        expect (covers, "it covers the window at " + juce::String (size.x) + " x " + juce::String (size.y));
        if (size.x == 816)
            writePng (*editor, outDir, "audiocolor_genres_small.png");
        browser.close();
    }

    // ---- the other menus and dialogs ----
    editor->setSize (fullSize.x, fullSize.y);
    pump (50);
    {
        area = "menus";
        auto& desktop = juce::Desktop::getInstance();
        const int windowsBefore = desktop.getNumComponents();
        auto menuLook = [&] (juce::Component& button, const juce::String& name, const juce::String& picture)
        {
            click (centre (button));
            pump (150);
            auto* menu = desktop.getNumComponents() > windowsBefore ? desktop.getComponent (desktop.getNumComponents() - 1) : nullptr;
            expect (menu != nullptr && dynamic_cast<theme::LookAndFeel*> (&menu->getLookAndFeel()) != nullptr, name + " opens in the plug-in's own look");
            if (menu != nullptr)
                writePng (*menu, outDir, picture);
            juce::PopupMenu::dismissAllActiveMenus();
            pump (150);
        };
        auto button = [] (juce::Component& panel, const juce::String& text)
        {
            return findShowing<juce::TextButton> (panel, [&text] (juce::TextButton& b) { return b.getButtonText() == text; });
        };
        if (auto* b = button (view.getCoachPanel(), "..."))
            menuLook (*b, "the reference library's menu", "audiocolor_menu_library.png");
        else
            expect (false, "no \"...\" button");
        if (auto* b = button (view.getABPanel(), "LOAD"))
            menuLook (*b, "the A/B song menu", "audiocolor_menu_ab.png");
        else
            expect (false, "no LOAD button");
        proc.uiState.setProperty (ui::page, 1, nullptr);
        pump (300);
        for (auto* tip : { "Standard sample rates", "Standard word lengths" })
            if (auto* b = findShowing<juce::TextButton> (view, [tip] (juce::TextButton& t) { return t.getTooltip().startsWith (tip); }))
                menuLook (*b, "the list of " + juce::String (tip).toLowerCase(), "audiocolor_menu_" + juce::String (tip).fromLastOccurrenceOf (" ", false, false) + ".png");
            else
                expect (false, juce::String (tip) + ": no such button");
        proc.uiState.setProperty (ui::page, 0, nullptr);
        pump (300);

        // a dialog that closes gives the keyboard back to the DAW, not to some control behind it
        area = "dialogs";
        auto focus = [] { return juce::Component::getCurrentlyFocusedComponent(); };
        auto nameOf = [] (juce::Component* c) { return c == nullptr ? juce::String ("nothing") : juce::String (typeid (*c).name()) + " \"" + c->getName() + "\""; };
        auto givesKeysBack = [&] (juce::Component& dialog, const juce::String& name)
        {
            pump (100);
            const bool had = focus() != nullptr && (focus() == &dialog || dialog.isParentOf (focus()));
            if (auto* peer = editor->getPeer(); had && peer != nullptr)
                peer->handleKeyPress (juce::KeyPress (juce::KeyPress::escapeKey));
            else
                dialog.keyPressed (juce::KeyPress (juce::KeyPress::escapeKey));
            pump (100);
            expect (! dialog.isVisible() && focus() == nullptr, name + ": Esc closes it, and the keyboard goes back to the DAW (focus: " + nameOf (focus()) + ")");
        };
        view.openHelp ("lufs");
        givesKeysBack (view.getHelpWindow(), "HOW IT WORKS");
        editor->openSystemPanel();
        givesKeysBack (view.getSystemPanel(), "the \"i\" panel");
        view.getCoachPanel().onAddReference ("Rage", { "Rage" });
        givesKeysBack (view.getReferenceDialog(), "+ REFERENCE");

        // the genre browser over the reference dialog: the first Esc closes the browser, the second the dialog
        view.getCoachPanel().onAddReference ("Rage", { "Rage" });
        pump (100);
        if (auto* tag = findShowing<PickerBox> (view.getReferenceDialog(), [] (PickerBox&) { return true; }))
            tag->showPopup();
        pump (100);
        const bool both = browser.isOpen() && view.getReferenceDialog().isVisible();
        key (juce::KeyPress (juce::KeyPress::escapeKey));
        pump (100);
        expect (both && ! browser.isOpen() && view.getReferenceDialog().isVisible(), "Esc in the genre browser returns to the dialog under it");
        givesKeysBack (view.getReferenceDialog(), "+ REFERENCE after that");

        // PASTE takes the link out of a share text of several lines
        juce::SystemClipboard::copyTextToClipboard ("A Song by Some Artist\r\nhttps://youtu.be/dQw4w9WgXcQ\r\nsent from my phone");
        pump (100);
        if (juce::SystemClipboard::getTextFromClipboard().contains ("youtu.be")) // (there may be no clipboard here)
        {
            coach::ReferenceSession::fetchHookForTesting() = [] (const juce::String&, juce::MemoryBlock&) { return false; };
            auto& dialog = view.getReferenceDialog();
            view.getCoachPanel().onAddReference ("Rage", { "Rage" });
            pump (100);
            if (auto* b = button (dialog, "PASTE"))
                click (centre (*b));
            auto* field = findShowing<juce::TextEditor> (dialog, [] (juce::TextEditor& e) { return e.getText().contains ("youtu.be"); });
            auto* open = button (dialog, "OPEN SONG");
            expect (field != nullptr && field->getText() == "https://youtu.be/dQw4w9WgXcQ" && open != nullptr && open->isEnabled(),
                    "PASTE finds the link in a share text (" + (field != nullptr ? field->getText() : juce::String ("no link")) + ")");
            if (field != nullptr)
                field->setText ({}, true);
            pump (100);
            dialog.close();
            coach::ReferenceSession::fetchHookForTesting() = nullptr;
        }

        // the question before songs are deleted: in the plug-in's window (a message box of its own can end
        // up behind the DAW, with the plug-in waiting for it), and only DELETE deletes
        {
            coach::ReferenceLibrary mine;
            mine.load();
            for (auto* name : { "Demo Song Three", "Demo Song Four" })
            {
                coach::Reference r;
                r.name = name;
                r.artist = "Demo Artist";
                r.tag = "Plugg";
                mine.add (r);
            }
            mine.save();
            const auto song = "ref:" + mine.withTag ("Plugg").front()->id;
            auto songs = []
            {
                coach::ReferenceLibrary l;
                l.load();
                return (int) l.getAll().size();
            };
            const int before = songs();
            auto& box = view.getConfirmBox();
            auto& coach = view.getCoachPanel();
            coach.referenceSaved (song, "saved");
            pump (50);

            if (auto* b = button (coach, "...")) // through the menu: its first entry
            {
                click (centre (*b));
                pump (150);
                if (desktop.getNumComponents() > windowsBefore)
                {
                    juce::Component::SafePointer<juce::Component> menu (desktop.getComponent (desktop.getNumComponents() - 1));
                    for (int k : { juce::KeyPress::downKey, juce::KeyPress::returnKey })
                        if (menu != nullptr)
                            menu->keyPressed (juce::KeyPress (k));
                }
                pump (300);
            }
            expect (box.isOpen() && desktop.getNumComponents() == windowsBefore && juce::Component::getNumCurrentlyModalComponents() == 0,
                    "Delete in the reference menu asks first, inside the plug-in's window");
            writePng (*editor, outDir, "audiocolor_delete.png");
            givesKeysBack (box, "DELETE REFERENCE SONG");
            coach.askToDelete (song);
            pump (50);
            if (auto* b = button (box, "CANCEL"))
                click (centre (*b));
            const bool cancelled = ! box.isOpen();
            coach.askToDelete (song);
            pump (50);
            click (view.localPointToGlobal (juce::Point<int> (30, 30)));
            expect (cancelled && ! box.isOpen() && songs() == before, "Esc, CANCEL and a click outside delete nothing");
            coach.askToDelete (song);
            pump (50);
            if (auto* b = button (box, "DELETE"))
                click (centre (*b));
            expect (! box.isOpen() && songs() == before - 1 && target() == "avg:Plugg", "DELETE deletes that song (target now " + target() + ")");
            coach.askToDelete ("avg:Plugg");
            pump (50);
            box.keyPressed (juce::KeyPress (juce::KeyPress::returnKey));
            expect (! box.isOpen() && songs() == before - 2 && target() == "preset:Plugg", "Enter confirms, too (target now " + target() + ")");
            coach.askToDelete ("ref:nothing like that");
            expect (! box.isOpen(), "a song that is gone already: no question");
        }
        area = "genre browser";
    }

    // ---- UNITY GAIN: from one gain knob straight to the other. The host records automation between the
    //      begin and the end of a gesture: they must come in turns, also on the knob that counter-moves ----
    {
        area = "gestures";
        struct Order : juce::AudioProcessorParameter::Listener
        {
            void parameterValueChanged (int, float) override {}
            void parameterGestureChanged (int, bool starting) override { log << (starting ? "b" : "e"); }
            juce::String log;
        } inOrder, outOrder;
        auto* in = proc.apvts.getParameter (ParamIDs::inputGain);
        auto* out = proc.apvts.getParameter (ParamIDs::gain);
        proc.apvts.getParameter (ParamIDs::gainMatch)->setValueNotifyingHost (1.0f);
        proc.uiState.setProperty (ui::page, 1, nullptr);
        pump (300);
        auto knob = [&view] (const char* tip)
        {
            return findShowing<juce::Slider> (view, [tip] (juce::Slider& s) { return s.getTooltip().startsWith (tip); });
        };
        auto drag = [&] (juce::Slider& s)
        {
            const auto p = s.localPointToGlobal (juce::Point<int> (s.getWidth() / 2, s.getHeight() / 3));
            mouse (p, false);
            mouse (p, true);
            for (int k = 1; k <= 5; ++k) // (big steps: the knobs are heavy)
            {
                mouse (p.translated (0, -45 * k), true);
                pump (20);
            }
            mouse (p.translated (0, -225), false);
        };
        auto *a = knob ("Input gain"), *b = knob ("Output gain");
        expect (a != nullptr && b != nullptr, "the two gain knobs are there");
        if (a != nullptr && b != nullptr)
        {
            in->addListener (&inOrder);
            out->addListener (&outOrder);
            drag (*a);
            const float afterFirst = in->convertFrom0to1 (in->getValue());
            drag (*b); // (at once: no message is handled in between)
            pump (100);
            in->removeListener (&inOrder);
            out->removeListener (&outOrder);
            const float i = in->convertFrom0to1 (in->getValue()), o = out->convertFrom0to1 (out->getValue());
            expect (inOrder.log == "bebe" && outOrder.log == "bebe" && afterFirst > 0.5f && o > -afterFirst && std::abs (i + o) < 0.01f,
                    "UNITY GAIN, from the input knob straight to the output knob: input " + inOrder.log + ", output " + outOrder.log
                        + " (b = begin, e = end); input " + juce::String (i, 1) + " dB, output " + juce::String (o, 1) + " dB");
        }
        for (auto* p : { in, out })
            p->setValueNotifyingHost (p->getDefaultValue());
        proc.apvts.getParameter (ParamIDs::gainMatch)->setValueNotifyingHost (0.0f);
        proc.uiState.setProperty (ui::page, 0, nullptr);
        pump (300);
        area = "genre browser";
    }

    // ---- closing the plug-in window while it is open ----
    editor->setSize (fullSize.x, fullSize.y);
    pump (50);
    click (centre (*targetBox));
    expect (browser.isOpen(), "open once more");
    editor->removeFromDesktop();
    base.reset();
    pump (50);
    expect (true, "the plug-in window can close while it is open");

    // ---- and in the middle of a drag (a DAW shortcut, another project): the host hears that the control was let go ----
    {
        area = "gestures";
        proc.uiState.setProperty (ui::page, 1, nullptr);
        proc.apvts.getParameter (ParamIDs::gainMatch)->setValueNotifyingHost (1.0f);
        base.reset (proc.createEditor());
        base->setSize (fullSize.x, fullSize.y);
        base->addToDesktop (juce::ComponentPeer::windowAppearsOnTaskbar);
        base->setTopLeftPosition (screenArea.getTopLeft());
        base->setVisible (true);
        pump (300);
        struct Order : juce::AudioProcessorParameter::Listener
        {
            void parameterValueChanged (int, float) override {}
            void parameterGestureChanged (int, bool starting) override { log << (starting ? "b" : "e"); }
            juce::String log;
        } inOrder, outOrder;
        auto* in = proc.apvts.getParameter (ParamIDs::inputGain);
        auto* out = proc.apvts.getParameter (ParamIDs::gain);
        in->addListener (&inOrder);
        out->addListener (&outOrder);
        auto* knob = findShowing<juce::Slider> (*base, [] (juce::Slider& s) { return s.getTooltip().startsWith ("Input gain"); });
        if (auto* peer = base->getPeer(); knob != nullptr && peer != nullptr)
        {
            const auto p = base->getLocalPoint (knob, juce::Point<int> (knob->getWidth() / 2, knob->getHeight() / 3)).toFloat();
            const juce::ModifierKeys none, left (juce::ModifierKeys::leftButtonModifier);
            auto send = [peer] (juce::Point<float> pos, juce::ModifierKeys mods)
            {
                peer->handleMouseEvent (juce::MouseInputSource::InputSourceType::mouse, pos, mods, juce::MouseInputSource::defaultPressure,
                                        juce::MouseInputSource::defaultOrientation, juce::Time::currentTimeMillis());
            };
            send (p, none);
            send (p, left);
            send (p.translated (0.0f, -40.0f), left);
            proc.finishGainMove(); // the link's part, now: the OS's own mouse events (no button held) would end this drag
        }
        const auto during = inOrder.log + "/" + outOrder.log;
        base->removeFromDesktop();
        base.reset();
        pump (100);
        in->removeListener (&inOrder);
        out->removeListener (&outOrder);
        expect (during == "b/b" && inOrder.log == "be" && outOrder.log == "be",
                "the window closes in the middle of a drag: both linked knobs are let go (while dragging " + during + ", then input "
                    + inOrder.log + ", output " + outOrder.log + ")");
        area = "genre browser";
    }

    libFile.deleteFile();
    coach::ReferenceLibrary::fileOverride() = libraryFileBefore;
    std::printf ("genre browser: %d failure(s)\n", failures);
    return failures;
}
} // namespace btests
