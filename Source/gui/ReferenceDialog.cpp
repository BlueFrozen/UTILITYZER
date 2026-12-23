#include "ReferenceDialog.h"

namespace
{
using coach::links::Service;

void styleEditor (juce::TextEditor& ed, const juce::String& placeholder, bool mono = false)
{
    ed.setColour (juce::TextEditor::backgroundColourId, theme::bg);
    ed.setColour (juce::TextEditor::textColourId, theme::text);
    ed.setColour (juce::TextEditor::outlineColourId, theme::edge);
    ed.setColour (juce::TextEditor::focusedOutlineColourId, theme::yellow);
    ed.setColour (juce::TextEditor::highlightColourId, theme::yellow.withAlpha (0.3f));
    ed.setColour (juce::CaretComponent::caretColourId, theme::yellow);
    ed.setFont (mono ? theme::mono (14.0f) : theme::font (14.0f));
    ed.setTextToShowWhenEmpty (placeholder, theme::faint);
    ed.setIndents (8, 5);
}

juce::Colour serviceColour (Service s)
{
    switch (s)
    {
        case Service::spotify:      return juce::Colour (0xff1ed760);
        case Service::appleMusic:   return juce::Colour (0xffff4e6b);
        case Service::tidal:        return juce::Colour (0xff33ffee);
        case Service::youtubeMusic: return juce::Colour (0xffff3d3d);
        case Service::youtube:      return juce::Colour (0xffff3d3d);
        case Service::soundcloud:   return juce::Colour (0xffff7a1a);
        case Service::none:         break;
    }
    return theme::faint;
}

bool isAudioFile (const juce::String& path)
{
    static const juce::StringArray exts { ".wav", ".wave", ".aif", ".aiff", ".flac", ".ogg", ".mp3", ".m4a", ".aac", ".wma", ".caf" };
    return exts.contains (juce::File (path).getFileExtension().toLowerCase());
}
} // namespace

//==============================================================================
ReferenceDialog::ReferenceDialog (AudioColorProcessor& p) : proc (p), session (p.referenceSession)
{
    setWantsKeyboardFocus (true);
    setInterceptsMouseClicks (true, true);

    const char* names[3] = { "STREAMING LINK", "AUDIO FILE", "THIS TRACK (DAW)" };
    for (int i = 0; i < 3; ++i)
    {
        auto& t = sourceTabs[(size_t) i];
        t.setButtonText (names[i]);
        t.setRadioGroupId (4001);
        t.getProperties().set ("tab", true);
        t.setColour (juce::TextButton::buttonOnColourId, theme::yellow);
        t.onClick = [this, i] { setSource (i); };
        addAndMakeVisible (t);
    }

    closeButton.onClick = [this] { close(); };
    closeButton.setTooltip ("Close (Esc). A measurement that is running carries on.");
    addAndMakeVisible (closeButton);

    // ---- streaming link ----
    styleEditor (linkEditor, "https://open.spotify.com/track/...  or a YouTube / Apple Music / TIDAL link", true);
    linkEditor.onTextChange = [this] { linkEdited(); };
    linkEditor.onReturnKey = [this] { lastEdit = 0.0; };
    addChildComponent (linkEditor);

    pasteButton.onClick = [this]
    {
        // apps share a link with text around it, often on lines of its own: this field has one line
        const auto text = juce::SystemClipboard::getTextFromClipboard();
        const auto link = coach::links::firstLink (text);
        linkEditor.setText (coach::links::oneLine (coach::links::parseLink (link).isValid() ? link : text), false);
        linkEdited();
    };
    pasteButton.setTooltip ("Paste the link from the clipboard");
    addChildComponent (pasteButton);

    openButton.getProperties().set ("accent", (juce::int64) theme::cyan.getARGB());
    openButton.onClick = [this] { if (linkInfo.isValid()) juce::URL (linkInfo.url).launchInDefaultBrowser(); };
    openButton.setTooltip ("Open the song in its app or your browser");
    addChildComponent (openButton);

    measureButton.getProperties().set ("accent", (juce::int64) theme::magenta.getARGB());
    measureButton.onClick = [this] { toggleMeasure(); };
    addChildComponent (measureButton);

    previewButton.getProperties().set ("accent", (juce::int64) theme::cyan.getARGB());
    previewButton.onClick = [this] { togglePreview(); };
    addChildComponent (previewButton);

    deviceBox.setTooltip ("The Windows output to measure. Send the player to an output you don't listen to "
                          "(Windows Sound settings > Volume mixer > the app > Output device) and pick it here: "
                          "the song is measured silently while you keep working.");
    deviceBox.onChange = [this] { coach::ReferenceSession::setSavedCaptureDevice (chosenDeviceId()); };
    addChildComponent (deviceBox);

    autoStopButton.setClickingTogglesState (true);
    autoStopButton.setColour (juce::TextButton::buttonOnColourId, theme::yellow);
    autoStopButton.setTooltip ("Finish the measurement by itself 4 s after the music stops");
    autoStopButton.onClick = [this] { session.draft.autoStop = autoStopButton.getToggleState(); };
    addChildComponent (autoStopButton);

    // ---- file ----
    chooseButton.getProperties().set ("accent", (juce::int64) theme::yellow.getARGB());
    chooseButton.onClick = [this] { chooseFile(); };
    addChildComponent (chooseButton);

    // ---- this track ----
    resetButton.getProperties().set ("accent", (juce::int64) theme::magenta.getARGB());
    resetButton.setTooltip ("Reset UTILITYZER's meters, then play the reference from the start");
    resetButton.onClick = [this] { proc.requestReset(); };
    addChildComponent (resetButton);

    // ---- common fields ----
    styleEditor (nameEditor, "Song name");
    styleEditor (artistEditor, "Artist");
    nameEditor.onTextChange = [this] { storeDraft(); };
    artistEditor.onTextChange = [this] { storeDraft(); };
    addAndMakeVisible (nameEditor);
    addAndMakeVisible (artistEditor);
    for (auto* e : { &linkEditor, &nameEditor, &artistEditor })
        e->onEscapeKey = [this] { close(); }; // (a text field keeps the key to itself)

    tagBox.setEditableText (true);
    tagBox.setTooltip ("Genre tag: pick one from the genre library or type any genre. "
                       "Songs with the same tag are averaged into one target.");
    tagBox.onChange = [this] { storeDraft(); repaint(); };
    tagBox.onOpen = [this] { browseTags(); };
    addAndMakeVisible (tagBox);

    saveButton.getProperties().set ("accent", (juce::int64) theme::good.getARGB());
    saveButton.onClick = [this] { save(); };
    cancelButton.onClick = [this] { close(); };
    addAndMakeVisible (saveButton);
    addAndMakeVisible (cancelButton);

    setVisible (false);
}

ReferenceDialog::~ReferenceDialog()
{
    stopTimer();
}

//==============================================================================
void ReferenceDialog::open (const juce::String& tag, const juce::StringArray& tags)
{
    auto& d = session.draft;
    ownTags = tags;
    tagBox.setText (d.tag.isNotEmpty() ? d.tag : tag, juce::dontSendNotification);

    linkEditor.setText (d.link, false);
    linkInfo = coach::links::parseLink (d.link);
    linkMeta = {};
    nameEditor.setText (d.name, false);
    artistEditor.setText (d.artist, false);
    autoName = autoArtist = {};
    autoStopButton.setToggleState (d.autoStop, juce::dontSendNotification);
    footerMessage = {};
    refreshDevices();

    setSource (d.source);
    setVisible (true);
    toFront (true);
    startTimerHz (15);
    timerCallback();
    if (source == 0 && linkEditor.isShowing())
        linkEditor.grabKeyboardFocus();
}

void ReferenceDialog::browseTags()
{
    if (! onBrowse)
        return;
    GenreBrowser::Request r;
    r.title = "Genre tag of this song";
    r.subtitle = "Songs with the same tag are averaged into one target. For a tag of your own, type it in the dialog.";
    r.ownTitle = "Your tags";
    const auto now = tagBox.getText().trim();
    GenreBrowser::Section mine;
    for (auto& t : ownTags)
    {
        mine.items.push_back ({ "tag:" + t, t, {} });
        if (t.equalsIgnoreCase (now))
            r.current = "tag:" + t;
    }
    r.own = { mine };
    if (r.current.isEmpty())
        if (const auto* genre = coach::GenreLibrary::get().find (now))
            r.current = "preset:" + genre->name;
    r.onPick = [safe = juce::Component::SafePointer<ReferenceDialog> (this)] (const GenreBrowser::Item& item)
    {
        if (safe != nullptr)
            safe->tagBox.setText (item.name, juce::sendNotificationSync);
    };
    onBrowse (std::move (r));
}

void ReferenceDialog::close()
{
    storeDraft();
    stopTimer();
    theme::releaseKeyboard (*this);
    setVisible (false);
}

void ReferenceDialog::storeDraft()
{
    auto& d = session.draft;
    d.source = source;
    d.link = linkEditor.getText();
    d.info = linkInfo;
    d.name = nameEditor.getText();
    d.artist = artistEditor.getText();
    d.tag = tagBox.getText();
}

bool ReferenceDialog::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::escapeKey)
    {
        close();
        return true;
    }
    return false;
}

void ReferenceDialog::setSource (int s)
{
    source = juce::jlimit (0, 2, s);
    for (int i = 0; i < 3; ++i)
        sourceTabs[(size_t) i].setToggleState (i == source, juce::dontSendNotification);
    footerMessage = {};
    storeDraft();
    layoutSource();
    repaint();
}

//==============================================================================
void ReferenceDialog::resized()
{
    const auto b = getLocalBounds();
    const int w = juce::jlimit (560, 800, b.getWidth() - 80);
    const int h = juce::jlimit (480, 720, b.getHeight() - 40);
    box = b.withSizeKeepingCentre (w, h);

    auto r = box.reduced (20, 16);
    auto title = r.removeFromTop (24);
    closeButton.setBounds (title.removeFromRight (74).withSizeKeepingCentre (74, 22));
    r.removeFromTop (8);
    auto tabs = r.removeFromTop (30);
    const int tw = juce::jmin (196, tabs.getWidth() / 3);
    for (auto& t : sourceTabs)
        t.setBounds (tabs.removeFromLeft (tw).withTrimmedRight (4));
    r.removeFromTop (14);

    footerArea = r.removeFromBottom (28);
    saveButton.setBounds (footerArea.removeFromRight (156));
    footerArea.removeFromRight (8);
    cancelButton.setBounds (footerArea.removeFromRight (92));
    footerArea.removeFromRight (12);
    r.removeFromBottom (14);

    fieldsArea = r.removeFromBottom (96);
    {
        auto f = fieldsArea;
        auto row = f.removeFromTop (44);
        nameEditor.setBounds (row.removeFromLeft (row.getWidth() * 55 / 100).withTrimmedTop (16).withTrimmedRight (10));
        artistEditor.setBounds (row.withTrimmedTop (16));
        f.removeFromTop (8);
        tagBox.setBounds (f.removeFromTop (44).withTrimmedTop (16).withWidth (juce::jmin (300, f.getWidth())));
    }
    r.removeFromBottom (14);
    sourceArea = r;
    layoutSource();
}

void ReferenceDialog::layoutSource()
{
    const bool link = source == 0, file = source == 1, daw = source == 2;
    for (juce::Component* c : std::initializer_list<juce::Component*> { &linkEditor, &pasteButton, &openButton, &measureButton,
                                                                         &autoStopButton, &previewButton, &deviceBox })
        c->setVisible (link);
    chooseButton.setVisible (file);
    resetButton.setVisible (daw);

    auto r = sourceArea.reduced (12, 10);
    resultsArea = r.removeFromBottom (50);
    r.removeFromBottom (24); // status line above the results
    if (link)
    {
        r.removeFromTop (20);
        auto row = r.removeFromTop (28);
        openButton.setBounds (row.removeFromRight (106));
        row.removeFromRight (6);
        pasteButton.setBounds (row.removeFromRight (70));
        row.removeFromRight (6);
        linkEditor.setBounds (row);
        r.removeFromTop (6);
        linkInfoArea = r.removeFromTop (22);
        r.removeFromTop (12);

        // instant: the official 30-second preview
        instantHeader = r.removeFromTop (20);
        auto row1 = r.removeFromTop (30);
        previewButton.setBounds (row1.removeFromLeft (170).withSizeKeepingCentre (170, 28));
        row1.removeFromLeft (12);
        previewLiveArea = row1;
        r.removeFromTop (3);
        previewNoteArea = r.removeFromTop (18);
        r.removeFromTop (12);

        // whole song: silent capture of an output nobody listens to
        wholeHeader = r.removeFromTop (26);
        {
            auto h2 = wholeHeader;
            deviceBox.setBounds (h2.removeFromRight (juce::jmin (300, h2.getWidth() / 2)).withSizeKeepingCentre (juce::jmin (300, h2.getWidth() / 2), 24));
        }
        r.removeFromTop (4);
        stepsArea = r.removeFromTop (4 * 18);
        r.removeFromTop (6);
        auto row2 = r.removeFromTop (28);
        measureButton.setBounds (row2.removeFromLeft (130));
        row2.removeFromLeft (6);
        autoStopButton.setBounds (row2.removeFromLeft (100));
        row2.removeFromLeft (12);
        liveArea = row2;
    }
    else if (file)
    {
        r.removeFromTop (20 + 18);
        r.removeFromTop (8);
        auto row = r.removeFromTop (28);
        chooseButton.setBounds (row.removeFromLeft (150));
        row.removeFromLeft (12);
        fileInfoArea = row.withBottom (r.getY() + 60);
    }
    else
    {
        r.removeFromTop (20);
        stepsArea = r.removeFromTop (3 * 17 + 4);
        r.removeFromTop (8);
        auto row = r.removeFromTop (28);
        resetButton.setBounds (row.removeFromLeft (140));
        row.removeFromLeft (12);
        liveArea = row;
    }
}

//==============================================================================
void ReferenceDialog::linkEdited()
{
    linkInfo = coach::links::parseLink (linkEditor.getText());
    linkMeta = {};
    lastEdit = juce::Time::getMillisecondCounterHiRes() * 0.001;
    lookupPending = linkInfo.isValid() && linkInfo.url != session.draft.lookedUp;
    if (linkInfo.isValid() && linkInfo.url == session.draft.lookedUp)
        linkMeta.ok = true; // already looked up earlier (fields hold the result)
    openButton.setEnabled (linkInfo.isValid());
    storeDraft();
    repaint (sourceArea);
}

void ReferenceDialog::applyMetadata (const coach::links::Metadata& md)
{
    linkMeta = md;
    if (md.ok)
    {
        setAutoField (nameEditor, autoName, md.title);
        if (md.artist.isNotEmpty())
            setAutoField (artistEditor, autoArtist, md.artist);
    }
    storeDraft();
    repaint();
}

void ReferenceDialog::setAutoField (juce::TextEditor& ed, juce::String& lastAuto, const juce::String& text)
{
    const auto value = coach::links::oneLine (text);
    // never overwrite what the user typed
    if (ed.getText().trim().isEmpty() || ed.getText() == lastAuto)
    {
        ed.setText (value, false);
        lastAuto = value;
    }
}

void ReferenceDialog::toggleMeasure()
{
    if (session.getMode() == coach::ReferenceSession::Mode::systemAudio && session.isBusy())
        session.stop();
    else
        session.startSystemAudio (autoStopButton.getToggleState(), chosenDeviceId());
    footerMessage = {};
    timerCallback();
}

bool ReferenceDialog::previewPossible() const
{
    if (linkInfo.isValid())
        return linkInfo.isSong();
    return nameEditor.getText().trim().isNotEmpty(); // no link: found by name and artist
}

void ReferenceDialog::togglePreview()
{
    if (session.getMode() == coach::ReferenceSession::Mode::preview && session.isBusy())
        session.stop();
    else if (previewPossible())
        session.startPreview (linkInfo, artistEditor.getText().trim(), nameEditor.getText().trim());
    footerMessage = {};
    timerCallback();
}

void ReferenceDialog::refreshDevices()
{
    deviceBox.clear (juce::dontSendNotification);
    devices.clear();
    if (! coach::ReferenceSession::systemAudioSupported())
    {
        deviceBox.addItem ("Capture needs Windows", 1);
        deviceBox.setSelectedId (1, juce::dontSendNotification);
        deviceBox.setEnabled (false);
        return;
    }
    devices = coach::ReferenceSession::playbackDevices();
    const auto saved = coach::ReferenceSession::getSavedCaptureDevice();
    juce::String defaultName;
    for (auto& d : devices)
        if (d.isDefault)
            defaultName = d.name;
    deviceBox.addItem ("Default output" + (defaultName.isNotEmpty() ? " - " + defaultName : juce::String()), 1);
    int selected = 1;
    for (size_t i = 0; i < devices.size(); ++i)
    {
        deviceBox.addItem (devices[i].name, (int) i + 2);
        if (saved.isNotEmpty() && devices[i].id == saved)
            selected = (int) i + 2;
    }
    deviceBox.setSelectedId (selected, juce::dontSendNotification);
    deviceBox.setEnabled (true);
}

juce::String ReferenceDialog::chosenDeviceId() const
{
    const int i = deviceBox.getSelectedId() - 2;
    return i >= 0 && i < (int) devices.size() ? devices[(size_t) i].id : juce::String();
}

void ReferenceDialog::chooseFile()
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    chooser = std::make_unique<juce::FileChooser> ("Choose a reference song", juce::File(), formats.getWildcardForAllFormats());
    juce::Component::SafePointer<ReferenceDialog> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [safe] (const juce::FileChooser& fc)
                          {
                              if (safe != nullptr && fc.getResult().existsAsFile())
                                  safe->startFile (fc.getResult());
                          });
}

void ReferenceDialog::startFile (const juce::File& f)
{
    setSource (1);
    session.startFile (f);
    footerMessage = {};
    timerCallback();
}

bool ReferenceDialog::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files)
        if (isAudioFile (f))
            return true;
    return false;
}

void ReferenceDialog::filesDropped (const juce::StringArray& files, int, int)
{
    dragOver = false;
    for (auto& f : files)
        if (isAudioFile (f))
        {
            startFile (juce::File (f));
            break;
        }
    repaint();
}

//==============================================================================
void ReferenceDialog::timerCallback()
{
    const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;

    // metadata: look a link up once the user stopped typing
    if (lookupPending && now - lastEdit > 0.45)
    {
        lookupPending = false;
        session.lookUp (linkInfo);
    }
    coach::links::LinkInfo forLink;
    coach::links::Metadata md;
    if (session.takeLookup (forLink, md) && forLink.url == linkInfo.url)
    {
        session.draft.lookedUp = forLink.url;
        applyMetadata (md);
    }

    // file analysis finished: name the song after its tags / file name
    const auto mode = session.getMode();
    const auto phase = session.getPhase();
    if ((mode == coach::ReferenceSession::Mode::file || mode == coach::ReferenceSession::Mode::preview)
        && phase == coach::ReferenceSession::Phase::finished)
    {
        const auto info = session.getFileInfo();
        setAutoField (nameEditor, autoName, info.title);
        if (info.artist.isNotEmpty())
            setAutoField (artistEditor, autoArtist, info.artist);
    }

    const bool capturing = mode == coach::ReferenceSession::Mode::systemAudio && session.isBusy();
    const bool previewing = mode == coach::ReferenceSession::Mode::preview && session.isBusy();
    measureButton.setButtonText (capturing ? "STOP" : "MEASURE");
    measureButton.getProperties().set ("accent", (juce::int64) (capturing ? theme::bad : theme::magenta).getARGB());
    measureButton.setEnabled (coach::ReferenceSession::systemAudioSupported() && ! previewing);
    measureButton.setTooltip (coach::ReferenceSession::systemAudioSupported()
                                  ? (capturing ? "Stop and keep what was measured"
                                               : "Measure the whole song while it plays into the output chosen under CAPTURE FROM (nothing is recorded)")
                                  : "Measuring the computer's audio needs Windows - use ANALYSE PREVIEW");
    deviceBox.setEnabled (coach::ReferenceSession::systemAudioSupported() && ! capturing);

    previewButton.setButtonText (previewing ? "CANCEL" : "ANALYSE PREVIEW");
    previewButton.setEnabled (previewing || (! capturing && previewPossible()));
    previewButton.setTooltip (capturing ? "A whole-song measurement is running - stop it first"
                              : previewPossible() ? "Fetch the song's official 30-second preview and analyse it now (nothing plays, nothing is saved)"
                              : linkInfo.isValid() ? "Use a link to one song"
                                                   : "Paste a song link, or type the song's name and artist");
    chooseButton.setEnabled (! (mode == coach::ReferenceSession::Mode::file && session.isBusy()));
    openButton.setEnabled (linkInfo.isValid());

    coach::ReferenceMetrics m;
    juce::String why;
    saveButton.setEnabled (currentMeasurement (m, why));
    measureButton.repaint();
    repaint (sourceArea);
    repaint (footerArea);
}

//==============================================================================
bool ReferenceDialog::dawMeasurement (coach::ReferenceMetrics& m, juce::String& why) const
{
    const auto snap = proc.getCoachSnapshot();
    const auto impact = proc.getBassImpact();
    auto band = coach::computeMetrics (snap, false);
    const ml::BassImpactSnapshot::Values* values = &impact.integrated;
    bool ok = band.valid && impact.integrated.valid (8.0);
    if (! ok)
    {
        band = coach::computeMetrics (snap, true);
        values = &impact.live;
        ok = band.valid && impact.live.valid (3.0);
    }
    if (! ok)
    {
        why = "Nothing measured yet - play the reference through UTILITYZER first";
        return false;
    }
    m = coach::measure (band, *values, proc.getTruePeakMaxDb());
    return true;
}

bool ReferenceDialog::currentMeasurement (coach::ReferenceMetrics& m, juce::String& why) const
{
    using Mode = coach::ReferenceSession::Mode;
    using Phase = coach::ReferenceSession::Phase;
    if (source == 2)
        return dawMeasurement (m, why);

    const auto mode = session.getMode();
    const bool ours = source == 0 ? (mode == Mode::systemAudio || mode == Mode::preview) : mode == Mode::file;
    if (! ours || session.getPhase() == Phase::idle)
    {
        why = source == 1 ? "Choose or drop an audio file first"
            : coach::ReferenceSession::systemAudioSupported() ? "Press ANALYSE PREVIEW (instant) or MEASURE (the whole song) first"
                                                              : "Press ANALYSE PREVIEW first";
        return false;
    }
    if (session.isBusy())
    {
        why = mode == Mode::preview ? "Fetching and analysing the preview..."
            : mode == Mode::systemAudio ? "Measuring - AUTO-STOP finishes with the song, or press STOP"
                                        : "Still analysing...";
        return false;
    }
    if (session.getPhase() == Phase::failed)
    {
        why = session.getStatus();
        return false;
    }
    return session.getResult (m, why);
}

void ReferenceDialog::save()
{
    coach::ReferenceMetrics m;
    juce::String why;
    if (! currentMeasurement (m, why))
    {
        footerMessage = why;
        footerColour = theme::bad;
        repaint (footerArea);
        return;
    }

    const bool fromPreview = source == 0 && session.getMode() == coach::ReferenceSession::Mode::preview;
    coach::Reference r;
    r.name = nameEditor.getText().trim();
    if (r.name.isEmpty())
        r.name = source == 1 || fromPreview ? session.getFileInfo().title : linkMeta.title;
    if (r.name.isEmpty())
        r.name = "Reference";
    r.artist = artistEditor.getText().trim();
    if (r.artist.isEmpty() && fromPreview)
        r.artist = session.getFileInfo().artist;
    r.tag = tagBox.getText().trim();
    r.source = source == 2 ? juce::String ("daw") : source == 1 ? juce::String ("file")
             : linkInfo.isValid() ? coach::links::serviceKey (linkInfo.service) + (fromPreview ? "-preview" : "")
             : fromPreview ? juce::String ("preview") : juce::String ("system");
    if (source == 0 && linkInfo.isValid())
        r.url = linkInfo.url;
    if (source == 1)
        r.path = session.getFileInfo().path; // lets the A/B player open the song later
    r.m = m;

    coach::ReferenceLibrary lib;
    lib.load();
    const auto id = lib.add (r);
    if (! lib.save())
    {
        footerMessage = "Could not write " + coach::ReferenceLibrary::libraryFile().getFullPathName();
        footerColour = theme::bad;
        repaint (footerArea);
        return;
    }

    auto& d = session.draft;
    d.link = d.name = d.artist = d.lookedUp = {};
    d.info = {};
    linkEditor.clear();
    nameEditor.clear();
    artistEditor.clear();
    linkInfo = {};
    linkMeta = {};
    autoName = autoArtist = {};

    const auto key = r.tag.isNotEmpty() ? "avg:" + r.tag : "ref:" + id;
    const auto msg = "Saved '" + r.displayName() + "'. Press RESET and play your mix to compare.";
    close();
    if (onSaved)
        onSaved (key, msg);
}

//==============================================================================
juce::String ReferenceDialog::clock (double seconds)
{
    const int s = juce::jmax (0, (int) seconds);
    return juce::String (s / 60) + ":" + juce::String (s % 60).paddedLeft ('0', 2);
}

void ReferenceDialog::paintResults (juce::Graphics& g, juce::Rectangle<float> area,
                                    const ml::BassImpactSnapshot::Values* v, float truePeakDb)
{
    const bool valid = v != nullptr && v->seconds >= 0.4 && v->mixLufs > -150.0;
    const char* labels[6] = { "MIX", "BASS", "BASS RMS", "BASS PEAK", "BASS IMPACT", "TRUE PEAK" };
    const char* units[6] = { "LUFS", "LUFS", "dBFS", "dBFS", "LU", "dBTP" };
    double values[6] = {};
    if (valid)
    {
        values[0] = v->mixLufs;
        values[1] = v->bassLufs;
        values[2] = v->bassRmsDb;
        values[3] = v->bassPeakDb;
        values[4] = v->impactLu();
        values[5] = truePeakDb;
    }

    const float cw = area.getWidth() / 6.0f;
    for (int i = 0; i < 6; ++i)
    {
        auto cell = juce::Rectangle<float> (area.getX() + (float) i * cw, area.getY(), cw - 6.0f, area.getHeight());
        const auto shape = theme::chamfer (cell, 6.0f, false, true, false, false);
        g.setColour (theme::panelHi.withAlpha (0.8f));
        g.fillPath (shape);
        g.setColour (i < 5 && i > 0 ? theme::magenta.withAlpha (0.35f) : theme::edge);
        g.strokePath (shape, juce::PathStrokeType (1.0f));

        auto c = cell.reduced (8.0f, 5.0f);
        g.setFont (theme::label (9.0f));
        g.setColour (theme::dim);
        g.drawText (labels[i], c.removeFromTop (12.0f), juce::Justification::centredLeft, true);
        auto valueRow = c;
        g.setFont (theme::mono (10.5f));
        g.setColour (theme::faint);
        g.drawText (units[i], valueRow.removeFromRight (34.0f), juce::Justification::bottomRight);
        const bool show = valid && values[i] > -150.0;
        g.setFont (theme::mono (18.0f));
        g.setColour (show ? (i == 0 ? theme::text : i == 5 && values[i] > 0.0 ? theme::bad : theme::cyan) : theme::faint);
        g.drawText (show ? theme::formatDb (values[i], 1) : juce::String ("-"), valueRow, juce::Justification::bottomLeft, true);
    }
}

void ReferenceDialog::paint (juce::Graphics& g)
{
    g.fillAll (theme::bg.withAlpha (0.84f));

    const auto bx = box.toFloat();
    const auto shape = theme::chamfer (bx, 14.0f);
    g.setColour (theme::panel);
    g.fillPath (shape);
    theme::textureFill (g, shape);
    g.setColour (theme::yellow.withAlpha (0.7f));
    g.strokePath (shape, juce::PathStrokeType (1.0f));
    g.fillRect (bx.getX() + 20.0f, bx.getY(), 60.0f, 2.0f);

    auto r = box.reduced (20, 16).toFloat();
    g.setFont (theme::label (14.0f));
    g.setColour (theme::yellow);
    g.drawText ("ADD REFERENCE SONG", r.removeFromTop (24.0f), juce::Justification::centredLeft);

    // source area
    const auto sa = sourceArea.toFloat();
    const auto inset = theme::chamfer (sa, 9.0f, false, true, false, true);
    g.setColour (dragOver ? theme::yellow.withAlpha (0.08f) : theme::bg.withAlpha (0.55f));
    g.fillPath (inset);
    g.setColour (dragOver ? theme::yellow : theme::edge);
    g.strokePath (inset, juce::PathStrokeType (dragOver ? 1.5f : 1.0f));

    const auto content = sa.reduced (12.0f, 10.0f);
    if (source == 0)
        paintLinkSource (g, content);
    else if (source == 1)
        paintFileSource (g, content);
    else
        paintDawSource (g, content);

    // field captions
    g.setFont (theme::label (9.5f));
    g.setColour (theme::faint);
    g.drawText ("NAME", nameEditor.getBounds().toFloat().translated (0.0f, -15.0f).withHeight (13.0f), juce::Justification::bottomLeft);
    g.drawText ("ARTIST", artistEditor.getBounds().toFloat().translated (0.0f, -15.0f).withHeight (13.0f), juce::Justification::bottomLeft);
    g.drawText ("GENRE TAG  //  SAME TAG = AVERAGED INTO ONE TARGET",
                tagBox.getBounds().toFloat().translated (0.0f, -15.0f).withHeight (13.0f).withWidth ((float) fieldsArea.getWidth()),
                juce::Justification::bottomLeft);

    // typical reference artists of the chosen genre: what to search for and capture
    if (const auto* genre = coach::GenreLibrary::get().find (tagBox.getText()))
    {
        auto hint = tagBox.getBounds().toFloat().withX ((float) tagBox.getRight() + 14.0f)
                        .withRight ((float) fieldsArea.getRight()).withTrimmedTop (-15.0f);
        if (hint.getWidth() > 120.0f)
        {
            g.setFont (theme::label (9.5f));
            g.setColour (theme::faint);
            g.drawText (genre->refs.isNotEmpty() ? "TYPICAL REFERENCES" : genre->family.toUpperCase(),
                        hint.removeFromTop (13.0f), juce::Justification::bottomLeft);
            g.setFont (theme::font (12.0f));
            g.setColour (theme::dim);
            g.drawFittedText (genre->refs.isNotEmpty() ? genre->refs : genre->group + "  -  " + genre->note,
                              hint.withTrimmedTop (3.0f).toNearestInt(), juce::Justification::topLeft, 2, 0.85f);
        }
    }

    // footer: why SAVE is not possible yet, or an error
    juce::String msg = footerMessage;
    auto colour = footerColour;
    if (msg.isEmpty())
    {
        coach::ReferenceMetrics m;
        juce::String why;
        if (currentMeasurement (m, why))
        {
            msg = "Ready - name it and SAVE";
            colour = theme::good;
        }
        else
        {
            msg = why;
            colour = theme::dim;
        }
    }
    g.setFont (theme::font (12.5f));
    g.setColour (colour);
    g.drawFittedText (msg, footerArea, juce::Justification::centredLeft, 2, 0.9f);
}

void ReferenceDialog::paintLinkSource (juce::Graphics& g, juce::Rectangle<float> r)
{
    using Phase = coach::ReferenceSession::Phase;
    using Mode = coach::ReferenceSession::Mode;
    g.setFont (theme::label (10.5f));
    g.setColour (theme::dim);
    g.drawText ("PASTE A LINK", r.removeFromTop (18.0f), juce::Justification::centredLeft);
    g.setFont (theme::font (11.5f));
    g.setColour (theme::faint);
    g.drawText ("Spotify  /  Apple Music  /  TIDAL  /  YouTube Music  /  YouTube  /  SoundCloud",
                juce::Rectangle<float> (r.getX() + 110.0f, r.getY() - 18.0f, r.getWidth() - 110.0f, 18.0f),
                juce::Justification::centredRight, true);

    // ---- what the link is ----
    auto info = linkInfoArea.toFloat();
    const auto text = linkEditor.getText().trim();
    if (linkInfo.isValid())
    {
        const auto c = serviceColour (linkInfo.service);
        const auto name = coach::links::serviceName (linkInfo.service).toUpperCase();
        const float tw = juce::jmax (70.0f, theme::textWidth (theme::label (10.0f), name) + 22.0f);
        theme::tag (g, info.removeFromLeft (tw).reduced (0.0f, 2.0f), name, c, true);
        info.removeFromLeft (8.0f);
        g.setFont (theme::mono (12.0f));
        g.setColour (theme::faint);
        const auto kind = linkInfo.kind.toUpperCase();
        g.drawText (kind, info.removeFromLeft (64.0f), juce::Justification::centredLeft);

        juce::String line;
        auto lineColour = theme::text;
        if (session.isLookingUp() || lookupPending)
        {
            line = "looking up the song...";
            lineColour = theme::dim;
        }
        else if (linkMeta.ok || nameEditor.getText().isNotEmpty())
        {
            const auto title = nameEditor.getText().isNotEmpty() ? nameEditor.getText() : linkMeta.title;
            const auto artist = artistEditor.getText().isNotEmpty() ? artistEditor.getText() : linkMeta.artist;
            line = juce::String (juce::CharPointer_UTF8 ("\xe2\x80\x9c")) + title + juce::String (juce::CharPointer_UTF8 ("\xe2\x80\x9d"))
                   + (artist.isNotEmpty() ? "  -  " + artist : juce::String());
            if (linkMeta.genre.isNotEmpty())
                line << "   [" << linkMeta.genre << "]";
        }
        else
        {
            line = "couldn't look the song up - type its name below";
            lineColour = theme::yellow;
        }
        if (! linkInfo.isSong())
        {
            line = "this is " + juce::String (linkInfo.kind == "album" || linkInfo.kind == "artist" ? "an " : "a ")
                   + linkInfo.kind + " link - use a link to one song";
            lineColour = theme::yellow;
        }
        g.setFont (theme::font (13.0f));
        g.setColour (lineColour);
        g.drawText (line, info, juce::Justification::centredLeft, true);
    }
    else
    {
        g.setFont (theme::font (12.5f));
        g.setColour (text.isEmpty() ? theme::faint : theme::yellow);
        g.drawText (text.isEmpty() ? "No link? Type the song's name and artist below - ANALYSE PREVIEW finds it by name."
                                   : "Not a link UTILITYZER knows - use a song link from one of the services above",
                    info, juce::Justification::centredLeft, true);
    }

    const auto mode = session.getMode();
    const auto phase = session.getPhase();
    const auto& a = session.getAnalyzer();
    const bool preview = mode == Mode::preview, capture = mode == Mode::systemAudio;
    const bool blink = (juce::Time::getMillisecondCounter() / 450) % 2 == 0;

    auto header = [&g] (juce::Rectangle<int> area, const juce::String& title, const juce::String& sub, juce::Colour c)
    {
        auto h = area.toFloat();
        g.setColour (c);
        theme::diamond (g, { h.getX() + 4.0f, h.getCentreY() }, 3.5f);
        h.removeFromLeft (14.0f);
        g.setFont (theme::label (10.5f));
        const float tw = theme::textWidth (theme::label (10.5f), title) + 4.0f;
        g.drawText (title, h.removeFromLeft (tw), juce::Justification::centredLeft);
        g.setFont (theme::label (10.0f));
        g.setColour (theme::dim);
        g.drawText ("  //  " + sub, h, juce::Justification::centredLeft, true);
    };

    // ---- instant: the official 30-second preview ----
    header (instantHeader, "INSTANT", "THE OFFICIAL 30-SECOND PREVIEW", theme::cyan);
    {
        auto live = previewLiveArea.toFloat();
        const auto status = session.getStatus();
        if (preview && phase == Phase::waiting)
        {
            g.setColour (theme::cyan);
            if (blink)
                theme::diamond (g, { live.getX() + 5.0f, live.getCentreY() }, 4.0f);
            g.setFont (theme::font (12.5f));
            g.setColour (theme::text);
            g.drawText (status, live.withTrimmedLeft (16.0f), juce::Justification::centredLeft, true);
        }
        else if (preview && phase == Phase::running)
        {
            auto bar = live.withSizeKeepingCentre (live.getWidth(), 8.0f);
            g.setColour (theme::edge);
            g.fillRect (bar);
            g.setGradientFill (juce::ColourGradient (theme::cyan, bar.getX(), 0.0f, theme::magenta, bar.getRight(), 0.0f, false));
            g.fillRect (bar.withWidth (bar.getWidth() * juce::jlimit (0.0f, 1.0f, session.getProgress())));
        }
        else if (preview && phase == Phase::finished)
        {
            const auto fi = session.getFileInfo();
            juce::String txt = "DONE  " + clock (fi.seconds) + " of ";
            txt << juce::String (juce::CharPointer_UTF8 ("\xe2\x80\x9c")) << fi.title << juce::String (juce::CharPointer_UTF8 ("\xe2\x80\x9d"));
            if (fi.artist.isNotEmpty())
                txt << " - " << fi.artist;
            txt << "  (" << fi.previewService << ", " << juce::String (fi.analysisSeconds, 1) << " s)";
            g.setFont (theme::mono (12.5f));
            g.setColour (theme::good);
            g.drawFittedText (txt, live.toNearestInt(), juce::Justification::centredLeft, 2, 0.85f);
        }
        else if (preview && phase == Phase::failed)
        {
            g.setFont (theme::font (12.0f));
            g.setColour (theme::bad);
            g.drawFittedText (status, live.toNearestInt(), juce::Justification::centredLeft, 2, 0.85f);
        }
        else
        {
            g.setFont (theme::font (12.5f));
            g.setColour (theme::dim);
            g.drawFittedText ("Measured in a second or two - nothing plays, nothing is saved.", live.toNearestInt(),
                              juce::Justification::centredLeft, 2, 0.9f);
        }
        g.setFont (theme::font (11.5f));
        g.setColour (theme::faint);
        g.drawText ("Spotify's own preview, or the same song found on Deezer. It is the hook, as a lossy MP3: a quick, close target.",
                    previewNoteArea.toFloat(), juce::Justification::centredLeft, true);
    }

    // ---- whole song: silent capture in the background ----
    header (wholeHeader.withRight (deviceBox.getX() - 8), "WHOLE SONG", "SILENT, IN THE BACKGROUND", theme::magenta);
    g.setFont (theme::label (9.5f));
    g.setColour (theme::faint);
    g.drawText ("CAPTURE FROM", deviceBox.getBounds().toFloat().translated (-96.0f, 0.0f).withWidth (90.0f),
                juce::Justification::centredRight);

    auto steps = stepsArea.toFloat();
    const juce::String lines[4] = {
        "Silent: in Windows Volume mixer, set the player's output to one you don't listen to.",
        "Pick that output under CAPTURE FROM (a spare output, or a virtual cable like VB-CABLE).",
        "Press MEASURE, then OPEN SONG and play it - player normalisation off, volume 100 %.",
        "It runs in the background: close this window and keep working. AUTO-STOP ends it."
    };
    for (int i = 0; i < 4; ++i)
    {
        auto line = steps.removeFromTop (18.0f);
        g.setFont (theme::mono (11.5f));
        g.setColour (theme::magenta);
        g.drawText (juce::String (i + 1), line.removeFromLeft (16.0f), juce::Justification::centredLeft);
        g.setFont (theme::font (12.0f));
        g.setColour (theme::text.withAlpha (0.85f));
        g.drawText (lines[i], line, juce::Justification::centredLeft, true);
    }

    // ---- live readout of the capture ----
    auto live = liveArea.toFloat();
    g.setFont (theme::mono (13.0f));
    if (! coach::ReferenceSession::systemAudioSupported())
    {
        g.setFont (theme::font (11.5f));
        g.setColour (theme::yellow);
        g.drawFittedText ("Capturing needs Windows. Here: ANALYSE PREVIEW, AUDIO FILE, or THIS TRACK.",
                          live.toNearestInt(), juce::Justification::centredLeft, 2, 0.9f);
    }
    else if (capture && phase == Phase::waiting)
    {
        g.setColour (theme::dim);
        g.drawText (juce::String (blink ? "o " : "  ") + "waiting for sound...", live, juce::Justification::centredLeft);
    }
    else if (capture && phase == Phase::running)
    {
        const auto impact = a.getBassImpact();
        juce::String txt = clock (a.getSeconds()) + "   M " + theme::formatDb (a.getMomentary(), 1) + " LUFS";
        if (impact.live.valid (1.0))
            txt << "   bass/mix " << theme::formatDb (impact.live.bassToMixLu(), 1) << " LU";
        g.setColour (theme::magenta);
        if (blink)
            theme::diamond (g, { live.getX() + 5.0f, live.getCentreY() }, 4.0f);
        g.setColour (theme::text);
        g.drawFittedText (txt, live.withTrimmedLeft (16.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
    }
    else if (capture && phase == Phase::finished)
    {
        g.setColour (theme::good);
        g.drawText ("DONE  " + clock (a.getSeconds()) + " measured", live, juce::Justification::centredLeft, true);
    }
    else if (capture && phase == Phase::failed)
    {
        g.setFont (theme::font (11.5f));
        g.setColour (theme::bad);
        g.drawFittedText (session.getStatus(), live.toNearestInt(), juce::Justification::centredLeft, 2, 0.85f);
    }

    // ---- status line above the results ----
    auto bottom = resultsArea.toFloat().translated (0.0f, -22.0f).withHeight (18.0f);
    const bool defaultOutput = chosenDeviceId().isEmpty();
    g.setFont (theme::font (11.5f));
    if (capture && session.isBusy() && defaultOutput && proc.getLoudness().getMomentary() > -50.0f)
    {
        g.setColour (theme::yellow);
        g.drawText ("Your DAW is playing - pause it, or it is measured too when it uses the same output.", bottom,
                    juce::Justification::centredLeft, true);
    }
    else if (capture && phase == Phase::running)
    {
        g.setColour (theme::faint);
        g.drawText (session.getStatus(), bottom, juce::Justification::centredLeft, true);
    }
    else if ((capture || preview) && phase == Phase::finished)
    {
        coach::ReferenceMetrics m;
        juce::String why;
        const bool ok = session.getResult (m, why);
        g.setColour (ok ? (preview ? theme::dim : theme::good) : theme::yellow);
        g.drawText (! ok ? why
                    : preview ? juce::String ("From the 30-s preview: the hook's loudness and balance. MEASURE the whole song for the exact numbers.")
                              : session.getStatus(),
                    bottom, juce::Justification::centredLeft, true);
    }

    const auto impact = a.getBassImpact();
    paintResults (g, resultsArea.toFloat(), (capture || preview) && phase != Phase::failed ? &impact.integrated : nullptr, a.getTruePeakDb());
}

void ReferenceDialog::paintFileSource (juce::Graphics& g, juce::Rectangle<float> r)
{
    using Phase = coach::ReferenceSession::Phase;
    {
        const bool mine = session.getMode() == coach::ReferenceSession::Mode::file;
        const auto impact = session.getAnalyzer().getBassImpact();
        paintResults (g, resultsArea.toFloat(), mine && session.getPhase() != Phase::failed ? &impact.integrated : nullptr,
                      session.getAnalyzer().getTruePeakDb());
    }
    g.setFont (theme::label (10.5f));
    g.setColour (theme::dim);
    g.drawText ("ANALYSE A FILE YOU OWN", r.removeFromTop (20.0f), juce::Justification::centredLeft);
    g.setFont (theme::font (12.0f));
    g.setColour (theme::faint);
    g.drawText ("WAV, AIFF, FLAC, OGG, MP3 (+ M4A / AAC on Mac and Windows)  -  or drop the file on this window",
                r.removeFromTop (18.0f), juce::Justification::centredLeft, true);

    const bool ours = session.getMode() == coach::ReferenceSession::Mode::file;
    const auto info = session.getFileInfo();
    auto area = fileInfoArea.toFloat();
    auto nameRow = area.removeFromTop (28.0f);
    g.setFont (theme::mono (13.0f));
    g.setColour (ours ? theme::text : theme::faint);
    g.drawText (ours ? info.fileName : juce::String ("no file yet"), nameRow, juce::Justification::centredLeft, true);

    auto below = r.withTop ((float) fileInfoArea.getY() + 40.0f);
    if (ours)
    {
        // progress bar
        auto bar = below.removeFromTop (8.0f);
        g.setColour (theme::edge);
        g.fillRect (bar);
        const float p = session.getPhase() == Phase::finished ? 1.0f : session.getProgress();
        g.setGradientFill (juce::ColourGradient (theme::yellow, bar.getX(), 0.0f, theme::magenta, bar.getRight(), 0.0f, false));
        g.fillRect (bar.withWidth (bar.getWidth() * juce::jlimit (0.0f, 1.0f, p)));
        below.removeFromTop (8.0f);

        g.setFont (theme::mono (12.0f));
        g.setColour (theme::dim);
        juce::String details;
        if (info.seconds > 0.0)
            details << clock (info.seconds) << "   " << juce::String (info.sampleRate / 1000.0, 1) << " kHz   ";
        details << session.getStatus();
        g.setColour (session.getPhase() == Phase::failed ? theme::bad : theme::dim);
        g.drawFittedText (details, below.removeFromTop (34.0f).toNearestInt(), juce::Justification::topLeft, 2, 0.9f);

        if (session.getPhase() == Phase::finished)
        {
            coach::ReferenceMetrics m;
            juce::String why;
            if (! session.getResult (m, why))
            {
                g.setFont (theme::font (11.5f));
                g.setColour (theme::yellow);
                g.drawText (why, resultsArea.toFloat().translated (0.0f, -22.0f).withHeight (18.0f), juce::Justification::centredLeft, true);
            }
        }
    }
    else
    {
        g.setFont (theme::font (12.5f));
        g.setColour (theme::dim);
        g.drawFittedText ("The whole song is read faster than real time - the most accurate way to measure a reference you own "
                          "(a lossless file from Bandcamp, Beatport, your own masters...).",
                          below.removeFromTop (40.0f).toNearestInt(), juce::Justification::topLeft, 2, 0.9f);
    }
}

void ReferenceDialog::paintDawSource (juce::Graphics& g, juce::Rectangle<float> r)
{
    g.setFont (theme::label (10.5f));
    g.setColour (theme::dim);
    g.drawText ("MEASURE WHAT PLAYS THROUGH UTILITYZER", r.removeFromTop (20.0f), juce::Justification::centredLeft);

    auto steps = stepsArea.toFloat();
    const juce::String lines[3] = { "Put the reference on a track that runs through UTILITYZER (e.g. drag the file into your DAW).",
                                    "Press RESET METERS, then play it from the start.",
                                    "Play it to the end (at least 10 s), then name it and SAVE." };
    for (int i = 0; i < 3; ++i)
    {
        auto line = steps.removeFromTop (17.0f);
        g.setFont (theme::mono (11.5f));
        g.setColour (theme::yellow);
        g.drawText (juce::String (i + 1), line.removeFromLeft (16.0f), juce::Justification::centredLeft);
        g.setFont (theme::font (12.0f));
        g.setColour (theme::text.withAlpha (0.85f));
        g.drawText (lines[i], line, juce::Justification::centredLeft, true);
    }

    const auto impact = proc.getBassImpact();
    g.setFont (theme::mono (13.0f));
    g.setColour (impact.integrated.valid (8.0) ? theme::text : theme::dim);
    g.drawText (clock (impact.integrated.seconds) + " of music since RESET   mix " + theme::formatDb (proc.getLoudness().getIntegrated(), 1)
                    + " LUFS",
                liveArea.toFloat(), juce::Justification::centredLeft, true);

    paintResults (g, resultsArea.toFloat(), &impact.integrated, proc.getTruePeakMaxDb());
    juce::ignoreUnused (r);
}
