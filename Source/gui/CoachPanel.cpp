#include "CoachPanel.h"
#include "HelpTexts.h"

namespace
{
double nowSeconds() { return juce::Time::getMillisecondCounterHiRes() * 0.001; }

juce::Colour levelColour (coach::Finding::Level l)
{
    switch (l)
    {
        case coach::Finding::problem: return theme::bad;
        case coach::Finding::warn:    return theme::warn;
        case coach::Finding::good:    return theme::good;
        default:                      return theme::info;
    }
}

/** "EDM / Big Room / Future Bass" -> "EDM", "Rage" -> "Rage" */
juce::String shortTag (const juce::String& presetName)
{
    return presetName.upToFirstOccurrenceOf (" /", false, false).trim();
}

juce::String valueText (double v, int decimals)
{
    if (v <= -150.0)
        return juce::String (juce::CharPointer_UTF8 ("\xe2\x80\x93"));
    return (v > 0.0 && decimals > 0 ? "+" : "") + coach::fmt (v, decimals);
}
} // namespace

//==============================================================================
CoachPanel::CoachPanel (AnalysisHub& h, AudioColorProcessor& p) : hub (h), proc (p)
{
    setOpaque (true);
    library.load();

    for (auto* b : { &coachTab, &compareTab })
    {
        b->setRadioGroupId (2001);
        b->setClickingTogglesState (true);
        b->setColour (juce::TextButton::buttonOnColourId, theme::accent);
        addAndMakeVisible (b);
    }
    coachTab.setTooltip ("Plain-language feedback on the low end");
    help::tag (*this, "feedback");
    help::tag (coachTab, "feedback");
    help::tag (compareTab, "compare");
    help::tag (compareViewport, "compare");
    help::tag (captureButton, "reference.add");
    help::tag (menuButton, "reference.add");
    compareTab.setTooltip ("Bass LUFS / RMS / peak / impact on the song, side by side with the target");
    coachTab.onClick = [this] { proc.uiState.setProperty (ui::coachTab, 0, nullptr); updateTabs(); refresh(); };
    compareTab.onClick = [this] { proc.uiState.setProperty (ui::coachTab, 1, nullptr); updateTabs(); refresh(); };

    captureButton.setButtonText ("+ REFERENCE");
    captureButton.setTooltip ("Add a reference song: a Spotify / Apple Music / TIDAL / YouTube link, an audio file, "
                              "or what plays through UTILITYZER");
    captureButton.getProperties().set ("accent", (juce::int64) theme::yellow.getARGB());
    captureButton.onClick = [this] { openCapture(); };
    addAndMakeVisible (captureButton);

    menuButton.setTooltip ("Manage your reference songs");
    menuButton.onClick = [this] { showMenu(); };
    addAndMakeVisible (menuButton);

    target.setTooltip ("Judge against a genre, the average of your captured songs of one genre, or a single captured song");
    target.onChange = [this]
    {
        const int id = target.getSelectedId();
        if (id > 0 && id <= targetKeys.size())
            setKey (targetKeys[id - 1]);
    };
    target.onOpen = [this] { browseTargets(); };
    addAndMakeVisible (target);

    mode.addItem ("Whole song", 1);
    mode.addItem ("Last 3 s", 2);
    mode.getSelectedIdAsValue().referTo (proc.uiState.getPropertyAsValue (ui::coachMode, nullptr));
    mode.setTooltip ("Whole song since the last RESET, or only the last 3 seconds");
    addAndMakeVisible (mode);

    for (auto* v : { &coachViewport, &compareViewport })
    {
        v->setScrollBarsShown (true, false);
        v->setScrollBarThickness (6);
        addChildComponent (v);
    }
    coachViewport.setViewedComponent (&list, false);
    compareViewport.setViewedComponent (&compare, false);

    rebuildTargets();
    updateTabs();
}

CoachPanel::~CoachPanel() = default;

juce::String CoachPanel::currentKey() const
{
    return proc.uiState.getProperty (ui::target).toString();
}

void CoachPanel::setKey (const juce::String& key)
{
    proc.uiState.setProperty (ui::target, key, nullptr);
    syncTargetCombo();
    refresh();
}

void CoachPanel::rebuildTargets()
{
    // The box holds every target in one flat list (its arrow keys step through them); what you see
    // when you click it is the genre browser.
    target.clear (juce::dontSendNotification);
    targetKeys.clear();
    auto add = [this] (const juce::String& key, const juce::String& name)
    {
        targetKeys.add (key);
        target.addItem (name, targetKeys.size());
    };

    const auto& lib = coach::GenreLibrary::get();
    for (auto& f : lib.families())
        for (auto& g : f.groups)
            for (auto& s : g.styles)
                for (int i : s.entries)
                    add ("preset:" + lib.entries()[(size_t) i].name, lib.entries()[(size_t) i].name);
    for (auto& p : coach::builtInProfiles())
        add ("preset:" + p.name, p.name);
    for (auto& t : library.getTags())
        add ("avg:" + t, t + "  (" + averageText (t) + ")");
    for (auto& r : library.getAll())
        add ("ref:" + r.id, r.displayName() + (r.isPreview() ? "  (30-s preview)" : "") + (r.tag.isNotEmpty() ? "  [" + r.tag + "]" : juce::String()));

    syncTargetCombo();
}

juce::String CoachPanel::averageText (const juce::String& tag) const
{
    const int n = (int) library.withTag (tag).size();
    return "avg of " + juce::String (n) + (n == 1 ? " song" : " songs");
}

void CoachPanel::browseTargets()
{
    if (! onBrowse)
        return;
    library.load(); // another instance may have added songs
    rebuildTargets();

    GenreBrowser::Request r;
    r.title = "Judge against";
    r.subtitle = juce::String ((int) coach::GenreLibrary::get().entries().size())
                 + " genres. Their targets are estimates: add songs of your own with + REFERENCE for exact ones.";
    r.current = currentTarget().key;
    r.ownTitle = "Your references";
    GenreBrowser::Section averages, songs;
    averages.caption = "Averages per genre";
    songs.caption = "Songs";
    for (auto& t : library.getTags())
        averages.items.push_back ({ "avg:" + t, t, averageText (t) });
    for (auto& ref : library.getAll())
        songs.items.push_back ({ "ref:" + ref.id, ref.displayName(), ref.tag + (ref.isPreview() ? (ref.tag.isNotEmpty() ? ", " : "") + juce::String ("30-s preview") : juce::String()) });
    r.own = { averages, songs };
    r.onPick = [safe = juce::Component::SafePointer<CoachPanel> (this)] (const GenreBrowser::Item& item)
    {
        if (safe != nullptr)
            safe->setKey (item.key);
    };
    onBrowse (std::move (r));
}

void CoachPanel::syncTargetCombo()
{
    const int idx = targetKeys.indexOf (currentKey());
    if (idx >= 0)
    {
        if (target.getSelectedId() != idx + 1)
            target.setSelectedId (idx + 1, juce::dontSendNotification);
    }
    else
    {
        // a session from another computer (its songs aren't in this one's library): judge by the closest
        // preset, say so, and leave the session's own choice alone - it works again over there
        const auto text = coach::resolveTarget (currentKey(), library).profile.name
                          + (currentKey().startsWith ("preset:") ? "" : "  (your songs aren't on this computer)");
        if (target.getText() != text)
            target.setText (text, juce::dontSendNotification);
    }
}

void CoachPanel::updateTabs()
{
    const bool compareMode = (int) proc.uiState.getProperty (ui::coachTab, 0) == 1;
    coachTab.setToggleState (! compareMode, juce::dontSendNotification);
    compareTab.setToggleState (compareMode, juce::dontSendNotification);
    coachViewport.setVisible (! compareMode);
    compareViewport.setVisible (compareMode);
}

void CoachPanel::resized()
{
    auto r = getLocalBounds().reduced (14, 10);
    auto top = r.removeFromTop (22);
    coachTab.setBounds (top.removeFromLeft (84));
    top.removeFromLeft (4);
    compareTab.setBounds (top.removeFromLeft (80));
    menuButton.setBounds (top.removeFromRight (28));
    top.removeFromRight (4);
    captureButton.setBounds (top.removeFromRight (juce::jmin (104, juce::jmax (78, top.getWidth() - 4))));

    r.removeFromTop (6);
    auto row = r.removeFromTop (24);
    mode.setBounds (row.removeFromRight (92));
    row.removeFromRight (6);
    target.setBounds (row);

    r.removeFromTop (22); // status line
    coachViewport.setBounds (r);
    compareViewport.setBounds (r);
    refresh();
}

void CoachPanel::refresh()
{
    syncTargetCombo();
    updateTabs();

    const bool live = (int) proc.uiState.getProperty (ui::coachMode, 1) == 2;
    const auto band = coach::computeMetrics (proc.getCoachSnapshot(), live);
    const auto impact = proc.getBassImpact();
    const auto& values = live ? impact.live : impact.integrated;
    const double need = live ? 3.0 : 8.0;
    const auto t = coach::resolveTarget (currentKey(), library);
    const bool compareMode = (int) proc.uiState.getProperty (ui::coachTab, 0) == 1;

    int problems = 0, warnings = 0;
    auto count = [&] (coach::Finding::Level l)
    {
        problems += l == coach::Finding::problem ? 1 : 0;
        warnings += l == coach::Finding::warn ? 1 : 0;
    };

    if (! compareMode)
    {
        coach::NoteEnergies notes;
        const auto& nm = hub.getNoteMap();
        notes.firstMidi = AnalysisHub::NoteMap::firstMidi;
        notes.energy.assign (nm.energy.begin(), nm.energy.end());
        notes.frames = nm.frames;

        auto findings = coach::evaluate (band, t.profile, notes);
        for (auto& f : findings)
            count (f.level);
        list.setFindings (std::move (findings), coachViewport.getMaximumVisibleWidth());
    }
    else
    {
        const auto you = coach::measure (band, values, proc.getTruePeakMaxDb());
        const bool valid = values.valid (need);
        auto rows = valid ? coach::compareRows (you, t) : std::vector<coach::CompareRow> {};
        auto findings = coach::compareFindings (you, t, valid, values.seconds, need);
        for (auto& r : rows)
            if (r.counts)
                count (r.level);

        const juce::String header = "vs " + t.label + (live ? "  |  last 3 s"
                                                            : "  |  whole song, " + coach::fmt (values.seconds, 0) + " s");
        compare.setData (std::move (rows), std::move (findings), header, compareViewport.getMaximumVisibleWidth());
    }

    if (problems > 0)
        status = juce::String (problems) + (problems == 1 ? " problem, " : " problems, ") + juce::String (warnings) + " to check";
    else if (warnings > 0)
        status = juce::String (warnings) + (warnings == 1 ? " thing to check" : " things to check");
    else
        status = compareMode ? "Bass matches the target" : "Low end looks healthy for this target";
    statusColour = problems > 0 ? theme::bad : warnings > 0 ? theme::warn : theme::good;
    repaint();
}

void CoachPanel::flash (const juce::String& msg, double seconds)
{
    flashMessage = msg;
    flashUntil = nowSeconds() + seconds;
    repaint();
}

void CoachPanel::paint (juce::Graphics& g)
{
    theme::drawPanel (g, getLocalBounds().toFloat());
    auto line = getLocalBounds().toFloat().reduced (14.0f, 10.0f).withTrimmedTop (52.0f).removeFromTop (18.0f);
    g.setFont (theme::label (10.5f));
    if (nowSeconds() < flashUntil)
    {
        g.setColour (theme::info);
        g.drawText (flashMessage, line, juce::Justification::centredLeft, true);
    }
    else
    {
        g.setColour (statusColour);
        g.drawText (status.toUpperCase(), line, juce::Justification::centredLeft, true);
    }
}

//==============================================================================
void CoachPanel::openCapture()
{
    library.load();
    const auto t = coach::resolveTarget (currentKey(), library);

    juce::String tag;
    if (t.kind == coach::Target::preset)
        tag = shortTag (t.profile.name);
    else if (t.kind == coach::Target::average)
        tag = t.key.fromFirstOccurrenceOf ("avg:", false, false);
    else if (auto* r = library.find (t.key.fromFirstOccurrenceOf ("ref:", false, false)))
        tag = r->tag;

    // the dialog adds the whole genre library itself; these are the tags already in use
    const juce::StringArray tags = library.getTags();

    if (onAddReference)
        onAddReference (tag, tags);
}

coach::Target CoachPanel::currentTarget() const
{
    return coach::resolveTarget (currentKey(), library);
}

void CoachPanel::referenceSaved (const juce::String& key, const juce::String& message)
{
    library.load();
    rebuildTargets();
    setKey (key);
    flash (message, 6.0);
}

void CoachPanel::showMenu()
{
    library.load();
    rebuildTargets();
    const auto key = currentKey();

    juce::PopupMenu m;
    m.setLookAndFeel (&getLookAndFeel());
    juce::String openUrl, abPath;
    if (key.startsWith ("ref:"))
        if (auto* r = library.find (key.fromFirstOccurrenceOf ("ref:", false, false)))
        {
            if (r->url.isNotEmpty())
            {
                openUrl = r->url;
                const auto service = coach::links::serviceName (coach::links::serviceFromKey (r->source));
                m.addItem (5, "Open '" + r->name + "'" + (service.isNotEmpty() ? " on " + service : juce::String()));
            }
            if (r->path.isNotEmpty() && juce::File (r->path).existsAsFile())
            {
                abPath = r->path;
                m.addItem (6, "A/B '" + r->name + "' against your master");
            }
            m.addItem (1, "Delete reference '" + r->name + "'");
        }
    if (key.startsWith ("avg:"))
    {
        const auto tag = key.fromFirstOccurrenceOf ("avg:", false, false);
        if (const auto n = library.withTag (tag).size(); n > 0)
            m.addItem (2, "Delete all '" + tag + "' references (" + juce::String ((int) n) + ")");
    }
    m.addItem (3, "Show reference library file");
    m.addSeparator();
    const int saved = (int) library.getAll().size();
    m.addItem (4, juce::String (saved) + (saved == 1 ? " reference song" : " reference songs") + " saved on this computer", false, false);

    juce::Component::SafePointer<CoachPanel> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&menuButton), [safe, key, openUrl, abPath] (int result)
    {
        if (safe == nullptr || result <= 0 || result == 4)
            return;

        if (result == 6)
        {
            safe->proc.uiState.setProperty (ui::abFile, abPath, nullptr);
            safe->proc.getReferencePlayer().load (juce::File (abPath));
            return;
        }

        if (result == 5)
        {
            juce::URL (openUrl).launchInDefaultBrowser();
            return;
        }

        if (result == 3)
        {
            const auto f = coach::ReferenceLibrary::libraryFile();
            (f.existsAsFile() ? f : f.getParentDirectory()).revealToUser();
            return;
        }

        safe->askToDelete (key);
    });
}

void CoachPanel::askToDelete (const juce::String& key)
{
    ConfirmBox::Request r;
    if (key.startsWith ("ref:"))
    {
        const auto* song = library.find (key.fromFirstOccurrenceOf ("ref:", false, false));
        if (song == nullptr)
            return;
        r.title = "DELETE REFERENCE SONG";
        r.message = "Delete '" + song->displayName() + "' from your reference songs? This can't be undone.";
    }
    else
    {
        const auto tag = key.fromFirstOccurrenceOf ("avg:", false, false);
        const auto n = library.withTag (tag).size();
        if (n == 0)
            return;
        r.title = "DELETE REFERENCE SONGS";
        r.message = (n == 1 ? juce::String ("Delete the") : "Delete all " + juce::String ((int) n)) + " '" + tag + "' "
                    + (n == 1 ? "song" : "songs") + " from your reference songs? This can't be undone.";
    }
    r.action = "DELETE";
    r.onConfirm = [this, key] { deleteReferences (key); };
    if (onConfirm)
        onConfirm (std::move (r));
}

void CoachPanel::deleteReferences (const juce::String& key)
{
    library.load();
    juce::String tag;
    if (key.startsWith ("ref:"))
    {
        const auto id = key.fromFirstOccurrenceOf ("ref:", false, false);
        if (auto* r = library.find (id))
            tag = r->tag;
        library.remove (id);
    }
    else
    {
        tag = key.fromFirstOccurrenceOf ("avg:", false, false);
        juce::StringArray ids;
        for (auto* r : library.withTag (tag))
            ids.add (r->id);
        for (auto& id : ids)
            library.remove (id);
    }
    library.save();
    rebuildTargets();

    // go on with the nearest thing: the other songs of that genre, the genre itself, or the first preset
    setKey (tag.isNotEmpty() && ! library.withTag (tag).empty() ? "avg:" + tag : coach::resolveTarget ("avg:" + tag, library).key);
}

//==============================================================================
float CoachPanel::FindingsList::cardHeight (const coach::Finding& f, float width)
{
    juce::AttributedString s;
    s.append (f.title + "\n", theme::font (13.0f, true), theme::text);
    s.append (f.detail, theme::font (12.0f), theme::dim);
    juce::TextLayout layout;
    layout.createLayout (s, juce::jmax (40.0f, width - 28.0f));
    return layout.getHeight() + 14.0f;
}

void CoachPanel::FindingsList::paintCard (juce::Graphics& g, const coach::Finding& f, juce::Rectangle<float> card)
{
    const auto c = levelColour (f.level);
    const auto shape = theme::chamfer (card, 7.0f);
    g.setColour (theme::panelHi);
    g.fillPath (shape);
    g.setColour (c.withAlpha (0.35f));
    g.strokePath (shape, juce::PathStrokeType (1.0f));
    g.setColour (c);
    g.fillRect (card.getX(), card.getY() + 7.0f, 2.0f, card.getHeight() - 7.0f);
    theme::diamond (g, { card.getX() + 13.0f, card.getY() + 12.0f }, 4.0f);

    juce::AttributedString s;
    s.append (f.title + "\n", theme::font (13.0f, true), theme::text);
    s.append (f.detail, theme::font (12.0f), theme::dim);
    juce::TextLayout layout;
    layout.createLayout (s, juce::jmax (40.0f, card.getWidth() - 28.0f));
    layout.draw (g, card.withTrimmedLeft (24.0f).withTrimmedTop (6.0f).withTrimmedRight (4.0f));
}

void CoachPanel::FindingsList::setFindings (std::vector<coach::Finding> f, int width)
{
    findings = std::move (f);
    heights.clear();
    float total = 0.0f;
    for (auto& item : findings)
    {
        heights.push_back (cardHeight (item, (float) width));
        total += heights.back();
    }
    setSize (width, (int) std::ceil (total) + 4);
    repaint();
}

void CoachPanel::FindingsList::paint (juce::Graphics& g)
{
    float y = 0.0f;
    for (size_t i = 0; i < findings.size(); ++i)
    {
        paintCard (g, findings[i], { 0.0f, y, (float) getWidth(), heights[i] - 4.0f });
        y += heights[i];
    }
}

//==============================================================================
void CoachPanel::CompareView::setData (std::vector<coach::CompareRow> r, std::vector<coach::Finding> f,
                                       const juce::String& h, int width)
{
    rows = std::move (r);
    findings = std::move (f);
    header = h;
    findingHeights.clear();
    float total = headerH + rowH * (float) rows.size() + (rows.empty() ? 0.0f : 8.0f);
    for (auto& item : findings)
    {
        findingHeights.push_back (FindingsList::cardHeight (item, (float) width));
        total += findingHeights.back();
    }
    setSize (width, (int) std::ceil (total) + 4);
    repaint();
}

juce::String CoachPanel::CompareView::getTooltip()
{
    const auto pos = getMouseXYRelative();
    const int i = (int) std::floor (((float) pos.y - headerH) / rowH);
    return (i >= 0 && i < (int) rows.size()) ? rows[(size_t) i].help : juce::String();
}

void CoachPanel::CompareView::paint (juce::Graphics& g)
{
    const float w = (float) getWidth();
    g.setFont (theme::font (12.0f, true));
    g.setColour (theme::cyan);
    g.drawText (header, juce::Rectangle<float> (0.0f, 0.0f, w, 15.0f), juce::Justification::centredLeft, true);

    const float labelW = juce::jmax (94.0f, w * 0.33f);
    const float youW = w * 0.21f;
    const float targetW = w * 0.25f;
    const float barX = labelW + youW + targetW + 4.0f;
    const float barW = w - barX - 4.0f;

    if (! rows.empty())
    {
        g.setFont (theme::label (9.0f));
        g.setColour (theme::faint);
        g.drawText ("BASS < 120 HZ", juce::Rectangle<float> (4.0f, 18.0f, labelW, 14.0f), juce::Justification::centredLeft);
        g.drawText ("YOU", juce::Rectangle<float> (labelW, 18.0f, youW, 14.0f), juce::Justification::centredRight);
        g.drawText ("TARGET", juce::Rectangle<float> (labelW + youW, 18.0f, targetW, 14.0f), juce::Justification::centredRight);
    }

    for (size_t i = 0; i < rows.size(); ++i)
    {
        const auto& row = rows[i];
        const float y = headerH + rowH * (float) i;
        if (i % 2 == 0)
        {
            g.setColour (theme::panelHi.withAlpha (0.8f));
            g.fillRect (0.0f, y, w, rowH);
        }
        if (row.hasTarget)
        {
            g.setColour (levelColour (row.level).withAlpha (0.8f));
            g.fillRect (0.0f, y + 3.0f, 2.0f, rowH - 6.0f);
        }

        g.setFont (theme::font (12.0f));
        g.setColour (theme::dim);
        g.drawText (row.label, juce::Rectangle<float> (4.0f, y, labelW - 4.0f, rowH), juce::Justification::centredLeft, true);

        g.setFont (theme::mono (13.0f));
        g.setColour (row.hasTarget ? levelColour (row.level) : theme::text);
        g.drawText (valueText (row.value, row.decimals) + " " + row.unit,
                    juce::Rectangle<float> (labelW, y, youW, rowH), juce::Justification::centredRight, true);

        juce::String targetText = juce::String (juce::CharPointer_UTF8 ("\xe2\x80\x93"));
        if (row.hasTarget)
            targetText = coach::fmt (row.target.lo, row.decimals) + juce::String (juce::CharPointer_UTF8 ("\xe2\x80\xa6"))
                         + coach::fmt (row.target.hi, row.decimals);
        else if (row.hasRef)
            targetText = valueText (row.refValue, row.decimals);
        g.setFont (theme::mono (12.0f));
        g.setColour (theme::dim);
        g.drawText (targetText, juce::Rectangle<float> (labelW + youW, y, targetW, rowH), juce::Justification::centredRight, true);

        // range bar: shaded target, white tick = reference value, dot = you
        if (barW >= 36.0f && (row.hasTarget || row.hasRef) && row.value > -150.0)
        {
            double lo = row.value, hi = row.value;
            if (row.hasTarget) { lo = juce::jmin (lo, row.target.lo); hi = juce::jmax (hi, row.target.hi); }
            if (row.hasRef && row.refValue > -150.0) { lo = juce::jmin (lo, row.refValue); hi = juce::jmax (hi, row.refValue); }
            const double pad = juce::jmax (1.0, (hi - lo) * 0.2);
            lo -= pad;
            hi += pad;
            auto xFor = [&] (double v) { return barX + (float) ((v - lo) / (hi - lo)) * barW; };
            const float cy = y + rowH * 0.5f;

            g.setColour (theme::edge);
            g.fillRect (barX, cy - 1.0f, barW, 2.0f);
            if (row.hasTarget)
            {
                g.setColour (theme::good.withAlpha (0.3f));
                g.fillRect (xFor (row.target.lo), cy - 3.0f, xFor (row.target.hi) - xFor (row.target.lo), 6.0f);
                g.setColour (theme::good.withAlpha (0.8f));
                g.fillRect (xFor (row.target.lo), cy - 3.0f, 1.0f, 6.0f);
                g.fillRect (xFor (row.target.hi) - 1.0f, cy - 3.0f, 1.0f, 6.0f);
            }
            if (row.hasRef && row.refValue > -150.0)
            {
                g.setColour (theme::text.withAlpha (0.85f));
                g.fillRect (xFor (row.refValue) - 1.0f, cy - 6.0f, 2.0f, 12.0f);
            }
            g.setColour (row.hasTarget ? levelColour (row.level) : theme::cyan);
            theme::diamond (g, { xFor (row.value), cy }, 4.5f);
        }
    }

    float y = headerH + rowH * (float) rows.size() + (rows.empty() ? 0.0f : 8.0f);
    for (size_t i = 0; i < findings.size(); ++i)
    {
        FindingsList::paintCard (g, findings[i], { 0.0f, y, w, findingHeights[i] - 4.0f });
        y += findingHeights[i];
    }
}
