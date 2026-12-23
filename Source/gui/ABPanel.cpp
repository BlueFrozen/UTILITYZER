#include "ABPanel.h"
#include "HelpTexts.h"
#include "../coach/References.h"

namespace
{
const juce::String dot (juce::CharPointer_UTF8 ("  \xc2\xb7  "));

juce::String timeText (double seconds)
{
    const int s = juce::jmax (0, (int) std::floor (seconds + 1.0e-6));
    return juce::String (s / 60) + ":" + juce::String (s % 60).paddedLeft ('0', 2);
}

juce::String signedText (double v, int decimals = 1)
{
    return (v >= 0.0 ? "+" : "") + juce::String (v, decimals);
}
} // namespace

ABPanel::ABPanel (AudioColorProcessor& p) : proc (p)
{
    setOpaque (true);
    help::tag (matchButton, "ab.match");

    aButton.setColour (juce::TextButton::buttonOnColourId, theme::cyan);
    aButton.setTooltip ("A: your master - everything UTILITYZER and your chain do");
    aButton.onClick = [this] { setB (false); };
    bButton.setColour (juce::TextButton::buttonOnColourId, theme::warn);
    bButton.setTooltip ("B: the reference song, loudness-matched to your master (the meters keep measuring your master)");
    bButton.onClick = [this]
    {
        if (track == nullptr && ! proc.getReferencePlayer().isLoading())
            showLoadMenu();
        else
            setB (true);
    };
    for (auto* b : { &aButton, &bButton })
        addAndMakeVisible (b);

    const char* modeTips[coach::ReferencePlayer::numModes] = {
        "FREE: the reference plays on its own (DAW playing or stopped) and continues where you left it",
        "CUE: like FREE, but every press of B restarts the reference at its cue point (right-click the waveform to set it)",
        "SYNC: B follows the DAW's playhead - project 0:00 plays the reference's cue point (normally its start), "
        "so the same moment of both songs lines up" };
    for (int i = 0; i < coach::ReferencePlayer::numModes; ++i)
    {
        auto& b = modeButtons[(size_t) i];
        b.setButtonText (coach::ReferencePlayer::modeName (i));
        b.setRadioGroupId (4001);
        b.setColour (juce::TextButton::buttonOnColourId, theme::violet);
        b.setTooltip (modeTips[i]);
        b.onClick = [this, i] { setMode (i); };
        addAndMakeVisible (b);
    }

    matchButton.setClickingTogglesState (true);
    matchButton.setColour (juce::TextButton::buttonOnColourId, theme::warn);
    matchButton.setTooltip ("Loudness match: B is turned to your master's loudness (integrated LUFS; short-term until there's "
                            "enough of the song) so you compare tone and punch, not level. Off: the reference plays at its real level");
    matchButton.onClick = [this]
    {
        const bool on = matchButton.getToggleState();
        proc.setReferenceMatch (on);
        proc.uiState.setProperty (ui::abMatch, on, nullptr);
    };
    addAndMakeVisible (matchButton);

    loadButton.setTooltip ("Open a reference song (WAV, AIFF, FLAC, MP3, OGG...) or one of your saved reference songs");
    loadButton.getProperties().set ("accent", (juce::int64) theme::warn.getARGB());
    loadButton.onClick = [this] { showLoadMenu(); };
    ejectButton.setTooltip ("Remove the reference from the A/B player");
    ejectButton.onClick = [this] { eject(); };
    for (auto* b : { &loadButton, &ejectButton })
        addAndMakeVisible (b);

    updateButtons();
}

ABPanel::~ABPanel() = default;

bool ABPanel::isAudioFile (const juce::String& path)
{
    static const juce::StringArray extensions = []
    {
        juce::AudioFormatManager formats;
        formats.registerBasicFormats();
        juce::StringArray e;
        for (int i = 0; i < formats.getNumKnownFormats(); ++i)
            for (auto& x : formats.getKnownFormat (i)->getFileExtensions())
                e.addIfNotAlreadyThere (x.toLowerCase());
        return e;
    }();
    return extensions.contains (juce::File (path).getFileExtension().toLowerCase());
}

void ABPanel::resized()
{
    auto r = getLocalBounds().reduced (14, 8);
    auto row1 = r.removeFromTop (22);
    row1.removeFromLeft (46); // the panel title
    ejectButton.setBounds (row1.removeFromRight (54));
    row1.removeFromRight (4);
    loadButton.setBounds (row1.removeFromRight (54));
    row1.removeFromRight (8);
    matchButton.setBounds (row1.removeFromRight (62));
    row1.removeFromRight (8);
    for (int i = coach::ReferencePlayer::numModes - 1; i >= 0; --i)
        modeButtons[(size_t) i].setBounds (row1.removeFromRight (46).withTrimmedLeft (i > 0 ? 3 : 0));
    row1.removeFromRight (8);
    infoArea = row1.toFloat();

    r.removeFromTop (6);
    aButton.setBounds (r.removeFromLeft (64));
    r.removeFromLeft (4);
    bButton.setBounds (r.removeFromLeft (64));
    r.removeFromLeft (8);
    waveArea = r.toFloat();
}

void ABPanel::updateButtons()
{
    const bool b = proc.wantsReference();
    aButton.setToggleState (! b, juce::dontSendNotification);
    bButton.setToggleState (b, juce::dontSendNotification);
    const int m = proc.getReferencePlayer().getMode();
    for (int i = 0; i < coach::ReferencePlayer::numModes; ++i)
        modeButtons[(size_t) i].setToggleState (i == m, juce::dontSendNotification);
    matchButton.setToggleState (proc.getReferenceMatch(), juce::dontSendNotification);
    ejectButton.setEnabled (track != nullptr || proc.getReferencePlayer().isLoading() || shownStatus.isNotEmpty());
}

void ABPanel::setB (bool b)
{
    proc.setListeningToReference (b && (track != nullptr || proc.getReferencePlayer().isLoading()));
    updateButtons();
    repaint();
}

void ABPanel::setMode (int m)
{
    proc.getReferencePlayer().setMode (m);
    proc.uiState.setProperty (ui::abMode, m, nullptr);
    updateButtons();
}

void ABPanel::loadFile (const juce::File& f)
{
    if (! f.existsAsFile())
        return;
    if (track == nullptr || track->file != f) // the cue point belonged to the other song
    {
        proc.getReferencePlayer().setCue (0.0);
        proc.uiState.setProperty (ui::abCue, 0.0, nullptr);
    }
    proc.uiState.setProperty (ui::abFile, f.getFullPathName(), nullptr);
    proc.getReferencePlayer().load (f);
    refresh();
}

void ABPanel::eject()
{
    proc.setListeningToReference (false);
    proc.getReferencePlayer().unload();
    proc.uiState.setProperty (ui::abFile, juce::String(), nullptr);
    track = nullptr;
    updateButtons();
    repaint();
}

void ABPanel::chooseFile()
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    const auto start = track != nullptr ? track->file.getParentDirectory() : juce::File();
    chooser = std::make_unique<juce::FileChooser> ("Choose a reference song to A/B", start, formats.getWildcardForAllFormats());
    juce::Component::SafePointer<ABPanel> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [safe] (const juce::FileChooser& fc)
                          {
                              if (safe != nullptr && fc.getResult().existsAsFile())
                                  safe->loadFile (fc.getResult());
                          });
}

void ABPanel::showLoadMenu()
{
    juce::PopupMenu m;
    m.setLookAndFeel (&getLookAndFeel());
    m.addItem (1, "Open an audio file...");

    // your reference songs that came from audio files, newest first
    coach::ReferenceLibrary lib;
    lib.load();
    std::vector<const coach::Reference*> refs;
    for (auto& r : lib.getAll())
        if (r.path.isNotEmpty() && juce::File (r.path).existsAsFile())
            refs.push_back (&r);
    std::sort (refs.begin(), refs.end(), [] (auto* a, auto* b) { return a->created > b->created; });

    juce::StringArray paths;
    m.addSectionHeader ("Your reference songs");
    if (refs.empty())
        m.addItem (2, "Songs you add with + REFERENCE from an audio file appear here", false, false);
    for (auto* r : refs)
    {
        if (paths.size() >= 40)
            break;
        const bool current = track != nullptr && track->file == juce::File (r->path);
        m.addItem (100 + paths.size(), r->displayName() + (r->tag.isNotEmpty() ? "   [" + r->tag + "]" : juce::String()), true, current);
        paths.add (r->path);
    }

    juce::Component::SafePointer<ABPanel> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&loadButton), [safe, paths] (int result)
    {
        if (safe == nullptr || result <= 0)
            return;
        if (result == 1)
            safe->chooseFile();
        else if (result >= 100 && result - 100 < paths.size())
            safe->loadFile (juce::File (paths[result - 100]));
    });
}

void ABPanel::refresh()
{
    auto& player = proc.getReferencePlayer();
    player.collectGarbage();

    bool changed = false;
    const auto t = player.getTrack();
    if (t != track)
    {
        track = t;
        changed = true;
    }
    if (track == nullptr && ! player.isLoading() && proc.wantsReference())
        proc.setListeningToReference (false); // nothing to play

    auto status = player.getStatus();
    if (track != nullptr && ! player.isLoading() && status.isNotEmpty())
    {
        // the last file couldn't be used: the song before it is still there - in the session too. Say
        // why for a few seconds, then show the song again
        const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
        if (failure != status)
        {
            failure = status;
            failedAt = now;
            proc.uiState.setProperty (ui::abFile, track->file.getFullPathName(), nullptr);
        }
        if (now - failedAt > 6.0)
            status = {};
    }
    else
    {
        failure = {};
    }
    const bool b = proc.wantsReference();
    const bool match = proc.getReferenceMatch();
    const int mode = player.getMode();
    const double pos = player.getPositionSeconds(), cue = player.getCue();
    const float gain = proc.getReferenceMatchDb();
    if (status != shownStatus || b != shownB || match != shownMatch || mode != shownMode
        || std::abs (pos - shownPos) > 0.02 || std::abs (cue - shownCue) > 1.0e-6 || std::abs (gain - shownGainDb) > 0.05f)
        changed = true;

    if (changed)
    {
        shownStatus = status;
        shownB = b;
        shownMatch = match;
        shownMode = mode;
        shownPos = pos;
        shownCue = cue;
        shownGainDb = gain;
        updateButtons();
        repaint();
    }
}

double ABPanel::secondsAt (float x) const
{
    if (track == nullptr || waveArea.getWidth() <= 1.0f)
        return 0.0;
    const double t = juce::jlimit (0.0, 1.0, (double) ((x - waveArea.getX()) / waveArea.getWidth()));
    return t * (double) track->length / track->rate;
}

float ABPanel::xAt (double seconds) const
{
    if (track == nullptr || track->length <= 0)
        return waveArea.getX();
    const double len = (double) track->length / track->rate;
    return waveArea.getX() + waveArea.getWidth() * (float) juce::jlimit (0.0, 1.0, seconds / len);
}

void ABPanel::paint (juce::Graphics& g)
{
    background.draw (g, getLocalBounds(), [this] (juce::Graphics& bgG) { theme::drawPanel (bgG, getLocalBounds().toFloat(), "A/B", theme::warn); });

    auto& player = proc.getReferencePlayer();
    const bool b = proc.isListeningToReference();

    // ---- info line ----
    {
        auto a = infoArea;
        if (track != nullptr && proc.getReferenceMatch() && track->lufs > -150.0)
        {
            g.setFont (theme::mono (12.0f));
            g.setColour (b ? theme::warn : theme::dim);
            g.drawText (signedText (proc.getReferenceMatchDb()) + " dB", a.removeFromRight (64.0f), juce::Justification::centredRight, false);
        }

        if (shownStatus.isNotEmpty())
        {
            g.setFont (theme::font (12.0f));
            g.setColour (player.isLoading() ? theme::dim : theme::bad);
            g.drawText (shownStatus + (player.isLoading() ? juce::String (juce::CharPointer_UTF8 ("\xe2\x80\xa6")) : juce::String()),
                        a, juce::Justification::centredLeft, true);
        }
        else if (track != nullptr)
        {
            // name + as many details as fit (whole items, never cut in the middle)
            juce::StringArray items { timeText ((double) track->length / track->rate), juce::String (track->rate / 1000.0, 1) + " kHz" };
            if (track->lufs > -150.0)
                items.add (juce::String (track->lufs, 1) + " LUFS");
            if (track->metricsValid)
                items.add ("bass " + signedText (track->metrics.bassToMix()) + " LU");
            juce::TextLayout layout;
            for (int n = items.size(); n >= 0; --n)
            {
                juce::AttributedString s;
                s.append (track->name, theme::font (12.5f, true), b ? theme::warn : theme::text);
                juce::String details;
                for (int i = 0; i < n; ++i)
                    details << dot << items[i];
                s.append (details, theme::font (11.5f), theme::dim);
                s.setWordWrap (juce::AttributedString::none);
                s.setJustification (juce::Justification::centredLeft);
                layout.createLayout (s, 4000.0f);
                if (layout.getWidth() <= a.getWidth())
                    break;
            }
            juce::Graphics::ScopedSaveState ss (g);
            g.reduceClipRegion (a.toNearestInt());
            layout.draw (g, a.withWidth (juce::jmax (a.getWidth(), layout.getWidth() + 2.0f)));
        }
        else
        {
            g.setFont (theme::font (12.0f));
            g.setColour (theme::dim);
            g.drawText ("Drop a song here or LOAD one, then flip between A (your master) and B", a, juce::Justification::centredLeft, true);
        }
    }

    // ---- waveform ----
    const auto w = waveArea;
    theme::drawInset (g, w);
    if (dragOver)
    {
        g.setColour (theme::warn.withAlpha (0.12f));
        g.fillRect (w.reduced (1.0f));
        g.setColour (theme::warn);
        g.drawRect (w, 1.5f);
    }

    if (track == nullptr || track->overview.empty())
    {
        g.setFont (theme::label (9.5f));
        g.setColour (dragOver ? theme::warn : theme::faint);
        g.drawText (player.isLoading() ? "LOADING" : "DROP A REFERENCE SONG HERE", w, juce::Justification::centred, false);
        return;
    }

    const auto& ov = track->overview;
    const float mid = w.getCentreY(), half = w.getHeight() * 0.44f;
    const double len = (double) track->length / track->rate;
    const float playX = xAt (shownPos);
    const auto base = b ? theme::warn : theme::cyan;
    const int cols = juce::jmax (1, (int) w.getWidth() - 2);
    for (int c = 0; c < cols; ++c)
    {
        const auto i0 = (size_t) ((double) c / cols * ov.size());
        const auto i1 = juce::jmax (i0 + 1, (size_t) ((double) (c + 1) / cols * ov.size()));
        float lo = 0.0f, hi = 0.0f;
        for (auto i = i0; i < juce::jmin (i1, ov.size()); ++i)
        {
            lo = juce::jmin (lo, ov[i].first);
            hi = juce::jmax (hi, ov[i].second);
        }
        const float x = w.getX() + 1.0f + (float) c;
        g.setColour (base.withAlpha (x <= playX ? 0.75f : 0.32f));
        g.fillRect (x, mid - juce::jmin (1.0f, hi) * half, 1.0f, juce::jmax (1.0f, (juce::jmin (1.0f, hi) - juce::jmax (-1.0f, lo)) * half));
    }

    // cue point
    const float cueX = xAt (shownCue);
    g.setColour (theme::yellow.withAlpha (0.8f));
    for (float y = w.getY() + 2.0f; y < w.getBottom() - 2.0f; y += 4.0f)
        g.fillRect (cueX - 0.5f, y, 1.0f, 2.0f);
    juce::Path flag;
    flag.addTriangle (cueX, w.getY() + 1.0f, cueX + 6.0f, w.getY() + 4.0f, cueX, w.getY() + 7.0f);
    g.fillPath (flag);

    // playhead
    g.setColour (b ? theme::warn : theme::text.withAlpha (0.6f));
    g.fillRect (playX - 0.75f, w.getY() + 1.0f, 1.5f, w.getHeight() - 2.0f);

    g.setFont (theme::mono (10.0f));
    g.setColour (theme::dim);
    juce::String timeLabel = timeText (shownPos) + " / " + timeText (len);
    if (player.getMode() == coach::ReferencePlayer::modeSync)
        timeLabel = "SYNC  " + timeLabel;
    g.drawText (timeLabel, w.reduced (5.0f, 2.0f), juce::Justification::bottomRight, false);
}

//==============================================================================
void ABPanel::mouseDown (const juce::MouseEvent& e)
{
    if (track == nullptr || ! waveArea.contains (e.position))
        return;
    const double s = secondsAt (e.position.x);
    if (e.mods.isPopupMenu() || e.mods.isAltDown())
    {
        proc.getReferencePlayer().setCue (s);
        proc.uiState.setProperty (ui::abCue, s, nullptr);
    }
    else if (proc.getReferencePlayer().getMode() != coach::ReferencePlayer::modeSync)
    {
        proc.getReferencePlayer().seek (s);
    }
    refresh();
}

void ABPanel::mouseDrag (const juce::MouseEvent& e)
{
    if (track == nullptr || e.mods.isPopupMenu() || e.mods.isAltDown()
        || proc.getReferencePlayer().getMode() == coach::ReferencePlayer::modeSync)
        return;
    if (waveArea.expanded (0.0f, 30.0f).contains (e.position))
        proc.getReferencePlayer().seek (secondsAt (e.position.x));
}

void ABPanel::mouseMove (const juce::MouseEvent& e)
{
    hover = e.position;
}

void ABPanel::mouseExit (const juce::MouseEvent&)
{
    hover = { -1.0f, -1.0f };
}

juce::String ABPanel::getTooltip()
{
    if (! waveArea.contains (hover))
        return {};
    if (track == nullptr)
        return "Drop an audio file here (or press LOAD) to A/B it against your master";
    const auto at = timeText (secondsAt (hover.x));
    if (proc.getReferencePlayer().getMode() == coach::ReferencePlayer::modeSync)
        return at + ": in SYNC the DAW's playhead drives the reference. Right-click to make this the moment that plays at project 0:00";
    return at + ": click to play from here, right-click (or Alt-click) to set the cue point";
}

//==============================================================================
bool ABPanel::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files)
        if (isAudioFile (f))
            return true;
    return false;
}

void ABPanel::fileDragEnter (const juce::StringArray&, int, int)
{
    dragOver = true;
    repaint();
}

void ABPanel::fileDragExit (const juce::StringArray&)
{
    dragOver = false;
    repaint();
}

void ABPanel::filesDropped (const juce::StringArray& files, int, int)
{
    dragOver = false;
    for (auto& f : files)
        if (isAudioFile (f))
        {
            loadFile (juce::File (f));
            break;
        }
    repaint();
}
