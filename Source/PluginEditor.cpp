#include "PluginEditor.h"

namespace
{
const char* viewNames[ui::numViewModes] = { "STEREO", "LEFT", "RIGHT", "MID", "SIDE", "M+S" };
const char* listenNames[5] = { "STEREO", "L", "R", "MID", "SIDE" };
}

AudioColorView::AudioColorView (AudioColorProcessor& p)
    : proc (p), hub (p),
      spectrum (hub, p), bands (p), scope (hub, p), loudness (p), scalePanel (p), chainPanel (p), bass (hub, p), coachPanel (hub, p),
      utilityPanel (p), widthPanel (hub, p), vectorScope (hub, p), preview (p), deltaPanel (p), abPanel (p), referenceDialog (p)
{
    setLookAndFeel (&lnf);
    ui::ensureDefaults (proc.uiState);

    // ---- pages ----
    const char* pageNames[2] = { "ANALYZER", "UTILITY" };
    const char* pageTips[2] = { "Loudness, spectrum, oscilloscope, bass room and feedback",
                                "Gain, polarity, phase offset, DC, multiband stereo width, format preview with dither, "
                                "and delta listening" };
    for (int i = 0; i < 2; ++i)
    {
        auto& t = pageTabs[(size_t) i];
        t.setButtonText (pageNames[i]);
        t.setRadioGroupId (1000);
        t.getProperties().set ("tab", true);
        t.setColour (juce::TextButton::buttonOnColourId, i == 0 ? theme::cyan : theme::violet);
        t.setTooltip (pageTips[i]);
        t.onClick = [this, i] { proc.uiState.setProperty (ui::page, i, nullptr); };
        addAndMakeVisible (t);
    }
    pageValue.referTo (proc.uiState.getPropertyAsValue (ui::page, nullptr));
    pageValue.addListener (this);
    chainPanel.onOpen = [this] { proc.uiState.setProperty (ui::page, (int) utilityPage, nullptr); };

    // ---- display view (what you SEE) ----
    for (int i = 0; i < ui::numViewModes; ++i)
    {
        auto& b = viewButtons[(size_t) i];
        b.setButtonText (viewNames[i]);
        b.setRadioGroupId (1001);
        b.setColour (juce::TextButton::buttonOnColourId, theme::cyan);
        b.setTooltip ("Show the analyzers in this channel mode (does not change what you hear)");
        b.onClick = [this, i] { proc.uiState.setProperty (ui::viewMode, i, nullptr); };
        addAndMakeVisible (b);
    }
    viewValue.referTo (proc.uiState.getPropertyAsValue (ui::viewMode, nullptr));
    viewValue.addListener (this);
    updateViewButtons();

    // ---- listen mode (what you HEAR) ----
    for (int i = 0; i < 5; ++i)
    {
        auto& b = listenButtons[(size_t) i];
        b.setButtonText (listenNames[i]);
        b.setRadioGroupId (1002);
        b.setColour (juce::TextButton::buttonOnColourId, theme::magenta);
        b.setTooltip ("What you hear: Stereo, L (left channel, left speaker only), R (right channel, right speaker only), Mid (mono) or Side");
        b.onClick = [this, i] { if (listenAttachment) listenAttachment->setValueAsCompleteGesture ((float) i); };
        addAndMakeVisible (b);
    }
    listenAttachment = std::make_unique<juce::ParameterAttachment> (
        *proc.apvts.getParameter (ParamIDs::listenMode), [this] (float v) { updateListenButtons ((int) v); }, nullptr);
    listenAttachment->sendInitialUpdate();

    resetButton.setTooltip ("Reset integrated loudness, LRA, peaks and the bass feedback statistics");
    resetButton.getProperties().set ("accent", (juce::int64) theme::magenta.getARGB());
    resetButton.onClick = [this] { proc.requestReset(); };
    addAndMakeVisible (resetButton);

    // ---- delta badge: replaces the LISTEN caption while a delta is playing ----
    deltaBadge.setColour (juce::TextButton::buttonOnColourId, theme::magenta);
    deltaBadge.setToggleState (true, juce::dontSendNotification);
    deltaBadge.onClick = [this]
    {
        if (auto* param = proc.apvts.getParameter (ParamIDs::deltaStage))
        {
            param->beginChangeGesture();
            param->setValueNotifyingHost (0.0f);
            param->endChangeGesture();
        }
    };
    addChildComponent (deltaBadge);

    // ---- A/B badge: replaces the LISTEN caption while the reference plays ----
    refBadge.setButtonText ("B  REF");
    refBadge.setColour (juce::TextButton::buttonOnColourId, theme::warn);
    refBadge.setToggleState (true, juce::dontSendNotification);
    refBadge.setTooltip ("You hear the A/B reference song, not your master (the meters still measure your master). Click to go back to A");
    refBadge.onClick = [this] { proc.setListeningToReference (false); };
    addChildComponent (refBadge);

    // ---- system & security overlay ----
    infoButton.getProperties().set ("keepCase", true);
    infoButton.setTooltip ("About UTILITYZER: version, TPM 2.0 and Memory integrity support, and how this build is protected");
    infoButton.onClick = [this] { openSystemPanel(); };
    addAndMakeVisible (infoButton);

    // ---- spectrum controls ----
    for (int order = 11; order <= 15; ++order)
        fftSize.addItem (juce::String (1 << order), order);
    fftSize.getSelectedIdAsValue().referTo (proc.uiState.getPropertyAsValue (ui::fftOrder, nullptr));
    fftSize.setTooltip ("FFT size: bigger = finer bass resolution, slower response");

    tilt.addItem ("0 dB/oct", 1);
    tilt.addItem ("3 dB/oct", 2);
    tilt.addItem ("4.5 dB/oct", 3);
    tilt.addItem ("6 dB/oct", 4);
    tilt.getSelectedIdAsValue().referTo (proc.uiState.getPropertyAsValue (ui::tilt, nullptr));
    tilt.setTooltip ("Display tilt around 1 kHz: 4.5 dB/oct makes a balanced mix look roughly flat");

    range.addItem ("60 dB", 60);
    range.addItem ("90 dB", 90);
    range.addItem ("120 dB", 120);
    range.getSelectedIdAsValue().referTo (proc.uiState.getPropertyAsValue (ui::rangeDb, nullptr));

    for (auto* c : { &fftSize, &tilt, &range })
        addAndMakeVisible (c);

    setupSlider (response, 20.0, 3000.0, 1.0, 300.0, ui::response, [] (double v) { return juce::String ((int) v) + " ms"; });
    response.setTooltip ("Spectrum release time (averaging)");

    peakHold.setClickingTogglesState (true);
    peakHold.getToggleStateValue().referTo (proc.uiState.getPropertyAsValue (ui::peakHold, nullptr));
    peakHold.setTooltip ("Peak hold curve (double-click the spectrum to clear)");
    addAndMakeVisible (peakHold);

    // ---- scope controls ----
    setupSlider (scopeWindow, 1.0, 2000.0, 0.1, 50.0, ui::scopeWindowMs,
                 [] (double v) { return juce::String (v, v < 10.0 ? 1 : 0) + " ms"; });
    scopeWindow.setTooltip ("How much time the oscilloscope shows");
    setupSlider (scopeRefresh, 1.0, ScopeView::maxRefreshHz, 1.0, 45.0, ui::scopeRefreshHz, [] (double v) { return juce::String ((int) v) + " Hz"; });
    scopeRefresh.setTooltip ("How many times per second the oscilloscope looks for new audio and takes a new picture, up to 240. "
                             "The frames you see are capped by your monitor and by the host's audio blocks - the scope shows "
                             "both (HZ and FPS)");
    setupSlider (scopeZoom, 1.0, 32.0, 0.1, 4.0, ui::scopeZoom, [] (double v) { return "x" + juce::String (v, 1); });
    scopeZoom.setTooltip ("Vertical zoom");

    trigger.setClickingTogglesState (true);
    trigger.getToggleStateValue().referTo (proc.uiState.getPropertyAsValue (ui::scopeTrigger, nullptr));
    trigger.setTooltip ("Lock the waveform to rising zero crossings so periodic waves stand still");
    freeze.setClickingTogglesState (true);
    freeze.getToggleStateValue().referTo (proc.uiState.getPropertyAsValue (ui::scopeFreeze, nullptr));
    freeze.setColour (juce::TextButton::buttonOnColourId, theme::cyan);
    for (auto* b : { &trigger, &freeze })
        addAndMakeVisible (b);

    refreshValue.referTo (proc.uiState.getPropertyAsValue (ui::scopeRefreshHz, nullptr));
    refreshValue.addListener (this);

    for (juce::Component* c : std::initializer_list<juce::Component*> { &spectrum, &bands, &scope, &loudness, &scalePanel, &chainPanel, &bass,
                                                                        &coachPanel, &utilityPanel, &widthPanel, &vectorScope, &preview,
                                                                        &deltaPanel })
        addChildComponent (c);

    // ---- add-reference dialog (streaming link / audio file / this track) ----
    coachPanel.onAddReference = [this] (const juce::String& tag, const juce::StringArray& tags)
    {
        referenceDialog.setBounds (getLocalBounds());
        referenceDialog.open (tag, tags);
    };
    referenceDialog.onSaved = [this] (const juce::String& key, const juce::String& message) { coachPanel.referenceSaved (key, message); };
    addChildComponent (referenceDialog);
    addChildComponent (systemPanel);

    // ---- the genre browser: the target to judge against, and the genre tag of a new reference ----
    coachPanel.onBrowse = [this] (GenreBrowser::Request r) { openGenreBrowser (std::move (r)); };
    coachPanel.onConfirm = [this] (ConfirmBox::Request r)
    {
        helpBubble.dismiss();
        confirmBox.ask (std::move (r));
    };
    referenceDialog.onBrowse = [this] (GenreBrowser::Request r) { openGenreBrowser (std::move (r)); };
    addChildComponent (genreBrowser);
    addChildComponent (confirmBox);

    // the Bass Room's genre scales and tips judge against the Feedback panel's target
    bass.getTarget = [this] { return coachPanel.currentTarget(); };
    addAndMakeVisible (abPanel);

    // ---- hover help: the explanation each control opens (panels tag the rest themselves) ----
    for (auto& b : viewButtons)
        help::tag (b, "view");
    for (auto& b : listenButtons)
        help::tag (b, "listen");
    help::tag (resetButton, "reset");
    help::tag (refBadge, "ab");
    help::tag (deltaBadge, "delta");
    help::tag (infoButton, "system");
    help::tag (fftSize, "fft.size");
    help::tag (tilt, "tilt");
    help::tag (range, "range");
    help::tag (response, "response");
    help::tag (peakHold, "peakhold");
    help::tag (scopeWindow, "scope.window");
    help::tag (scopeRefresh, "scope.refresh");
    help::tag (scopeZoom, "scope.zoom");
    help::tag (trigger, "scope.trigger");
    help::tag (freeze, "scope.freeze");
    help::tag (spectrum, "spectrum");
    help::tag (scope, "scope");
    help::tag (bands, "bands");
    help::tag (chainPanel, "chain");
    help::tag (scalePanel, "scale");
    help::tag (utilityPanel, "chain");
    help::tag (widthPanel, "width");
    help::tag (deltaPanel, "delta");
    help::tag (abPanel, "ab");
    help::tag (referenceDialog, "reference.add");
    help::tag (systemPanel, "system");
    addChildComponent (helpWindow);
    addChildComponent (helpBubble); // on top of everything

    // heavier knobs everywhere: more mouse travel per turn, and Shift for fine moves
    std::function<void (juce::Component&)> weigh = [&weigh] (juce::Component& c)
    {
        if (auto* sl = dynamic_cast<juce::Slider*> (&c))
            if (sl->isRotary())
                sl->setVelocityModeParameters (0.22, 1, 0.0, true, juce::ModifierKeys::shiftModifier);
        for (auto* child : c.getChildren())
            weigh (*child);
    };
    weigh (*this);

    currentPage = -1;
    setSize (designWidth, designHeight); // logical size; the editor scales the view to the window
    updatePage();

    lastTick = juce::Time::getMillisecondCounterHiRes() * 0.001;
    startTimerHz (60);
    timerHz = 60;
}

AudioColorView::~AudioColorView()
{
    stopTimer();
    viewValue.removeListener (this);
    refreshValue.removeListener (this);
    pageValue.removeListener (this);
    setLookAndFeel (nullptr);
}

void AudioColorView::setupSlider (juce::Slider& s, double lo, double hi, double interval, double centre,
                                    const juce::Identifier& id, std::function<juce::String (double)> text)
{
    s.setSliderStyle (juce::Slider::LinearHorizontal);
    s.setTextBoxStyle (juce::Slider::TextBoxRight, false, 58, 20);
    s.setRange (lo, hi, interval);
    s.setSkewFactorFromMidPoint (centre);
    s.textFromValueFunction = std::move (text);
    s.valueFromTextFunction = [&s] (const juce::String& t) { return std::abs (ml::parseNumber (t, true).value_or (s.getValue())); };
    s.getValueObject().referTo (proc.uiState.getPropertyAsValue (id, nullptr));
    s.updateText();
    addAndMakeVisible (s);
}

void AudioColorView::valueChanged (juce::Value& v)
{
    if (v.refersToSameSourceAs (viewValue))
        updateViewButtons();
    else if (v.refersToSameSourceAs (pageValue))
        updatePage();
}

void AudioColorView::updatePage()
{
    const int page = juce::jlimit (0, 1, (int) proc.uiState.getProperty (ui::page, 0));
    if (page == currentPage)
        return;
    currentPage = page;
    const bool analyzer = page == analyzerPage;

    for (int i = 0; i < 2; ++i)
        pageTabs[(size_t) i].setToggleState (i == page, juce::dontSendNotification);

    for (auto& b : viewButtons)
        b.setVisible (analyzer);
    for (juce::Component* c : std::initializer_list<juce::Component*> {
             &fftSize, &tilt, &range, &response, &peakHold, &scopeWindow, &scopeRefresh, &scopeZoom, &trigger, &freeze,
             &spectrum, &bands, &scope, &loudness, &scalePanel, &chainPanel, &bass, &coachPanel })
        c->setVisible (analyzer);
    for (juce::Component* c : std::initializer_list<juce::Component*> { &utilityPanel, &widthPanel, &vectorScope, &preview, &deltaPanel })
        c->setVisible (! analyzer);
    scope.setRunning (analyzer && ! covered);

    resized();
    chassis.invalidate();
    repaint();
}

void AudioColorView::updateDeltaBadge()
{
    const int d = proc.getActiveDelta();
    if (d == shownDelta)
        return;
    shownDelta = d;
    deltaBadge.setVisible (d != 0 && ! shownRef);
    deltaBadge.setButtonText (juce::String (juce::CharPointer_UTF8 ("\xce\x94 ")) + DeltaPanel::shortName (d));
    deltaBadge.setTooltip ("Delta listening is on: you hear only what the " + AudioColorProcessor::deltaNames()[d].toLowerCase()
                           + " stage changes, boosted by the delta gain. Click to switch it off");
    repaint();
}

void AudioColorView::updateRefBadge()
{
    const bool b = proc.isListeningToReference();
    if (b == shownRef)
        return;
    shownRef = b;
    refBadge.setVisible (b);
    deltaBadge.setVisible (shownDelta != 0 && ! b);
    repaint();
}

bool AudioColorView::openHelp (const juce::String& id)
{
    if (auto* e = help::find (id))
    {
        helpBubble.dismiss();
        helpWindow.open (*e, *this);
        return true;
    }
    return false;
}

void AudioColorView::openGenreBrowser (GenreBrowser::Request r)
{
    if (genreBrowser.isOpen()) // (the click that opened it can report twice)
        return;
    helpBubble.dismiss();
    genreBrowser.open (std::move (r), *this);
}

void AudioColorView::openSystemPanel()
{
    systemPanel.setBounds (getLocalBounds());
    systemPanel.open();
    if (systemPanel.isShowing())
        systemPanel.grabKeyboardFocus();
}

void AudioColorView::updateViewButtons()
{
    const int mode = juce::jlimit (0, ui::numViewModes - 1, (int) viewValue.getValue());
    for (int i = 0; i < ui::numViewModes; ++i)
        viewButtons[(size_t) i].setToggleState (i == mode, juce::dontSendNotification);
}

void AudioColorView::updateListenButtons (int index)
{
    for (int i = 0; i < 5; ++i)
        listenButtons[(size_t) i].setToggleState (i == index, juce::dontSendNotification);
}

bool AudioColorView::isUtilityLit() const
{
    auto on = [this] (const juce::String& id) { return proc.apvts.getRawParameterValue (id)->load() > 0.5f; };
    return UtilityPanel::isEngaged (proc) || on (ParamIDs::srcOn) || on (ParamIDs::bitsOn);
}

void AudioColorView::timerCallback()
{
    // 60 fps for everything; the oscilloscope runs its own faster timer
    tick (juce::Time::getMillisecondCounterHiRes() * 0.001);
}

void AudioColorView::tick (double now)
{
    const double dt = juce::jlimit (0.001, 0.25, now - lastTick);
    lastTick = now;

    const int vm = (int) proc.uiState.getProperty (ui::viewMode, 0);
    if (vm != shownViewMode)
    {
        shownViewMode = vm;
        updateViewButtons();
    }
    if ((int) proc.uiState.getProperty (ui::page, 0) != currentPage)
        updatePage();

    hub.update();

    // A page over the whole window (the genre browser, HOW IT WORKS): nothing under it can be seen, and
    // every repaint down there draws that page again as well, up to 240 times a second. Only what is
    // collected on this thread goes on: the analysis (above) and the loudness history.
    if (const bool hidden = genreBrowser.isOpen() || helpWindow.isOpen(); hidden != covered)
    {
        covered = hidden;
        scope.setRunning (currentPage == analyzerPage && ! covered);
    }
    if (covered)
    {
        if (now - lastSlow >= 1.0 / 30.0)
        {
            loudness.refresh (juce::jlimit (0.001, 0.25, now - lastSlow), true);
            lastSlow = now;
        }
        return;
    }

    if (currentPage == utilityPage)
    {
        widthPanel.refresh (dt);
        vectorScope.refresh (dt);
    }
    else
    {
        spectrum.refresh (dt);
        scope.refresh (now);
        loudness.animate (dt);
    }

    if (now - lastSlow >= 1.0 / 30.0)
    {
        const double slowDt = juce::jlimit (0.001, 0.25, now - lastSlow);
        lastSlow = now;
        loudness.refresh (slowDt);
        bands.refresh();
        bass.refresh (slowDt);
        preview.refresh();
        utilityPanel.refresh();
        chainPanel.refresh();
        updateDeltaBadge();
        updateRefBadge();
        abPanel.refresh();
        if (currentPage == utilityPage)
            deltaPanel.refresh (slowDt);

        const bool lit = isUtilityLit();
        if (lit != utilityLit)
        {
            utilityLit = lit;
            repaint (pageTabs[1].getBounds().expanded (4));
        }
    }

    if (now - lastCoach >= 0.25)
    {
        lastCoach = now;
        coachPanel.refresh();
        if (currentPage == analyzerPage)
            scalePanel.refresh();
    }
}

void AudioColorView::paint (juce::Graphics& g)
{
    chassis.draw (g, getLocalBounds(), [this] (juce::Graphics& bg) { paintChassis (bg); });

    g.setFont (theme::label (9.5f));
    for (auto& c : captions)
        if (! ((deltaBadge.isVisible() || refBadge.isVisible()) && c.text == "LISTEN"))
        {
            g.setColour (juce::Colours::black.withAlpha (0.7f));
            g.drawText (c.text, c.area.translated (0, 1), juce::Justification::centredRight);
            g.setColour (theme::dim);
            g.drawText (c.text, c.area, juce::Justification::centredRight);
        }
}

juce::ColourGradient AudioColorView::rainbow (float x0, float x1, bool bright)
{
    // the full spectrum: red, orange, yellow, green, cyan, blue, violet, magenta
    // (bright: lighter, more luminous colours for thin outlines)
    const float sat = bright ? 0.68f : 0.9f;
    juce::ColourGradient gr (juce::Colour::fromHSV (0.0f, sat + 0.02f, 1.0f, 1.0f), x0, 0.0f,
                             juce::Colour::fromHSV (0.86f, sat - 0.05f, 1.0f, 1.0f), x1, 0.0f, false);
    for (int i = 1; i < 12; ++i)
        gr.addColour (i / 12.0, juce::Colour::fromHSV (0.86f * (float) i / 12.0f, sat, 1.0f, 1.0f));
    return gr;
}

void AudioColorView::paintChassis (juce::Graphics& g)
{
    // the chassis: dark, textured, with the panels' drop shadows
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff0b0e16), 0.0f, 0.0f, juce::Colour (0xff030407), 0.0f, (float) getHeight(), false));
    g.fillAll();
    theme::textureFill (g, getLocalBounds().toFloat(), 0.8f);
    for (auto* c : getChildren())
        if (c->isVisible() && c->isOpaque() && c != &referenceDialog && c != &systemPanel && c != &genreBrowser && c != &helpWindow)
            theme::panelShadow (g, c->getBounds().toFloat());

    // ---- header bar: a raised strip ----
    const auto h = headerArea.toFloat();
    g.setGradientFill (juce::ColourGradient (theme::capTop.withMultipliedBrightness (0.75f), 0.0f, h.getY(), theme::panelBottom, 0.0f,
                                             h.getBottom(), false));
    g.fillRect (h);
    theme::textureFill (g, h);
    g.setColour (juce::Colours::white.withAlpha (0.08f));
    g.fillRect (h.getX(), h.getY(), h.getWidth(), 1.0f);
    for (int i = 1; i <= 5; ++i) // shadow cast on the chassis
    {
        g.setColour (juce::Colours::black.withAlpha (0.12f));
        g.fillRect (h.getX(), h.getBottom(), h.getWidth(), (float) i * 1.4f);
    }
    {
        // faint diagonal hatching on the right
        juce::Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (h.withTrimmedLeft (h.getWidth() * 0.55f).toNearestInt());
        g.setColour (theme::cyan.withAlpha (0.025f));
        for (float x = h.getX(); x < h.getRight() + h.getHeight(); x += 7.0f)
            g.drawLine (x, h.getBottom(), x - h.getHeight(), h.getY(), 1.0f);
    }

    // neon underline with a notch under the logo
    const auto logo = logoArea.toFloat();
    g.setColour (theme::edge);
    g.fillRect (h.getX(), h.getBottom() - 1.0f, h.getWidth(), 1.0f);
    juce::Path notch;
    notch.startNewSubPath (h.getX(), h.getBottom() - 1.0f);
    notch.lineTo (logo.getRight() - 46.0f, h.getBottom() - 1.0f);
    notch.lineTo (logo.getRight() - 38.0f, h.getBottom() - 7.0f);
    notch.lineTo (logo.getRight() - 6.0f, h.getBottom() - 7.0f);
    g.setGradientFill (rainbow (h.getX(), logo.getRight()));
    g.strokePath (notch, juce::PathStrokeType (1.6f));

    // ---- logo: AUDIOCOLOR over UTILITYZER - white letters, outlined in a bright rainbow ----
    const auto area = logo.withTrimmedLeft (4.0f).withTrimmedBottom (6.0f).withTrimmedTop (3.0f);
    const juce::String name ("AUDIOCOLOR"), sub ("UTILITYZER");
    const auto nameFont = theme::label (logoFontSize);
    const float nameW = theme::textWidth (nameFont, name);
    const auto top = area.withHeight (area.getHeight() * 0.62f);
    const auto bottom = area.withTop (top.getBottom() - 1.0f);
    const auto outline = rainbow (top.getX() - 2.0f, top.getX() + nameW + 2.0f, true);

    auto glyphs = [] (const juce::Font& f, const juce::String& text, juce::Rectangle<float> box)
    {
        juce::GlyphArrangement ga;
        ga.addLineOfText (f, text, box.getX(), box.getCentreY() - f.getHeight() * 0.5f + f.getAscent());
        juce::Path p;
        ga.createPath (p);
        return p;
    };
    // stroke first, then the white letters on top: only the outer half of the stroke shows
    // (stroke = the visible outline width outside the letter)
    auto outlined = [&g, &outline] (const juce::Path& p, float stroke, float glow, float shadowDy)
    {
        const auto round = [] (float w) { return juce::PathStrokeType (w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded); };
        g.setColour (juce::Colours::black.withAlpha (0.75f));
        g.fillPath (p, juce::AffineTransform::translation (0.0f, shadowDy));
        g.strokePath (p, round (stroke * 2.0f), juce::AffineTransform::translation (0.0f, shadowDy));
        if (glow > 0.0f)
        {
            g.setGradientFill (theme::withAlpha (outline, glow)); // soft neon glow
            g.strokePath (p, round (stroke * 4.5f));
        }
        g.setGradientFill (outline);
        g.strokePath (p, round (stroke * 2.0f));
        g.setColour (juce::Colour (0xfffafbff));
        g.fillPath (p);
    };
    outlined (glyphs (nameFont, name, top), juce::jmax (0.8f, logoFontSize * 0.042f), 0.16f, 1.5f);

    // UTILITYZER, letter-spaced to the width of AUDIOCOLOR
    auto subFont = theme::label (logoFontSize * 0.5f);
    const float plain = theme::textWidth (subFont.withExtraKerningFactor (0.0f), sub);
    const float kerning = juce::jlimit (0.0f, 1.5f, (nameW - plain) / (subFont.getHeight() * (float) sub.length()));
    subFont = subFont.withExtraKerningFactor (kerning);
    outlined (glyphs (subFont, sub, bottom), juce::jmax (0.45f, logoFontSize * 0.022f), 0.0f, 1.0f);
}

void AudioColorView::paintOverChildren (juce::Graphics& g)
{
    // while a delta or the A/B reference plays, the whole window is framed (magenta / amber):
    // what you hear is not your master
    if (shownDelta > 0 || shownRef)
    {
        const auto c = shownRef ? theme::warn : theme::magenta;
        const auto body = getLocalBounds().withTrimmedTop (headerArea.getBottom()).toFloat().reduced (1.0f);
        g.setColour (c.withAlpha (0.18f));
        g.drawRect (body.reduced (2.0f), 3.0f);
        g.setColour (c.withAlpha (0.85f));
        g.drawRect (body, 1.5f);
    }

    // the UTILITY tab lights up while anything there changes the audio
    if (utilityLit)
    {
        const auto t = pageTabs[1].getBounds().toFloat();
        const bool previewOn = proc.apvts.getRawParameterValue (ParamIDs::srcOn)->load() > 0.5f
                            || proc.apvts.getRawParameterValue (ParamIDs::bitsOn)->load() > 0.5f;
        g.setColour (previewOn && ! UtilityPanel::isEngaged (proc) ? theme::yellow : theme::violet.brighter (0.3f));
        theme::diamond (g, { t.getX() + 11.0f, t.getCentreY() + 1.0f }, 3.5f);
    }
}

void AudioColorView::resized()
{
    chassis.invalidate();
    captions.clear();
    auto r = getLocalBounds();

    // ---- header: logo | page tabs | ... VIEW | LISTEN | RESET ----
    headerArea = r.removeFromTop (46);
    {
        auto h = headerArea.reduced (12, 0);
        const bool analyzer = currentPage != utilityPage;
        struct Variant { int logo, tab, lw, vw, capL, capV, reset; float font; };
        static constexpr Variant variants[3] = { { 214, 108, 56, 60, 60, 50, 70, 22.0f },
                                                 { 188, 98, 50, 54, 58, 46, 66, 21.0f },
                                                 { 166, 88, 46, 50, 52, 42, 62, 19.0f } };
        Variant v = variants[2];
        for (const auto& cand : variants)
        {
            const int need = cand.logo + 2 * cand.tab + 18 + 32 + cand.reset + 16 + 5 * cand.lw + cand.capL
                             + (analyzer ? 14 + ui::numViewModes * cand.vw + cand.capV : 0);
            if (need <= h.getWidth())
            {
                v = cand;
                break;
            }
        }
        logoFontSize = v.font;
        logoArea = h.removeFromLeft (v.logo);
        auto tabs = h.removeFromLeft (2 * v.tab).withTrimmedTop (9);
        for (auto& t : pageTabs)
            t.setBounds (tabs.removeFromLeft (v.tab).withTrimmedRight (4));
        h.removeFromLeft (18);

        h = h.reduced (0, 10);
        infoButton.setBounds (h.removeFromRight (26));
        h.removeFromRight (6);
        resetButton.setBounds (h.removeFromRight (v.reset));
        h.removeFromRight (16);
        auto listenArea = h.removeFromRight (5 * v.lw);
        for (auto& b : listenButtons)
            b.setBounds (listenArea.removeFromLeft (v.lw).reduced (2, 0));
        const auto listenCaption = h.removeFromRight (v.capL);
        captions.push_back ({ listenCaption, "LISTEN" });
        deltaBadge.setBounds (listenCaption.reduced (2, 0));
        refBadge.setBounds (listenCaption.reduced (2, 0));

        if (analyzer)
        {
            h.removeFromRight (14);
            auto viewArea = h.removeFromRight (ui::numViewModes * v.vw);
            for (auto& b : viewButtons)
                b.setBounds (viewArea.removeFromLeft (v.vw).reduced (2, 0));
            captions.push_back ({ h.removeFromRight (v.capV), "VIEW" });
        }
    }

    referenceDialog.setBounds (getLocalBounds());
    systemPanel.setBounds (getLocalBounds());
    confirmBox.setBounds (getLocalBounds());
    if (genreBrowser.isOpen())
        genreBrowser.setBounds (getLocalBounds());

    r.reduce (8, 8);
    if (currentPage == utilityPage)
        layoutUtility (r);
    else
        layoutAnalyzer (r);
}

void AudioColorView::layoutUtility (juce::Rectangle<int> r)
{
    const int leftW = juce::jlimit (262, 330, (int) (r.getWidth() * 0.21));
    const int rightW = juce::jlimit (280, 380, (int) (r.getWidth() * 0.25));

    utilityPanel.setBounds (r.removeFromLeft (leftW));
    r.removeFromLeft (8);

    auto right = r.removeFromRight (rightW);
    r.removeFromRight (8);
    const int previewH = juce::jlimit (306, 340, (int) (right.getHeight() / 2.4));
    preview.setBounds (right.removeFromBottom (previewH));
    right.removeFromBottom (8);
    vectorScope.setBounds (right);

    // centre: width on its spectrum above, the delta monitor below, A/B at the bottom
    abPanel.setBounds (r.removeFromBottom (ABPanel::preferredHeight));
    r.removeFromBottom (8);
    const int deltaH = juce::jlimit (240, 360, (int) (r.getHeight() * 0.42));
    deltaPanel.setBounds (r.removeFromBottom (deltaH));
    r.removeFromBottom (8);
    widthPanel.setBounds (r);
}

void AudioColorView::layoutAnalyzer (juce::Rectangle<int> r)
{
    const int leftW = juce::jlimit (230, 320, (int) (r.getWidth() * 0.19));
    const int rightW = juce::jlimit (300, 430, (int) (r.getWidth() * 0.25));

    // ---- left: loudness, scale, signal chain ----
    auto left = r.removeFromLeft (leftW);
    r.removeFromLeft (8);
    chainPanel.setBounds (left.removeFromBottom (98));
    left.removeFromBottom (8);
    scalePanel.setBounds (left.removeFromBottom (236));
    left.removeFromBottom (8);
    loudness.setBounds (left);

    // ---- right: bass room + coach ----
    auto right = r.removeFromRight (rightW);
    r.removeFromRight (8);
    bass.setBounds (right.removeFromTop ((int) (right.getHeight() * 0.50)));
    right.removeFromTop (8);
    coachPanel.setBounds (right);

    // ---- centre: spectrum, bands, scope, A/B ----
    auto centre = r;
    abPanel.setBounds (centre.removeFromBottom (ABPanel::preferredHeight));
    centre.removeFromBottom (8);
    auto specControls = centre.removeFromTop (26);
    centre.removeFromTop (4);

    auto addControl = [this] (juce::Rectangle<int>& row, juce::Component& c, int captionW, int w, const juce::String& caption)
    {
        if (captionW > 0)
            captions.push_back ({ row.removeFromLeft (captionW).withTrimmedRight (6), caption });
        c.setBounds (row.removeFromLeft (w).reduced (0, 2));
        row.removeFromLeft (10);
    };

    // captions only when there is room; tooltips and value boxes explain the controls otherwise
    const bool roomy = centre.getWidth() >= 700;
    addControl (specControls, fftSize, roomy ? 30 : 0, 74, "FFT");
    addControl (specControls, tilt, roomy ? 34 : 0, 92, "TILT");
    addControl (specControls, range, roomy ? 44 : 0, 72, "RANGE");
    addControl (specControls, peakHold, 0, 80, {});
    if (roomy)
        captions.push_back ({ specControls.removeFromLeft (64).withTrimmedRight (6), "RESPONSE" });
    response.setBounds (specControls.removeFromLeft (juce::jmin (240, specControls.getWidth())).reduced (0, 2));

    const int bandH = 74;
    const int scopeControlsH = 26;
    const int available = centre.getHeight() - bandH - scopeControlsH - 16;
    spectrum.setBounds (centre.removeFromTop ((int) (available * 0.56)));
    centre.removeFromTop (6);
    bands.setBounds (centre.removeFromTop (bandH));
    centre.removeFromTop (6);

    auto scopeControls = centre.removeFromTop (scopeControlsH);
    centre.removeFromTop (4);
    const int fixed = (roomy ? 58 + 62 + 42 : 0) + 74 + 66 + 5 * 10;
    const int sw = juce::jlimit (100, 230, (scopeControls.getWidth() - fixed) / 3);
    addControl (scopeControls, scopeWindow, roomy ? 58 : 0, sw, "WINDOW");
    addControl (scopeControls, scopeRefresh, roomy ? 62 : 0, sw, "REFRESH");
    addControl (scopeControls, scopeZoom, roomy ? 42 : 0, sw, "ZOOM");
    addControl (scopeControls, trigger, 0, 74, {});
    addControl (scopeControls, freeze, 0, 66, {});
    scope.setBounds (centre);
}

//==============================================================================
AudioColorEditor::AudioColorEditor (AudioColorProcessor& p) : AudioProcessorEditor (&p), proc (p), view (p)
{
    setLookAndFeel (&view.getLookAndFeelInstance()); // for the corner resizer
    setOpaque (true);
    addAndMakeVisible (view);

    // The size: one the user chose by resizing is kept (but never larger than this screen); otherwise
    // the largest window that fits the screen it opens on, whatever its resolution or aspect ratio.
    // Read before setResizeLimits: that resizes the empty editor to the minimum, and resized() would
    // overwrite the saved zoom with it - every window used to open at the minimum size.
    const double saved = (double) proc.uiState.getProperty (ui::uiScale, 0.0);
    const bool userSized = (bool) proc.uiState.getProperty (ui::uiScaleUser, false) && saved > 0.0;
    const float s = juce::jlimit (minScale, maxScale, userSized ? juce::jmin ((float) saved, largestFittingScale()) : defaultScale());

    sizing = true;
    setResizable (true, true);
    setResizeLimits (juce::roundToInt (AudioColorView::designWidth * minScale), juce::roundToInt (AudioColorView::designHeight * minScale),
                     juce::roundToInt (AudioColorView::designWidth * maxScale), juce::roundToInt (AudioColorView::designHeight * maxScale));
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) AudioColorView::designWidth / AudioColorView::designHeight);
    setSize (juce::roundToInt (AudioColorView::designWidth * s), juce::roundToInt (AudioColorView::designHeight * s));
    sizing = false;
}

AudioColorEditor::~AudioColorEditor()
{
    juce::PopupMenu::dismissAllActiveMenus(); // (as JUCE's plug-in wrappers do; the standalone app doesn't)
    proc.endOpenGestures();
    setLookAndFeel (nullptr);
}

float AudioColorEditor::largestFittingScale()
{
    // the screen the window opens on: the one under the pointer (it just clicked to open the plug-in),
    // else the main one; leave room for the host's title bar and the taskbar
    auto& displays = juce::Desktop::getInstance().getDisplays();
    const auto* display = displays.getDisplayForPoint (juce::Desktop::getMousePosition());
    if (display == nullptr)
        display = displays.getPrimaryDisplay();
    if (display == nullptr)
        return maxScale;
    const auto area = display->userArea;
    return juce::jmin ((float) (area.getWidth() * 0.92 / AudioColorView::designWidth),
                       (float) ((area.getHeight() - 40) * 0.92 / AudioColorView::designHeight));
}

float AudioColorEditor::defaultScale()
{
    return juce::jlimit (minScale, maxScale, largestFittingScale());
}

void AudioColorEditor::paint (juce::Graphics& g)
{
    g.fillAll (theme::bg);
}

void AudioColorEditor::resized()
{
    // the whole view zooms with the window; proportions are fixed, so it normally fills it exactly
    scale = juce::jlimit (0.1f, 10.0f, juce::jmin ((float) getWidth() / AudioColorView::designWidth,
                                                  (float) getHeight() / AudioColorView::designHeight));
    view.setBounds (0, 0, AudioColorView::designWidth, AudioColorView::designHeight);
    const float dx = 0.5f * ((float) getWidth() - AudioColorView::designWidth * scale);
    const float dy = 0.5f * ((float) getHeight() - AudioColorView::designHeight * scale);
    view.setTransform (juce::AffineTransform::scale (scale).translated (dx, dy));
    if (std::abs ((double) proc.uiState.getProperty (ui::uiScale, 0.0) - scale) > 1.0e-3)
        proc.uiState.setProperty (ui::uiScale, scale, nullptr);
    if (! sizing && getWidth() > 0)
        proc.uiState.setProperty (ui::uiScaleUser, true, nullptr); // the user (or the host) sized it: keep that
}
