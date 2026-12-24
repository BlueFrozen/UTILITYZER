#include "BassPanel.h"

namespace
{
const juce::String dot (juce::CharPointer_UTF8 ("  \xc2\xb7  "));

juce::String signedText (double v, int decimals = 1)
{
    return (v >= 0.0 ? "+" : "") + juce::String (v, decimals);
}

/** "Trap (preset estimate)" -> "Trap", "'Song'" -> "Song" */
juce::String shortTargetName (const coach::Target& t)
{
    if (t.kind == coach::Target::preset)
        return t.profile.name;
    return t.label.unquoted();
}

juce::Colour heavinessColour (double loudnessDb)
{
    // light = cyan ... heavy = magenta
    const float t = (float) juce::jlimit (0.0, 1.0, (loudnessDb + 11.0) / 9.5);
    return theme::cyan.interpolatedWith (theme::magenta, t);
}
} // namespace

BassPanel::BassPanel (AnalysisHub& h, AudioColorProcessor& p) : hub (h), proc (p)
{
    setOpaque (true);

    const char* names[numViews] = { "SPECTRUM", "GENRES", "TIPS" };
    const char* tips[numViews] = {
        "Zoomed bass spectrum and bass scope",
        "How hard the bass is - in energy and in loudness - compared with every genre in the library",
        "How to judge the bass on small speakers, headphones or in an untreated room" };
    for (int i = 0; i < numViews; ++i)
    {
        auto& b = viewTabs[(size_t) i];
        b.setButtonText (names[i]);
        b.setRadioGroupId (3001);
        b.setClickingTogglesState (true);
        b.setColour (juce::TextButton::buttonOnColourId, theme::magenta);
        b.setTooltip (tips[i]);
        b.onClick = [this, i]
        {
            proc.uiState.setProperty (ui::bassView, i, nullptr);
            applyView (i);
        };
        addAndMakeVisible (b);
    }
    help::tag (viewTabs[spectrumView], "bass.room");
    help::tag (viewTabs[genresView], "bass.genres");
    help::tag (viewTabs[tipsView], "bass.tips");
    help::tag (listen, "bass.listen");
    help::tag (cutoff, "bass.cutoff");
    help::tag (slope, "bass.cutoff");
    help::tag (gearBox, "bass.gear");
    help::tag (tipViewport, "bass.tips");

    listen.setClickingTogglesState (true);
    listen.setColour (juce::TextButton::buttonOnColourId, theme::magenta);
    listen.setTooltip ("Hear only the bass compartment (cutoff + slope)");
    listenAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, ParamIDs::bassListen, listen);
    addAndMakeVisible (listen);

    cutoff.setSliderStyle (juce::Slider::LinearHorizontal);
    cutoff.setTextBoxStyle (juce::Slider::TextBoxRight, false, 56, 20);
    cutoff.setColour (juce::Slider::trackColourId, theme::magenta);
    cutoffAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, ParamIDs::bassCutoff, cutoff);
    cutoff.valueFromTextFunction = [this] (const juce::String& t) { return juce::jlimit (20.0, 800.0, ml::parseHz (t, cutoff.getValue())); };
    cutoff.setTooltip ("Upper edge of the bass compartment");
    addAndMakeVisible (cutoff);

    for (int i = 0; i < ml::BassSlope::numChoices; ++i)
        slope.addItem (ml::BassSlope::name (i), i + 1);
    slopeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, ParamIDs::bassSlope, slope);
    slope.setTooltip ("Filter slope: 6 dB/oct (gentle) up to Brickwall (192 dB/oct, zero latency)");
    addAndMakeVisible (slope);

    const auto& gears = coach::gearList();
    for (size_t i = 0; i < gears.size(); ++i)
        gearBox.addItem (gears[i].name, (int) i + 1);
    gearBox.setTooltip ("What you listen on: the bass spectrum shades what it can't reproduce, and the tips follow it");
    gearBox.onChange = [this]
    {
        const int idx = juce::jmax (0, gearBox.getSelectedItemIndex());
        proc.uiState.setProperty (ui::bassGear, idx, nullptr);
        shownGear = idx;
        slowClock = 1.0e9; // new tips right away
    };
    addChildComponent (gearBox);

    tipViewport.setViewedComponent (&tipList, false);
    tipViewport.setScrollBarsShown (true, false);
    tipViewport.setScrollBarThickness (6);
    addChildComponent (tipViewport);

    // spectrum resolution and release, like the main spectrum's FFT / RESPONSE
    for (int order = 10; order <= 14; ++order)
        fftBox.addItem (juce::String (1 << order), order);
    fftBox.getSelectedIdAsValue().referTo (proc.uiState.getPropertyAsValue (ui::bassFftOrder, nullptr));
    fftBox.setTooltip ("Bass Room FFT size: bigger = finer note resolution, slower to react "
                       "(4096 = 0.7 Hz bins over 1.4 s at the 3 kHz bass rate)");
    help::tag (fftBox, "bass.fft");
    addChildComponent (fftBox);

    responseSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    responseSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 62, 20);
    responseSlider.setRange (20.0, 3000.0, 1.0);
    responseSlider.setSkewFactorFromMidPoint (400.0);
    responseSlider.textFromValueFunction = [] (double v) { return juce::String ((int) v) + " ms"; };
    responseSlider.valueFromTextFunction = [this] (const juce::String& t)
    {
        return std::abs (ml::parseNumber (t, true).value_or (responseSlider.getValue()));
    };
    responseSlider.getValueObject().referTo (proc.uiState.getPropertyAsValue (ui::bassResponse, nullptr));
    responseSlider.setDoubleClickReturnValue (true, 400.0);
    responseSlider.setTooltip ("How fast the Bass Room spectrum falls back after a peak (release)");
    help::tag (responseSlider, "bass.fft");
    addChildComponent (responseSlider);

    setFftOrder (12);

    applyView (stateView());
}

BassPanel::~BassPanel()
{
    tipViewport.setViewedComponent (nullptr, false);
}

double BassPanel::cutoffHz() const
{
    return proc.apvts.getRawParameterValue (ParamIDs::bassCutoff)->load();
}

int BassPanel::stateView() const
{
    return juce::jlimit (0, numViews - 1, (int) proc.uiState.getProperty (ui::bassView, 0));
}

const coach::Gear& BassPanel::gear() const
{
    const auto& gears = coach::gearList();
    return gears[(size_t) juce::jlimit (0, (int) gears.size() - 1, shownGear)];
}

bool BassPanel::hearingReference() const
{
    return proc.isListeningToReference();
}

void BassPanel::applyView (int v)
{
    view = juce::jlimit (0, numViews - 1, v);
    for (int i = 0; i < numViews; ++i)
        viewTabs[(size_t) i].setToggleState (i == view, juce::dontSendNotification);
    gearBox.setVisible (view == tipsView);
    tipViewport.setVisible (view == tipsView);
    fftBox.setVisible (view == spectrumView);
    responseSlider.setVisible (view == spectrumView);
    slowClock = 1.0e9;
    resized();
    repaint();
}

void BassPanel::setFftOrder (int order)
{
    order = juce::jlimit (10, 14, order);
    if (order == fft.getOrder())
        return;
    fft.setOrder (order);
    const auto nb = (size_t) fft.getNumBins();
    input.assign ((size_t) fft.getSize(), 0.0f);
    powA.assign (nb, 0.0f);
    powB.assign (nb, 0.0f);
    smA.assign (nb, -200.0f);
    smB.assign (nb, -200.0f);
}

void BassPanel::resized()
{
    auto r = getLocalBounds().reduced (14, 10);

    // header: title (drawn by the panel) | SPECTRUM GENRES TIPS
    auto header = r.removeFromTop (22);
    header.removeFromLeft (juce::jmin (98, header.getWidth() / 3));
    {
        constexpr float weights[numViews] = { 1.3f, 1.08f, 0.82f };
        const int tabsW = juce::jmin (header.getWidth(), 222);
        auto tabs = header.removeFromRight (tabsW);
        for (int i = 0; i < numViews; ++i)
        {
            const int w = i == numViews - 1 ? tabs.getWidth() : (int) std::round (tabsW * weights[i] / 3.2f);
            viewTabs[(size_t) i].setBounds (tabs.removeFromLeft (w).withTrimmedRight (i < numViews - 1 ? 3 : 0));
        }
    }
    r.removeFromTop (6);

    // controls: LISTEN | cutoff | slope
    auto controls = r.removeFromBottom (24);
    listen.setBounds (controls.removeFromLeft (56));
    controls.removeFromLeft (6);
    slope.setBounds (controls.removeFromRight (94));
    controls.removeFromRight (6);
    cutoff.setBounds (controls);
    r.removeFromBottom (6);

    auto rf = r.toFloat();
    readoutArea = rf.removeFromBottom (58.0f);
    rf.removeFromBottom (6.0f);
    bodyArea = rf;
    spectrumArea = rf.removeFromTop (rf.getHeight() * 0.58f);
    rf.removeFromTop (4.0f);
    specControls = rf.removeFromTop (22.0f).toNearestInt();
    rf.removeFromTop (4.0f);
    scopeArea = rf;
    {
        auto c = specControls;
        c.removeFromLeft (34); // "FFT" caption, drawn
        fftBox.setBounds (c.removeFromLeft (76));
        c.removeFromLeft (10);
        c.removeFromLeft (44); // "RESP." caption, drawn
        responseSlider.setBounds (c);
    }

    // TIPS: gear picker row + the cards
    auto body = bodyArea.toNearestInt();
    auto gearRow = body.removeFromTop (24);
    gearRow.removeFromLeft (juce::jmin (96, gearRow.getWidth() / 3));
    gearBox.setBounds (gearRow);
    body.removeFromTop (6);
    tipViewport.setBounds (body);
    const int w = tipViewport.getMaximumVisibleWidth();
    if (w > 0 && w != tipList.getWidth())
        tipList.setFindings (shownTips, w);
}

float BassPanel::xFor (double f, juce::Rectangle<float> r) const
{
    return r.getX() + r.getWidth() * (float) (std::log (f / fLo) / std::log (fHi / fLo));
}

float BassPanel::scaleX (double db, juce::Rectangle<float> track)
{
    const double t = juce::jlimit (0.0, 1.0, (db - scaleLo) / (scaleHi - scaleLo));
    return track.getX() + (float) t * track.getWidth();
}

void BassPanel::refresh (double dt)
{
    if (stateView() != view)
        applyView (stateView());

    const int g = juce::jlimit (0, (int) coach::gearList().size() - 1, (int) proc.uiState.getProperty (ui::bassGear, 0));
    if (g != shownGear || gearBox.getSelectedItemIndex() != g)
    {
        shownGear = g;
        gearBox.setSelectedItemIndex (g, juce::dontSendNotification);
        slowClock = 1.0e9;
    }

    const double fc = cutoffHz();
    hub.setBassFilter (fc, ml::BassSlope::toOrder ((int) proc.apvts.getRawParameterValue (ParamIDs::bassSlope)->load()));
    const double rate = hub.getBassRate();
    fHi = juce::jlimit (120.0, 0.45 * rate, fc * 2.5);

    refAudible = hearingReference();
    snap = proc.getCoachSnapshot();
    impact = proc.getBassImpact();
    refImpact = proc.getReferenceBassImpact();

    // low-end mono compatibility: the feedback analysis of your mix, or (A/B) the reference you hear
    if (refAudible)
    {
        const int n = juce::jlimit (256, 32768, (int) (0.4 * rate));
        monoM.resize ((size_t) n);
        monoS.resize ((size_t) n);
        hub.copyLatestBass (AnalysisHub::sigM, true, monoM.data(), n);
        hub.copyLatestBass (AnalysisHub::sigS, true, monoS.data(), n);
        double em = 0.0, es = 0.0;
        for (int i = 0; i < n; ++i)
        {
            em += (double) monoM[(size_t) i] * monoM[(size_t) i];
            es += (double) monoS[(size_t) i] * monoS[(size_t) i];
        }
        monoCorr = (em + es) > 1.0e-14 ? (em - es) / (em + es) : 1.0;
    }
    else
    {
        using B = ml::CoachBands;
        const double lowM = snap.liveMid[B::sub] + snap.liveMid[B::lowBass];
        const double lowS = snap.liveSide[B::sub] + snap.liveSide[B::lowBass];
        monoCorr = (lowM + lowS) > 1.0e-14 ? (lowM - lowS) / (lowM + lowS) : 1.0;
    }

    if (view == spectrumView)
    {
        setFftOrder ((int) proc.uiState.getProperty (ui::bassFftOrder, 12));
        const int n = fft.getSize();
        auto compute = [&] (int sig, std::vector<float>& out)
        {
            hub.copyLatestBass (sig, true, input.data(), n);
            fft.power (input.data(), out.data());
        };

        int scopeSig = AnalysisHub::sigM;
        hasB = false;
        switch ((int) proc.uiState.getProperty (ui::viewMode, 0))
        {
            case ui::viewLeft:  compute (AnalysisHub::sigL, powA); scopeSig = AnalysisHub::sigL; break;
            case ui::viewRight: compute (AnalysisHub::sigR, powA); scopeSig = AnalysisHub::sigR; break;
            case ui::viewMid:   compute (AnalysisHub::sigM, powA); break;
            case ui::viewSide:  compute (AnalysisHub::sigS, powA); scopeSig = AnalysisHub::sigS; break;
            case ui::viewMidSide:
                compute (AnalysisHub::sigM, powA);
                compute (AnalysisHub::sigS, powB);
                hasB = true;
                break;
            default:
                compute (AnalysisHub::sigL, powA);
                compute (AnalysisHub::sigR, powB);
                for (size_t k = 0; k < powA.size(); ++k)
                    powA[k] = 0.5f * (powA[k] + powB[k]);
                break;
        }

        const double releaseMs = juce::jlimit (20.0, 3000.0, (double) proc.uiState.getProperty (ui::bassResponse, 400.0));
        const float ca = (float) (1.0 - std::exp (-dt / 0.03)), cr = (float) (1.0 - std::exp (-dt / (releaseMs * 0.001)));
        for (size_t k = 1; k < powA.size(); ++k)
        {
            const float a = 10.0f * std::log10 (powA[k] + 1.0e-20f);
            smA[k] += (a > smA[k] ? ca : cr) * (a - smA[k]);
            if (hasB)
            {
                const float b = 10.0f * std::log10 (powB[k] + 1.0e-20f);
                smB[k] += (b > smB[k] ? ca : cr) * (b - smB[k]);
            }
        }

        // dominant bass frequency (parabolic peak interpolation)
        const double binHz = rate / n;
        const int k0 = juce::jmax (2, (int) (20.0 / binHz));
        const int k1 = juce::jmin ((int) smA.size() - 2, (int) (juce::jmin (fc * 1.2, 0.45 * rate) / binHz));
        int best = -1;
        float bestDb = -70.0f;
        for (int k = k0; k <= k1; ++k)
            if (smA[(size_t) k] > bestDb && smA[(size_t) k] >= smA[(size_t) k - 1] && smA[(size_t) k] >= smA[(size_t) k + 1])
            {
                bestDb = smA[(size_t) k];
                best = k;
            }
        if (best > 0)
        {
            const float a = smA[(size_t) best - 1], b = smA[(size_t) best], c = smA[(size_t) best + 1];
            const float denom = a - 2.0f * b + c;
            const double delta = std::abs (denom) > 1.0e-9f ? 0.5 * (a - c) / denom : 0.0;
            dominantHz = (best + juce::jlimit (-0.5, 0.5, delta)) * binHz;
        }
        else
        {
            dominantHz = 0.0;
        }

        // triggered bass scope (120 ms)
        const int w = juce::jmax (32, (int) (0.12 * rate));
        const int span = juce::jmax (32, (int) (0.1 * rate));
        scopeWork.resize ((size_t) (w + span));
        hub.copyLatestBass (scopeSig, true, scopeWork.data(), w + span);
        int start = span;
        float level = 0.0f;
        for (auto v : scopeWork) level = juce::jmax (level, std::abs (v));
        for (int i = span; i > 1; --i)
            if (scopeWork[(size_t) i - 1] < 0.0f && scopeWork[(size_t) i] >= 0.0f)
            {
                bool armed = false;
                for (int j = i - 1; j >= juce::jmax (0, i - (int) (0.04 * rate)); --j)
                    if (scopeWork[(size_t) j] < -0.1f * level) { armed = true; break; }
                if (armed) { start = i; break; }
            }
        scope.assign (scopeWork.begin() + start, scopeWork.begin() + start + w);
    }

    slowClock += dt;
    if (slowClock >= 0.25)
    {
        slowClock = 0.0;
        updateSlow();
    }
    repaint();
}

void BassPanel::updateSlow()
{
    haveTarget = static_cast<bool> (getTarget);
    if (haveTarget)
        target = getTarget();

    const bool live = (int) proc.uiState.getProperty (ui::coachMode, 1) == 2;
    const auto& values = live ? impact.live : impact.integrated;
    const bool valid = values.valid (live ? 3.0 : 8.0);

    if (view == genresView)
    {
        if (histogram[0].empty())
        {
            // genre density per 0.5 dB on both scales
            const int bins = (int) std::round ((scaleHi - scaleLo) * 2.0);
            for (auto& hgram : histogram)
                hgram.assign ((size_t) bins, 0.0f);
            for (auto& gh : coach::genreHardnessTable())
            {
                auto add = [bins] (std::vector<float>& hgram, double v)
                {
                    hgram[(size_t) juce::jlimit (0, bins - 1, (int) std::floor ((v - scaleLo) * 2.0))] += 1.0f;
                };
                add (histogram[0], gh.energyMid);
                add (histogram[1], gh.loudnessMid);
            }
            for (auto& hgram : histogram)
            {
                const float mx = juce::jmax (1.0f, *std::max_element (hgram.begin(), hgram.end()));
                for (auto& v : hgram)
                    v /= mx;
            }
        }

        // your mix in the feedback mode (whole song / last seconds); before enough song, the last seconds
        mine = {};
        mineIsSong = false;
        if (valid)
        {
            mine = { values.rmsVsMixDb(), values.bassToMixLu() };
            mineIsSong = ! live;
        }
        else if (impact.live.valid (3.0))
        {
            mine = { impact.live.rmsVsMixDb(), impact.live.bassToMixLu() };
        }
        mineRank = coach::rank (mine);

        if (haveTarget)
            targetHardness = coach::hardnessOf (target.profile);

        ref = {};
        refName = {};
        if (const auto track = proc.getReferencePlayer().getTrack())
            if (track->metricsValid && track->metrics.mixLufs > -150.0)
            {
                ref = { track->metrics.rmsVsMix(), track->metrics.bassToMix() };
                refName = track->name;
            }
    }

    if (view == tipsView)
    {
        using B = ml::CoachBands;
        const double lowM = snap.liveMid[B::sub] + snap.liveMid[B::lowBass];
        const double lowS = snap.liveSide[B::sub] + snap.liveSide[B::lowBass];
        const double mixMono = (lowM + lowS) > 1.0e-14 ? (lowM - lowS) / (lowM + lowS) : 1.0;

        const auto band = coach::computeMetrics (snap, live);
        const auto profile = haveTarget ? target.profile : coach::builtInProfiles().front();
        std::vector<coach::Finding> f;
        for (auto& t : coach::roomTips (shownGear, band, values, profile, mixMono, valid))
            f.push_back ({ t.level, t.title, t.text });

        bool same = f.size() == shownTips.size();
        for (size_t i = 0; same && i < f.size(); ++i)
            same = f[i].level == shownTips[i].level && f[i].title == shownTips[i].title && f[i].detail == shownTips[i].detail;
        const int w = tipViewport.getMaximumVisibleWidth();
        if ((! same || tipList.getWidth() != w) && w > 0)
        {
            shownTips = f;
            tipList.setFindings (std::move (f), w);
        }
    }
}

void BassPanel::paint (juce::Graphics& g)
{
    background.draw (g, getLocalBounds(), [this] (juce::Graphics& bgG) { theme::drawPanel (bgG, getLocalBounds().toFloat(), "BASS ROOM", theme::magenta); });

    if (view == genresView)
    {
        paintGenres (g, bodyArea);
    }
    else if (view == tipsView)
    {
        auto row = bodyArea.withHeight (24.0f);
        g.setFont (theme::label (9.0f));
        g.setColour (theme::dim);
        g.drawText ("YOU LISTEN ON", row.withRight ((float) gearBox.getX() - 6.0f), juce::Justification::centredLeft, true);
    }
    else
    {
        paintSpectrum (g, spectrumArea);
        g.setFont (theme::label (9.5f));
        g.setColour (theme::dim);
        g.drawText ("FFT", specControls.withWidth (34).toFloat(), juce::Justification::centredLeft, false);
        g.drawText ("RESP.", juce::Rectangle<int> (fftBox.getRight() + 10, specControls.getY(), 44, specControls.getHeight()).toFloat(),
                    juce::Justification::centredLeft, false);
        paintScope (g, scopeArea);
    }
    paintReadouts (g, readoutArea);
}

//==============================================================================
void BassPanel::paintSpectrum (juce::Graphics& g, juce::Rectangle<float> r)
{
    theme::drawInset (g, r);
    auto plot = r.reduced (4.0f).withTrimmedBottom (12.0f).withTrimmedTop (12.0f);
    constexpr float top = 0.0f, bottom = -84.0f;
    auto yFor = [&] (float db) { return plot.getBottom() - juce::jlimit (0.0f, 1.0f, (db - bottom) / (top - bottom)) * plot.getHeight(); };

    // note grid: every C (labelled) and E/G# (faint)
    g.setFont (theme::font (9.5f, true));
    for (int midi = 12; midi <= 96; ++midi)
    {
        const double f = 440.0 * std::pow (2.0, (midi - 69) / 12.0);
        if (f < fLo || f > fHi) continue;
        const int pc = midi % 12;
        if (pc != 0 && pc != 4 && pc != 8) continue;
        const float x = xFor (f, plot);
        g.setColour (theme::cyan.withAlpha (pc == 0 ? 0.12f : 0.05f));
        g.drawVerticalLine ((int) x, plot.getY(), plot.getBottom());
        if (pc == 0)
        {
            g.setColour (theme::faint);
            g.drawText ("C" + juce::String (midi / 12 - 1), juce::Rectangle<float> (x - 12.0f, r.getY() + 1.0f, 24.0f, 11.0f), juce::Justification::centred);
        }
    }
    g.setFont (theme::font (9.5f));
    for (double f : { 20.0, 30.0, 50.0, 100.0, 200.0, 500.0, 1000.0 })
    {
        if (f < fLo || f > fHi) continue;
        const float x = xFor (f, plot);
        g.setColour (theme::faint);
        g.drawText (f >= 1000 ? "1k" : juce::String ((int) f), juce::Rectangle<float> (x - 14.0f, plot.getBottom() + 1.0f, 28.0f, 11.0f), juce::Justification::centred);
    }

    const double rate = hub.getBassRate();
    const double binHz = rate / fft.getSize();
    auto dbAt = [&] (const std::vector<float>& bins, double f)
    {
        const double k = f / binHz;
        const int k0 = juce::jlimit (1, (int) bins.size() - 2, (int) k);
        const float t = (float) juce::jlimit (0.0, 1.0, k - k0);
        return bins[(size_t) k0] + t * (bins[(size_t) k0 + 1] - bins[(size_t) k0]);
    };

    juce::Path fill, line, side, curve;
    const int w = juce::jmax (2, (int) plot.getWidth());
    fill.startNewSubPath (plot.getX(), plot.getBottom());
    for (int x = 0; x < w; ++x)
    {
        const double f = fLo * std::pow (fHi / fLo, (double) x / (w - 1));
        const float px = plot.getX() + (float) x;
        const float y = yFor (dbAt (smA, f));
        fill.lineTo (px, y);
        if (x == 0) line.startNewSubPath (px, y); else line.lineTo (px, y);
        if (hasB)
        {
            const float yb = yFor (dbAt (smB, f));
            if (x == 0) side.startNewSubPath (px, yb); else side.lineTo (px, yb);
        }
        const float yc = yFor ((float) ml::gainToDb (hub.bassFilterMagnitude (f)));
        if (x == 0) curve.startNewSubPath (px, yc); else curve.lineTo (px, yc);
    }
    fill.lineTo (plot.getRight(), plot.getBottom());
    fill.closeSubPath();

    {
        juce::Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (plot.toNearestInt());
        const auto grad = theme::frequencyGradient (plot.getX(), plot.getRight(), fLo, fHi, 1.0f);
        g.setGradientFill (theme::withAlpha (grad, 0.55f));
        g.fillPath (fill);
        theme::glowStroke (g, line, grad, 1.6f);
        if (hasB)
            theme::glowStroke (g, side, theme::side, 1.1f);
        juce::Path dashed;
        const float dashes[] = { 5.0f, 4.0f };
        juce::PathStrokeType (1.0f).createDashedStroke (dashed, curve, dashes, 2);
        g.setColour (theme::text.withAlpha (0.55f));
        g.fillPath (dashed);
        theme::scanlines (g, plot, 0.14f);
    }

    paintGearShade (g, plot);

    const double fc = cutoffHz();
    const float xc = xFor (fc, plot);
    g.setColour (theme::magenta);
    g.drawVerticalLine ((int) xc, plot.getY(), plot.getBottom());
    theme::diamond (g, { xc, plot.getBottom() - 5.0f }, 4.0f);
    {
        // beside the line: on the left, clear of the falling curve - on the right when there is no room for it
        const auto font = theme::mono (11.5f);
        const auto label = theme::formatHz (fc) + "  " + ml::BassSlope::name ((int) proc.apvts.getRawParameterValue (ParamIDs::bassSlope)->load());
        const float labelW = std::ceil (theme::textWidth (font, label)) + 2.0f;
        const float x = xc - 4.0f - labelW >= plot.getX() ? xc - 4.0f - labelW : xc + 4.0f;
        g.setFont (font);
        g.drawText (label, juce::Rectangle<float> (x, plot.getY(), labelW, 13.0f), juce::Justification::centredLeft, false);
    }

    if (dominantHz > 0.0)
    {
        const float x = xFor (dominantHz, plot);
        int cents = 0;
        const auto note = theme::noteName (dominantHz, &cents);
        g.setColour (theme::yellow);
        theme::diamond (g, { x, yFor (dbAt (smA, dominantHz)) }, 4.5f);
        g.setFont (theme::mono (13.0f));
        auto label = note + "  " + juce::String (dominantHz, 1) + " Hz  " + (cents >= 0 ? "+" : "") + juce::String (cents) + "c";
        auto box = juce::Rectangle<float> (plot.getX() + 4.0f, plot.getY() + 14.0f, 170.0f, 14.0f);
        g.drawText (label, box, juce::Justification::centredLeft);
    }
}

void BassPanel::paintGearShade (juce::Graphics& g, juce::Rectangle<float> plot)
{
    const auto& gr = gear();
    if (gr.limitHz <= fLo)
        return;

    const bool all = gr.limitHz >= fHi;
    const float x = all ? plot.getRight() : xFor (gr.limitHz, plot);
    const auto shade = plot.withRight (x);
    {
        juce::Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (shade.toNearestInt());
        g.setColour (theme::bg.withAlpha (0.5f));
        g.fillRect (shade);
        g.setColour (theme::warn.withAlpha (0.09f));
        for (float hx = shade.getX() - shade.getHeight(); hx < shade.getRight(); hx += 6.0f)
            g.drawLine (hx, shade.getBottom(), hx + shade.getHeight(), shade.getY(), 1.0f);
    }
    if (! all)
    {
        g.setColour (theme::warn.withAlpha (0.75f));
        g.drawVerticalLine ((int) x, plot.getY(), plot.getBottom());
    }

    g.setFont (theme::label (8.5f));
    g.setColour (theme::warn.withAlpha (0.9f));
    const juce::String text = all ? "YOUR " + juce::String (gr.name).toUpperCase() + " PLAYS NONE OF THIS"
                                  : "INAUDIBLE ON YOUR GEAR <" + juce::String ((int) gr.limitHz) + " HZ";
    g.drawText (text, juce::Rectangle<float> (plot.getX() + 4.0f, plot.getBottom() - 13.0f, plot.getWidth() - 8.0f, 12.0f),
                juce::Justification::centredLeft, true);
}

void BassPanel::paintScope (juce::Graphics& g, juce::Rectangle<float> r)
{
    theme::drawInset (g, r);
    g.setColour (theme::cyan.withAlpha (0.2f));
    g.drawHorizontalLine ((int) r.getCentreY(), r.getX(), r.getRight());
    g.setFont (theme::label (9.0f));
    g.setColour (theme::faint);
    g.drawText ("BASS SCOPE  120 MS", r.reduced (6.0f, 3.0f), juce::Justification::topLeft);

    if (scope.size() < 2)
        return;

    float peak = 1.0e-4f;
    for (auto v : scope) peak = juce::jmax (peak, std::abs (v));
    const float gain = juce::jmin (r.getHeight() * 0.42f / peak, r.getHeight() * 0.42f * 64.0f);

    juce::Path p;
    for (size_t i = 0; i < scope.size(); ++i)
    {
        const float x = r.getX() + r.getWidth() * (float) i / (float) (scope.size() - 1);
        const float y = r.getCentreY() - scope[i] * gain;
        if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
    }
    const auto c = theme::gradient (theme::freqToT (dominantHz > 0.0 ? dominantHz : 60.0));
    theme::glowStroke (g, p, c, 1.8f);
    theme::scanlines (g, r, 0.14f);

    g.setFont (theme::mono (10.5f));
    g.setColour (theme::faint);
    g.drawText ("auto-gain " + theme::formatDb (ml::gainToDb (peak), 1, "dBFS pk"), r.reduced (5.0f, 2.0f), juce::Justification::topRight);
}

//==============================================================================
void BassPanel::paintGenres (juce::Graphics& g, juce::Rectangle<float> r)
{
    theme::drawInset (g, r);
    auto a = r.reduced (9.0f, 6.0f);

    // title + the verdict word
    auto top = a.removeFromTop (14.0f);
    g.setFont (theme::label (9.0f));
    g.setColour (theme::faint);
    g.drawText ("VS " + juce::String ((int) coach::genreHardnessTable().size()) + " GENRES"
                    + (mine.valid() ? (mineIsSong ? "  /  SONG" : "  /  LAST 3 S") : ""),
                top.withTrimmedRight (74.0f), juce::Justification::centredLeft, true);
    if (mine.valid())
    {
        g.setFont (theme::label (10.5f));
        g.setColour (heavinessColour (mine.loudnessDb));
        g.drawText (coach::hardnessWord (mine.loudnessDb).toUpperCase(), top, juce::Justification::centredRight, false);
    }
    a.removeFromTop (3.0f);

    const float scaleH = juce::jlimit (36.0f, 58.0f, a.getHeight() * 0.27f);
    paintScale (g, a.removeFromTop (scaleH), true);
    a.removeFromTop (3.0f);
    paintScale (g, a.removeFromTop (scaleH), false);
    a.removeFromTop (5.0f);

    auto line = [&a, &g] (const juce::String& caption, const juce::String& text, juce::Colour c)
    {
        if (a.getHeight() < 12.0f)
            return;
        auto row = a.removeFromTop (juce::jmin (14.0f, a.getHeight()));
        g.setFont (theme::label (8.5f));
        g.setColour (theme::faint);
        g.drawText (caption, row.removeFromLeft (54.0f), juce::Justification::centredLeft, false);
        g.setFont (theme::font (11.5f));
        g.setColour (c);
        g.drawText (text, row, juce::Justification::centredLeft, true);
    };

    const bool live = (int) proc.uiState.getProperty (ui::coachMode, 1) == 2;
    if (mine.valid())
    {
        auto pct = [] (double p) { return juce::String (juce::jlimit (1, 99, (int) std::round (p))) + "%"; };
        line ("HARDER", "than " + pct (mineRank.energyPercentile) + " of genres in energy, " + pct (mineRank.loudnessPercentile)
                            + " in loudness", theme::cyan);
    }
    if (mine.valid() && ! mineRank.nearest.empty())
    {
        juce::StringArray names;
        for (auto* gh : mineRank.nearest)
            names.add (gh->entry->name);
        line ("CLOSEST", names.joinIntoString (dot), theme::text);
    }
    else
    {
        line ("YOUR MIX", "play the song: " + juce::String (live ? "3" : "8") + " s of audio puts it on the scales", theme::dim);
    }

    if (haveTarget && targetHardness.loudness.isSet())
    {
        const auto& e = targetHardness.energy;
        const auto& l = targetHardness.loudness;
        line ("TARGET", shortTargetName (target) + dot + "E " + juce::String (e.lo, 1) + ".." + juce::String (e.hi, 1)
                        + "  L " + juce::String (l.lo, 1) + ".." + juce::String (l.hi, 1),
              theme::violet.brighter (0.45f));
    }

    if (ref.valid())
        line ("A/B REF", refName + dot + "E " + juce::String (ref.energyDb, 1) + "  L " + juce::String (ref.loudnessDb, 1), theme::warn);
}

void BassPanel::paintScale (juce::Graphics& g, juce::Rectangle<float> area, bool energy)
{
    auto head = area.removeFromTop (13.0f);
    auto axis = area.removeFromBottom (10.0f);
    const auto track = area.withTrimmedTop (4.0f).withTrimmedBottom (1.0f); // (the marker's head stays clear of the number)
    (energy ? energyTrack : loudnessTrack) = track;

    g.setFont (theme::label (8.5f));
    g.setColour (theme::dim);
    g.drawText (energy ? "ENERGY" : "LOUDNESS", head, juce::Justification::centredLeft, false);
    g.setFont (theme::label (7.5f));
    g.setColour (theme::faint);
    g.drawText (energy ? "RAW POWER < 120 HZ" : "K-WEIGHTED, LIKE LUFS", head.withTrimmedLeft (energy ? 50.0f : 62.0f),
                juce::Justification::centredLeft, true);

    if (mine.valid())
    {
        const double v = energy ? mine.energyDb : mine.loudnessDb;
        g.setFont (theme::mono (11.0f));
        g.setColour (theme::cyan);
        g.drawText (signedText (v) + (energy ? " dB" : " LU"), head, juce::Justification::centredRight, false);
    }

    // genre density
    g.setColour (theme::panelHi);
    g.fillRect (track);
    const auto& hgram = histogram[energy ? 0 : 1];
    if (! hgram.empty())
    {
        const float binW = track.getWidth() / (float) hgram.size();
        for (size_t i = 0; i < hgram.size(); ++i)
        {
            if (hgram[i] <= 0.0f)
                continue;
            const float hgt = juce::jmax (1.5f, track.getHeight() * 0.92f * hgram[i]);
            g.setColour (theme::dim.withAlpha (0.2f + 0.45f * hgram[i]));
            g.fillRect (track.getX() + binW * (float) i + 0.5f, track.getBottom() - hgt, binW - 1.0f, hgt);
        }
    }

    // the archetypes as faint ticks
    g.setColour (theme::text.withAlpha (0.12f));
    for (auto& [id, gh] : coach::archetypeHardness())
    {
        juce::ignoreUnused (id);
        const float x = scaleX (energy ? gh.energyMid : gh.loudnessMid, track);
        g.fillRect (x - 0.5f, track.getY(), 1.0f, 3.0f);
    }

    // the target's range
    if (haveTarget)
    {
        const auto& range = energy ? targetHardness.energy : targetHardness.loudness;
        if (range.isSet())
        {
            const float x0 = scaleX (range.lo, track), x1 = scaleX (range.hi, track);
            const auto band = juce::Rectangle<float> (x0, track.getY(), juce::jmax (2.0f, x1 - x0), track.getHeight());
            g.setColour (theme::violet.withAlpha (0.2f));
            g.fillRect (band);
            g.setColour (theme::violet.withAlpha (0.85f));
            g.fillRect (band.getX(), band.getY(), band.getWidth(), 1.5f);
            g.fillRect (band.getX(), band.getBottom() - 1.5f, band.getWidth(), 1.5f);
        }
    }

    g.setColour (theme::edge);
    g.drawRect (track, 1.0f);

    // markers: the A/B reference (amber, below) and your mix (cyan, above)
    auto marker = [&g, &track] (double v, juce::Colour c, bool above)
    {
        const bool under = v < scaleLo, over = v > scaleHi;
        const float x = scaleX (v, track);
        g.setColour (c.withAlpha (0.9f));
        g.fillRect (x - 0.75f, track.getY(), 1.5f, track.getHeight());
        const float y = above ? track.getY() : track.getBottom();
        if (under || over)
        {
            juce::Path arrow;
            const float d = under ? -1.0f : 1.0f;
            arrow.addTriangle (x + d * 6.0f, y, x, y - 4.5f, x, y + 4.5f);
            g.fillPath (arrow);
        }
        else
        {
            theme::diamond (g, { x, y }, 4.5f);
        }
    };
    if (ref.valid())
        marker (energy ? ref.energyDb : ref.loudnessDb, theme::warn, false);
    if (mine.valid())
        marker (energy ? mine.energyDb : mine.loudnessDb, theme::cyan, true);

    // axis
    g.setFont (theme::mono (9.0f));
    g.setColour (theme::faint);
    for (double v = scaleLo; v <= scaleHi + 0.01; v += 4.0)
    {
        const float x = scaleX (v, track);
        g.fillRect (x - 0.5f, track.getBottom(), 1.0f, 2.0f);
        const auto just = v <= scaleLo ? juce::Justification::centredLeft
                        : v >= scaleHi ? juce::Justification::centredRight : juce::Justification::centred;
        const float bx = v <= scaleLo ? x : v >= scaleHi ? x - 30.0f : x - 15.0f;
        g.drawText (juce::String ((int) v), juce::Rectangle<float> (bx, axis.getY(), 30.0f, axis.getHeight()), just, false);
    }
}

//==============================================================================
void BassPanel::mouseMove (const juce::MouseEvent& e)
{
    hover = e.position;
}

void BassPanel::mouseExit (const juce::MouseEvent&)
{
    hover = { -1.0f, -1.0f };
}

juce::String BassPanel::getHelpId (juce::Point<int> p)
{
    if (readoutArea.contains (p.toFloat()))
        return "bass.room";
    return view == genresView ? "bass.genres" : view == tipsView ? "bass.tips" : "bass.room";
}

juce::String BassPanel::getTooltip()
{
    if (view == spectrumView)
        return gear().limitHz > fLo && spectrumArea.contains (hover)
                   ? juce::String (gear().note) + " The shaded part is what you can't judge by ear on it."
                   : juce::String();
    if (view != genresView)
        return {};

    for (int s = 0; s < 2; ++s)
    {
        const auto& tr = s == 0 ? energyTrack : loudnessTrack;
        if (tr.isEmpty())
            continue;
        if (tr.withY (tr.getY() - 14.0f).withHeight (14.0f).contains (hover))
            return s == 0 ? "ENERGY: the bass's share (below 120 Hz) of the mix's raw, unweighted power - what moves the speaker "
                            "cones, drives the limiter and eats headroom. 0 dB = the bass is everything, -3 dB = half."
                          : "LOUDNESS: the same share K-weighted like LUFS - how much of the loudness you hear comes from the "
                            "bass. K-weighting discounts the deep sub, so this sits below the energy share; the gap is bigger "
                            "the more sub the song has.";
        if (! tr.expanded (0.0f, 5.0f).contains (hover))
            continue;

        const double db = scaleLo + (scaleHi - scaleLo) * (double) ((hover.x - tr.getX()) / tr.getWidth());
        juce::StringArray names;
        int count = 0;
        for (auto& gh : coach::genreHardnessTable())
        {
            const double mid = s == 0 ? gh.energyMid : gh.loudnessMid;
            if (std::abs (mid - db) <= 0.25)
            {
                ++count;
                if (names.size() < 8)
                    names.add (gh.entry->name);
            }
        }
        juce::String text = signedText (db) + (s == 0 ? " dB energy: " : " LU loudness: ");
        if (count == 0)
            text << "no genre is centred here";
        else
            text << juce::String (count) << (count == 1 ? " genre" : " genres") << " centred here - " << names.joinIntoString (", ")
                 << (count > names.size() ? ", ..." : "");
        return text;
    }
    return {};
}

//==============================================================================
void BassPanel::paintReadouts (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto& v = refAudible ? refImpact.live : impact.live; // last 3 s, bass = below 120 Hz
    const double toMix = v.mixLufs > -150.0 ? v.bassToMixLu() : -200.0;
    const double corr = monoCorr;
    const auto accent = refAudible ? theme::warn : theme::magenta;

    const float w = r.getWidth() / 4.0f;
    const bool compact = w < 84.0f;

    struct Item { const char* name; juce::String value; juce::Colour c; };
    const Item items[] = {
        { compact ? "LUFS-S" : "BASS LUFS-S", theme::formatDb (v.bassLufs, 1), theme::text },
        { compact ? "VS MIX" : "BASS VS MIX", toMix > -150.0 ? signedText (toMix) + (compact ? "" : " LU") : theme::formatDb (-200.0), theme::text },
        { compact ? "PEAK" : "BASS PEAK", theme::formatDb (v.bassPeakDb, 1, compact ? juce::String() : juce::String ("dB")), v.bassPeakDb > -1.0 ? theme::warn : theme::text },
        { compact ? "MONO" : "MONO <120", signedText (corr, 2), corr < 0.0 ? theme::bad : corr < 0.8 ? theme::warn : theme::good },
    };

    for (int i = 0; i < 4; ++i)
    {
        auto cell = juce::Rectangle<float> (r.getX() + w * (float) i, r.getY(), w - 4.0f, r.getHeight());
        const auto shape = theme::chamfer (cell, 6.0f);
        g.setColour (theme::panelHi);
        g.fillPath (shape);
        g.setColour (refAudible ? theme::warn.withAlpha (0.45f) : theme::edge);
        g.strokePath (shape, juce::PathStrokeType (1.0f));
        g.setColour (accent);
        g.fillRect (cell.getX() + 6.0f, cell.getY() - 0.5f, 16.0f, 2.0f);
        g.setFont (theme::label (8.5f));
        g.setColour (theme::dim);
        g.drawText (items[i].name, cell.reduced (7.0f, 6.0f), juce::Justification::topLeft, true);
        if (refAudible)
        {
            g.setColour (theme::warn);
            g.drawText ("REF", cell.reduced (6.0f, 6.0f), juce::Justification::topRight, false);
        }
        g.setFont (theme::mono (compact ? 14.0f : 15.0f));
        g.setColour (items[i].c);
        g.drawText (items[i].value, cell.reduced (7.0f, 6.0f), juce::Justification::bottomLeft, true);
    }
}
