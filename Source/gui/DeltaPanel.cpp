#include "DeltaPanel.h"

namespace
{
constexpr int fftOrder = 13;
constexpr double rangeDb = 96.0;
const juce::String degree (juce::CharPointer_UTF8 ("\xc2\xb0"));
const juce::String delta (juce::CharPointer_UTF8 ("\xce\x94"));
const juce::String phi (juce::CharPointer_UTF8 ("\xc3\x98"));

juce::String signedDb (double v, int decimals = 1)
{
    return (v > 0.04 ? "+" : "") + theme::num (v, decimals) + " dB";
}

juce::String shortHz (double hz)
{
    return hz >= 1000.0 ? theme::num (hz / 1000.0, 0) + "k" : theme::num (hz, 0);
}
} // namespace

juce::String DeltaPanel::shortName (int stage)
{
    switch (stage)
    {
        case AudioColorProcessor::deltaDc:        return "DC";
        case AudioColorProcessor::deltaPolarity:  return phi + " POL";
        case AudioColorProcessor::deltaPhase:     return "PHASE";
        case AudioColorProcessor::deltaWidth:     return "WIDTH";
        case AudioColorProcessor::deltaGainStage: return "GAIN";
        case AudioColorProcessor::deltaSrc:       return "SRC";
        case AudioColorProcessor::deltaBits:      return "BITS";
        default: break;
    }
    return "OFF";
}

DeltaPanel::DeltaPanel (AudioColorProcessor& p) : proc (p)
{
    setOpaque (true);

    const char* what[AudioColorProcessor::numDeltaTargets] = {
        "", "the DC filter and DC offset", "the polarity flip", "the phase offset", "the width settings",
        "the gain stage (gain knob + unity gain)", "the sample-rate conversion", "the bit depth reduction and dither"
    };
    for (int s = 1; s < AudioColorProcessor::numDeltaTargets; ++s)
    {
        chips.push_back (std::make_unique<DeltaButton> (proc, s, what[s], shortName (s)));
        addAndMakeVisible (*chips.back());
    }

    gainSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    gainSlider.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
    gainSlider.setColour (juce::Slider::trackColourId, theme::magenta);
    gainAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, ParamIDs::deltaGain, gainSlider);
    gainSlider.setTooltip ("Delta gain, 0 to +96 dB: boosts the difference so quiet changes (dither, filter ripple, "
                           "small phase shifts) become audible. A safety limiter keeps the delta below -6 dBFS");
    addAndMakeVisible (gainSlider);

    const int quick[5] = { 0, 24, 48, 72, 96 };
    for (int i = 0; i < 5; ++i)
    {
        auto& b = quickGain[(size_t) i];
        b.setButtonText (quick[i] == 0 ? juce::String ("0") : "+" + juce::String (quick[i]));
        b.setTooltip ("Delta gain " + signedDb (quick[i], 0)
                      + (quick[i] == 48 ? " - good for 16-bit dither" : quick[i] == 96 ? " - enough to hear 24-bit dither" : ""));
        b.onClick = [this, v = (float) quick[i]] { setGain (v); };
        addAndMakeVisible (b);
    }

    fitButton.getProperties().set ("accent", (juce::int64) theme::cyan.getARGB());
    fitButton.setTooltip ("Set the delta gain once so the current difference plays at about -30 dBFS");
    fitButton.onClick = [this]
    {
        if (rmsDb > -190.0f)
            setGain (juce::jlimit (0.0f, AudioColorProcessor::maxDeltaGainDb, std::round ((-30.0f - rmsDb) * 2.0f) * 0.5f));
    };
    addAndMakeVisible (fitButton);

    holdButton.setColour (juce::TextButton::buttonOnColourId, theme::text);
    holdButton.setTooltip ("Keep the current curve as a ghost: then switch the dither (or any setting) and compare. "
                           "Click again to clear");
    holdButton.onClick = [this] { heldPow.empty() ? holdCurrent() : clearHeld(); };
    addAndMakeVisible (holdButton);

    fft.setOrder (fftOrder);
    const int n = fft.getSize();
    frameL.assign ((size_t) n, 0.0f);
    frameR.assign ((size_t) n, 0.0f);
    powL.assign ((size_t) fft.getNumBins(), 0.0f);
    powR.assign ((size_t) fft.getNumBins(), 0.0f);
    avgPow.assign ((size_t) fft.getNumBins(), 0.0);
    scopeL.assign (8192, 0.0f);
    scopeR.assign (8192, 0.0f);

    setMouseCursor (juce::MouseCursor::CrosshairCursor);
}

//==============================================================================
void DeltaPanel::setGain (float db)
{
    if (auto* param = proc.apvts.getParameter (ParamIDs::deltaGain))
    {
        param->beginChangeGesture();
        param->setValueNotifyingHost (param->convertTo0to1 (db));
        param->endChangeGesture();
    }
}

double DeltaPanel::sampleRate() const
{
    const double fs = proc.getAnalysisRate();
    return fs > 1000.0 ? fs : 48000.0;
}

DeltaPanel::Config DeltaPanel::readConfig() const
{
    auto raw = [this] (const juce::String& id) { return proc.apvts.getRawParameterValue (id)->load(); };
    Config c;
    c.stage = juce::jlimit (0, AudioColorProcessor::numDeltaTargets - 1, proc.getActiveDelta());
    if (c.stage == AudioColorProcessor::deltaBits)
    {
        c.bitsOn = raw (ParamIDs::bitsOn) > 0.5f;
        c.bits = raw (ParamIDs::bitDepth);
        c.dither = raw (ParamIDs::dither) > 0.5f;
        c.shape = juce::jlimit (0, ml::BitDepthPreview::numShapes - 1, (int) raw (ParamIDs::ditherShape));
    }
    else if (c.stage == AudioColorProcessor::deltaSrc)
    {
        c.srcOn = raw (ParamIDs::srcOn) > 0.5f;
        c.srcHz = raw (ParamIDs::srcRate);
        c.srcMode = juce::jlimit (0, 2, juce::roundToInt (raw (ParamIDs::srcMode)));
    }
    return c;
}

juce::String DeltaPanel::describeLive (const Config& c) const
{
    switch (c.stage)
    {
        case AudioColorProcessor::deltaDc:        return "DC FILTER + OFFSET";
        case AudioColorProcessor::deltaPolarity:  return "POLARITY";
        case AudioColorProcessor::deltaPhase:     return "PHASE OFFSET";
        case AudioColorProcessor::deltaWidth:     return "STEREO WIDTH";
        case AudioColorProcessor::deltaGainStage: return "GAIN";
        case AudioColorProcessor::deltaSrc:
            return "SAMPLE RATE  /  " + ml::PreviewRates::format (c.srcHz).toUpperCase()
                   + (c.srcMode == 1 ? "  RAW" : c.srcMode == 2 ? "  STEPPED" : "  CLEAN");
        case AudioColorProcessor::deltaBits:
            return "BIT DEPTH  /  " + ml::PreviewBits::format (c.bits).toUpperCase() + "  /  "
                   + (c.dither ? juce::String (ml::BitDepthPreview::shapeName (c.shape)).toUpperCase() : juce::String ("NO DITHER"));
        default: break;
    }
    return {};
}

juce::String DeltaPanel::neutralHint (const Config& c) const
{
    auto raw = [this] (const juce::String& id) { return proc.apvts.getRawParameterValue (id)->load(); };
    const bool utilityStage = c.stage >= AudioColorProcessor::deltaDc && c.stage <= AudioColorProcessor::deltaGainStage;
    if (utilityStage && raw (ParamIDs::utilBypass) > 0.5f)
        return "THE UTILITY IS BYPASSED";

    switch (c.stage)
    {
        case AudioColorProcessor::deltaDc:
            if (raw (ParamIDs::dcFilter) < 0.5f && std::abs (raw (ParamIDs::dcOffset)) < 0.0005f)
                return "DC FILTER AND DC OFFSET ARE OFF";
            break;
        case AudioColorProcessor::deltaPolarity:
            if (raw (ParamIDs::invertL) < 0.5f && raw (ParamIDs::invertR) < 0.5f)
                return "NO CHANNEL IS INVERTED";
            break;
        case AudioColorProcessor::deltaPhase:
        {
            const float deg = raw (ParamIDs::phaseRotate);
            if (deg <= 0.05f || deg >= 359.95f)
                return "PHASE OFFSET IS 0" + degree;
            break;
        }
        case AudioColorProcessor::deltaWidth:
        {
            if (proc.isMonoInput())
                return "MONO INPUT: THERE IS NO SIDE SIGNAL TO CHANGE";
            const int nb = juce::jlimit (1, ml::BandSplitter::maxBands, (int) raw (ParamIDs::widthBands));
            bool any = false;
            for (int b = 0; b < nb; ++b)
                any = any || std::abs (raw (ParamIDs::width (b)) - 100.0f) > 0.01f;
            if (! any)
                return "EVERY BAND IS AT 100 % WIDTH";
            break;
        }
        case AudioColorProcessor::deltaGainStage:
            if (std::abs (raw (ParamIDs::gain)) < 0.05f && std::abs (raw (ParamIDs::inputGain)) < 0.05f
                && raw (ParamIDs::gainMatch) < 0.5f)
                return "BOTH GAINS ARE 0 dB AND UNITY GAIN IS OFF";
            break;
        case AudioColorProcessor::deltaSrc:
            if (! c.srcOn)
                return "SAMPLE-RATE PREVIEW IS OFF  (FORMAT PREVIEW)";
            if (c.srcHz >= sampleRate())
                return "TARGET RATE " + juce::String (juce::CharPointer_UTF8 ("\xe2\x89\xa5")) + " SESSION RATE: NOTHING CHANGES";
            break;
        case AudioColorProcessor::deltaBits:
            if (! c.bitsOn)
                return "BIT-DEPTH PREVIEW IS OFF  (FORMAT PREVIEW)";
            break;
        default: break;
    }
    return {};
}

//==============================================================================
void DeltaPanel::holdCurrent()
{
    if (! hasAvg)
        return;
    heldPow = avgPow;
    const auto c = shown;
    if (c.stage == AudioColorProcessor::deltaBits)
        heldLabel = (c.dither ? juce::String (ml::BitDepthPreview::shapeName (c.shape)) : juce::String ("No dither"))
                    + "  " + ml::PreviewBits::format (c.bits);
    else if (c.stage == AudioColorProcessor::deltaSrc)
        heldLabel = "SRC " + ml::PreviewRates::format (c.srcHz) + (c.srcMode == 1 ? " raw" : c.srcMode == 2 ? " stepped" : "");
    else
        heldLabel = describeLive (c);
    holdButton.setToggleState (true, juce::dontSendNotification);
    repaint();
}

void DeltaPanel::clearHeld()
{
    heldPow.clear();
    heldCols.clear();
    heldLabel.clear();
    holdButton.setToggleState (false, juce::dontSendNotification);
    repaint();
}

void DeltaPanel::refresh (double dtSeconds)
{
    const auto cfg = readConfig();
    const auto& ring = proc.getDeltaRing();
    const uint64_t wp = ring.getWritePosition();
    const double fs = sampleRate();
    const int n = fft.getSize();

    if (cfg != shown)
    {
        // new effect or new dither: restart the average, skipping the crossfade between effects
        shown = cfg;
        hasAvg = false;
        framesAveraged = 0;
        scopeCount = 0;
        analyzeFrom = wp + (uint64_t) (0.08 * fs);
        liveCols.clear();
    }

    rmsDb = proc.getDeltaRmsDb();
    peakDb = proc.getDeltaPeakDb();
    const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
    if (proc.getAndClearDeltaLimited())
        limitedUntil = now + 1.2;

    if (cfg.stage != 0 && wp != lastWrite && wp > analyzeFrom)
    {
        const uint64_t avail = wp - analyzeFrom;
        const int sc = (int) std::min<uint64_t> (avail, (uint64_t) scopeLen);
        ring.read (wp - (uint64_t) sc, scopeL.data(), scopeR.data(), sc);
        scopeCount = sc;

        if (avail >= (uint64_t) n)
        {
            ring.read (wp - (uint64_t) n, frameL.data(), frameR.data(), n);
            fft.power (frameL.data(), powL.data());
            fft.power (frameR.data(), powR.data());
            // equal-weight average over the first frames, then a ~0.8 s exponential average
            const double alpha = juce::jmax (1.0 - std::exp (-dtSeconds / 0.8), 1.0 / (framesAveraged + 1));
            for (size_t k = 0; k < avgPow.size(); ++k)
            {
                const double pk = 0.5 * ((double) powL[k] + (double) powR[k]);
                avgPow[k] = hasAvg ? avgPow[k] + alpha * (pk - avgPow[k]) : pk;
            }
            hasAvg = true;
            ++framesAveraged;
        }
    }
    lastWrite = wp;

    // ---- columns ----
    if (hasAvg)
        columnsFromBins (avgPow, liveCols);
    if (! heldPow.empty())
        columnsFromBins (heldPow, heldCols);
    theoryCols.clear();
    if (cfg.stage == AudioColorProcessor::deltaBits && cfg.bitsOn && cfg.dither)
        theoryColumns (theoryCols);

    // ---- auto range (rises at once, falls with hysteresis) ----
    float mx = -400.0f;
    for (auto* cols : { &liveCols, &heldCols, &theoryCols })
        for (float v : *cols)
            mx = juce::jmax (mx, v);
    if (mx > -390.0f)
    {
        const float want = 12.0f * std::ceil ((mx + 8.0f) / 12.0f);
        if (want > topDb || want < topDb - 30.0f)
            topDb = want;
    }

    // ---- oscilloscope auto zoom (6 dB steps; zooms out at once, in with hysteresis) ----
    float pk = 0.0f;
    for (int i = 0; i < scopeCount; ++i)
        pk = juce::jmax (pk, std::abs (scopeL[(size_t) i]), std::abs (scopeR[(size_t) i]));
    if (pk > 1.0e-12f)
    {
        const float z = juce::jlimit (0.0f, 210.0f, 6.0f * std::floor (-20.0f * std::log10 (pk / 0.85f) / 6.0f));
        if (z < scopeZoomDb || z >= scopeZoomDb + 12.0f)
            scopeZoomDb = z;
    }

    repaint();
}

//==============================================================================
float DeltaPanel::xForFreq (double f) const
{
    const double fHi = 0.5 * sampleRate();
    return specArea.getX() + specArea.getWidth() * (float) (std::log (juce::jmax (f, 1.0) / 20.0) / std::log (fHi / 20.0));
}

float DeltaPanel::yForDb (double db) const
{
    const double t = (topDb - db) / rangeDb;
    return specArea.getY() + 2.0f + (specArea.getHeight() - 4.0f) * (float) juce::jlimit (-0.05, 1.05, t);
}

void DeltaPanel::columnsFromBins (const std::vector<double>& bins, std::vector<float>& cols) const
{
    const int w = juce::jmax (2, (int) specArea.getWidth());
    cols.resize ((size_t) w);
    const double fs = sampleRate();
    const double binHz = fs / fft.getSize();
    const int last = (int) bins.size() - 1;
    const double fLo = 20.0, fHi = 0.5 * fs;
    const double minHalf = std::pow (2.0, 1.0 / 24.0); // at least 1/12 octave per column

    for (int x = 0; x < w; ++x)
    {
        double f0 = fLo * std::pow (fHi / fLo, (double) x / w);
        double f1 = fLo * std::pow (fHi / fLo, (double) (x + 1) / w);
        const double centre = std::sqrt (f0 * f1);
        if (f1 / f0 < minHalf * minHalf)
        {
            f0 = centre / minHalf;
            f1 = centre * minHalf;
        }
        const int k0 = juce::jlimit (1, last, (int) std::ceil (f0 / binHz));
        const int k1 = juce::jlimit (1, last, (int) std::floor (f1 / binHz));
        double p;
        if (k1 > k0)
        {
            double s = 0.0;
            for (int k = k0; k <= k1; ++k)
                s += bins[(size_t) k];
            p = s / (k1 - k0 + 1);
        }
        else // narrower than a bin: interpolate between the neighbouring bins
        {
            const double b = juce::jlimit (1.0, (double) last - 1.0, centre / binHz);
            const int i = (int) b;
            p = bins[(size_t) i] + (b - i) * (bins[(size_t) (i + 1)] - bins[(size_t) i]);
        }
        cols[(size_t) x] = (float) (10.0 * std::log10 (juce::jmax (p, 1.0e-40)));
    }
}

void DeltaPanel::theoryColumns (std::vector<float>& cols)
{
    // total requantisation error of flat TPDF is white with LSB^2 / 4 = 2^-2b; per FFT bin (Hann,
    // full-scale sine = 0 dB) that reads -6.02 b + 10 log10 (6 / N) dB, then the algorithm's shape
    const int w = juce::jmax (2, (int) specArea.getWidth());
    cols.resize ((size_t) w);
    const double fs = sampleRate();
    const auto& bp = theory.at (fs);
    const double base = -6.0206 * shown.bits + 10.0 * std::log10 (6.0 / fft.getSize());
    for (int x = 0; x < w; ++x)
    {
        const double f = 20.0 * std::pow (0.5 * fs / 20.0, (x + 0.5) / w);
        cols[(size_t) x] = (float) (base + bp.errorSpectrumDb (shown.shape, f, shown.dither));
    }
}

juce::Path DeltaPanel::curve (const std::vector<float>& cols, bool closed) const
{
    juce::Path p;
    if (cols.empty())
        return p;
    const float step = specArea.getWidth() / (float) cols.size();
    for (size_t i = 0; i < cols.size(); ++i)
    {
        const float x = specArea.getX() + step * ((float) i + 0.5f);
        const float y = yForDb (cols[i]);
        if (i == 0)
        {
            if (closed)
            {
                p.startNewSubPath (specArea.getX(), specArea.getBottom());
                p.lineTo (specArea.getX(), y);
                p.lineTo (x, y);
            }
            else
                p.startNewSubPath (x, y);
        }
        else
            p.lineTo (x, y);
    }
    if (closed)
    {
        p.lineTo (specArea.getRight(), yForDb (cols.back()));
        p.lineTo (specArea.getRight(), specArea.getBottom());
        p.closeSubPath();
    }
    return p;
}

//==============================================================================
void DeltaPanel::resized()
{
    auto r = getLocalBounds().reduced (14, 10);
    r.removeFromTop (26);

    chipsRow = r.removeFromTop (22);
    {
        auto row = chipsRow;
        chipCaption = row.removeFromLeft (54).toFloat();
        const int cw = juce::jmin (68, row.getWidth() / (int) chips.size());
        for (auto& c : chips)
            c->setBounds (row.removeFromLeft (cw).reduced (2, 0));
    }
    r.removeFromTop (6);

    gainRow = r.removeFromTop (22);
    {
        auto row = gainRow;
        const bool compact = row.getWidth() < 560;
        gainCaption = row.removeFromLeft (compact ? 48 : 54).toFloat();
        holdButton.setBounds (row.removeFromRight (compact ? 48 : 54));
        row.removeFromRight (compact ? 4 : 6);
        fitButton.setBounds (row.removeFromRight (compact ? 34 : 40));
        row.removeFromRight (compact ? 4 : 6);
        for (int i = (int) quickGain.size(); --i >= 0;)
            quickGain[(size_t) i].setBounds (row.removeFromRight (compact ? 31 : 38).reduced (1, 0));
        row.removeFromRight (compact ? 4 : 6);
        gainValueArea = row.removeFromRight (compact ? 58 : 66).toFloat();
        gainSlider.setBounds (row);
    }
    r.removeFromTop (8);

    const int scopeW = juce::jlimit (180, 380, (int) (r.getWidth() * 0.36f));
    scopeArea = r.removeFromRight (scopeW).toFloat();
    r.removeFromRight (8);
    specArea = r.toFloat();

    liveCols.clear();
    heldCols.clear();
    theoryCols.clear();
    background.invalidate();
}

void DeltaPanel::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (! scopeArea.contains (e.position) || wheel.deltaY == 0.0f)
        return;
    scopeLen = juce::jlimit (128, 8192, wheel.deltaY > 0.0f ? scopeLen / 2 : scopeLen * 2);
    repaint();
}

void DeltaPanel::paint (juce::Graphics& g)
{
    background.draw (g, getLocalBounds(), [this] (juce::Graphics& bg)
    {
        theme::drawPanel (bg, getLocalBounds().toFloat(), delta + " DELTA  //  HEAR WHAT EACH EFFECT CHANGES", theme::magenta);
        theme::drawInset (bg, specArea);
        theme::drawInset (bg, scopeArea);
    });

    g.setFont (theme::label (10.0f));
    g.setColour (theme::dim);
    g.drawText ("LISTEN", chipCaption, juce::Justification::centredLeft, true);
    g.drawText (delta + " GAIN", gainCaption, juce::Justification::centredLeft, true);

    const float gainDb = proc.apvts.getRawParameterValue (ParamIDs::deltaGain)->load();
    g.setFont (theme::mono (15.0f));
    g.setColour (gainDb > 0.25f ? theme::magenta.brighter (0.3f) : theme::dim);
    g.drawText (signedDb (gainDb), gainValueArea, juce::Justification::centred, true);

    paintSpectrum (g);
    paintScope (g);

    if (juce::Time::getMillisecondCounterHiRes() * 0.001 < limitedUntil)
        theme::tag (g, juce::Rectangle<float> (specArea.getRight() - 72.0f, specArea.getY() + 6.0f, 64.0f, 16.0f), "LIMITED", theme::bad, true);
}

void DeltaPanel::paintSpectrum (juce::Graphics& g)
{
    const auto a = specArea;
    juce::Graphics::ScopedSaveState state (g);
    g.reduceClipRegion (a.reduced (1.0f).toNearestInt());

    // grid
    const double fs = sampleRate();
    g.setFont (theme::mono (10.0f));
    float labelsEnd = a.getX();
    for (double f : { 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0, 20000.0 })
    {
        if (f >= 0.5 * fs)
            continue;
        const float x = xForFreq (f);
        g.setColour (theme::grid);
        g.fillRect (x, a.getY(), 1.0f, a.getHeight());
        g.setColour (theme::faint);
        const auto label = shortHz (f);
        const float w = theme::textWidth (g.getCurrentFont(), label) + 2.0f;
        // right of its line, near the right edge left of it, and not where another one is
        const float from = x + 2.0f + w <= a.getRight() - 2.0f ? x + 2.0f : x - w - 2.0f;
        if (from >= labelsEnd + 5.0f)
        {
            g.drawText (label, juce::Rectangle<float> (from, a.getBottom() - 14.0f, w, 13.0f), juce::Justification::centredLeft, false);
            labelsEnd = from + w;
        }
    }
    for (int i = 1; i < (int) (rangeDb / 12.0); ++i)
    {
        const double db = topDb - 12.0 * i;
        const float y = yForDb (db);
        g.setColour (theme::grid);
        g.fillRect (a.getX(), y, a.getWidth(), 1.0f);
        // (not under the three lines of text at the top left)
        if (i % 2 == 0 && shown.stage != 0 && y - 13.0f > a.getY() + 6.0f + 14.0f + 15.0f + 14.0f + 2.0f)
        {
            g.setColour (theme::faint);
            g.drawText (theme::num (db, 0), juce::Rectangle<float> (a.getX() + 3.0f, y - 13.0f, 44.0f, 12.0f), juce::Justification::centredLeft);
        }
    }

    auto info = a.reduced (8.0f, 6.0f);
    if (shown.stage == 0)
    {
        g.setColour (theme::dim);
        g.setFont (theme::label (11.0f));
        auto t = a.withSizeKeepingCentre (a.getWidth() - 24.0f, 60.0f);
        g.drawFittedText (delta + " IS OFF  -  PICK AN EFFECT ABOVE, OR A " + delta + " BUTTON NEXT TO ANY CONTROL",
                          t.removeFromTop (20.0f).toNearestInt(), juce::Justification::centred, 1, 0.7f);
        g.setFont (theme::font (11.5f));
        g.setColour (theme::faint);
        g.drawFittedText ("You then hear only what that effect changes. Raise " + delta + " GAIN for quiet differences such as dither.",
                          t.toNearestInt(), juce::Justification::centredTop, 2, 0.85f);
        return;
    }

    // held ghost
    if (! heldCols.empty())
    {
        auto p = curve (heldCols, false);
        juce::Path dotted;
        const float dashes[] = { 2.0f, 3.0f };
        juce::PathStrokeType (1.6f).createDashedStroke (dotted, p, dashes, 2);
        g.setColour (theme::text.withAlpha (0.8f));
        g.fillPath (dotted);
    }

    // live
    if (! liveCols.empty())
    {
        const double fHi = 0.5 * fs;
        g.setGradientFill (theme::frequencyGradient (a.getX(), a.getRight(), 20.0, fHi, 0.12f));
        g.fillPath (curve (liveCols, true));
        theme::glowStroke (g, curve (liveCols, false), theme::frequencyGradient (a.getX(), a.getRight(), 20.0, fHi, 1.0f), 1.5f);
    }

    // theory (dither), on top: where the measurement should sit
    if (! theoryCols.empty())
    {
        auto p = curve (theoryCols, false);
        juce::Path dashed;
        const float dashes[] = { 6.0f, 4.0f };
        juce::PathStrokeType (1.4f).createDashedStroke (dashed, p, dashes, 2);
        g.setColour (theme::bg.withAlpha (0.7f));
        g.strokePath (dashed, juce::PathStrokeType (2.0f));
        g.setColour (theme::cyan);
        g.fillPath (dashed);
    }

    // ---- text ----
    g.setFont (theme::label (10.5f));
    g.setColour (theme::text);
    g.drawText (describeLive (shown), info.removeFromTop (14.0f), juce::Justification::centredLeft, true);
    g.setFont (theme::mono (12.0f));
    g.setColour (theme::dim);
    juce::String levels = "RMS " + theme::formatDb (rmsDb, 1) + "  PEAK " + theme::formatDb (peakDb, 1) + " dBFS";
    if (shown.stage == AudioColorProcessor::deltaBits && shown.bitsOn && rmsDb > -300.0f)
    {
        const double lsb = std::exp2 (-(shown.bits - 1.0));
        levels << "  =  " << theme::num (juce::Decibels::decibelsToGain ((double) rmsDb, -400.0) / lsb, 2) << " LSB RMS";
    }
    g.drawText (levels, info.removeFromTop (15.0f), juce::Justification::centredLeft, true);

    // legend
    auto legend = info.removeFromTop (14.0f);
    g.setFont (theme::label (9.5f));
    auto item = [&g, &legend] (juce::Colour c, const juce::String& text, bool dashedLine)
    {
        const float w = theme::textWidth (theme::label (9.5f), text) + 26.0f;
        auto r = legend.removeFromLeft (w);
        legend.removeFromLeft (10.0f);
        g.setColour (c);
        if (dashedLine)
            for (float x = r.getX(); x < r.getX() + 14.0f; x += 5.0f)
                g.fillRect (x, r.getCentreY() - 0.75f, 3.0f, 1.5f);
        else
            g.fillRect (r.getX(), r.getCentreY() - 1.0f, 14.0f, 2.0f);
        g.drawText (text, r.withTrimmedLeft (19.0f), juce::Justification::centredLeft, false);
    };
    if (! theoryCols.empty())
        item (theme::cyan, "THEORY", true);
    if (! heldCols.empty())
        item (theme::text.withAlpha (0.8f), "HELD: " + heldLabel.toUpperCase(), true);

    const auto hint = neutralHint (shown);
    if (hint.isNotEmpty())
    {
        g.setFont (theme::label (11.0f));
        g.setColour (theme::warn);
        g.drawFittedText (hint, a.withSizeKeepingCentre (a.getWidth() - 20.0f, 20.0f).toNearestInt(), juce::Justification::centred, 1, 0.7f);
    }
    else if (! hasAvg)
    {
        g.setFont (theme::label (10.0f));
        g.setColour (theme::faint);
        g.drawText ("MEASURING...", a.withSizeKeepingCentre (200.0f, 20.0f), juce::Justification::centred);
    }
}

void DeltaPanel::paintScope (juce::Graphics& g)
{
    const auto a = scopeArea.reduced (1.0f);
    juce::Graphics::ScopedSaveState state (g);
    g.reduceClipRegion (a.toNearestInt());

    const float cy = a.getCentreY();
    const float half = a.getHeight() * 0.5f - 6.0f;
    const float gain = juce::Decibels::decibelsToGain (scopeZoomDb, -400.0f);

    g.setColour (theme::gridHi);
    g.fillRect (a.getX(), cy, a.getWidth(), 1.0f);

    g.setFont (theme::mono (10.0f));
    const bool lsbGrid = shown.stage == AudioColorProcessor::deltaBits && shown.bitsOn;
    if (lsbGrid)
    {
        // grid in LSBs of the target word length: lines a power-of-two number of LSBs apart, at least
        // 12 px. All in double - at high word lengths one LSB is far below a pixel, and an int counter
        // would overflow and never end (that hung the window with the bit-depth delta at 25-32 bits).
        const double lsb = std::exp2 (-((double) shown.bits - 1.0));
        const double lsbPx = lsb * gain * half;
        if (lsbPx > 0.0 && std::isfinite (lsbPx))
        {
            const double step = std::exp2 (std::ceil (std::log2 (juce::jmax (1.0, 12.0 / lsbPx))));
            const int lines = (int) juce::jmin (64.0, std::floor ((half + 0.5) / (step * lsbPx)));
            for (int i = 1; i <= lines; ++i)
            {
                const double k = step * i;
                const float dy = (float) (k * lsbPx);
                g.setColour (theme::grid);
                g.fillRect (a.getX(), cy - dy, a.getWidth(), 1.0f);
                g.fillRect (a.getX(), cy + dy, a.getWidth(), 1.0f);
                if (i == lines) // label the outermost line
                {
                    g.setColour (theme::faint);
                    g.drawText ("+" + (k < 1.0e6 ? juce::String ((juce::int64) k) : juce::String (k, 0)) + " LSB",
                                juce::Rectangle<float> (a.getRight() - 92.0f, juce::jmax (a.getY() + 16.0f, cy - dy - 12.0f), 88.0f, 11.0f),
                                juce::Justification::centredRight);
                }
            }
        }
    }
    else
    {
        for (float f : { 0.5f, 1.0f })
        {
            g.setColour (theme::grid);
            g.fillRect (a.getX(), cy - f * half, a.getWidth(), 1.0f);
            g.fillRect (a.getX(), cy + f * half, a.getWidth(), 1.0f);
        }
        if (shown.stage != 0)
        {
            g.setColour (theme::faint);
            g.drawText (theme::formatDb (-scopeZoomDb, 0, "dBFS"),
                        juce::Rectangle<float> (a.getRight() - 70.0f, juce::jmax (a.getY() + 16.0f, cy - half - 12.0f), 66.0f, 11.0f),
                        juce::Justification::centredRight);
        }
    }

    // captions
    g.setFont (theme::label (9.5f));
    g.setColour (theme::dim);
    g.drawText ("SCOPE", a.reduced (7.0f, 5.0f).removeFromTop (12.0f), juce::Justification::centredLeft);
    if (shown.stage == 0)
        return;

    g.setColour (theme::magenta);
    g.drawText ("L", a.reduced (7.0f, 5.0f).removeFromTop (12.0f).withTrimmedLeft (46.0f), juce::Justification::centredLeft);
    g.setColour (theme::cyan);
    g.drawText ("R", a.reduced (7.0f, 5.0f).removeFromTop (12.0f).withTrimmedLeft (58.0f), juce::Justification::centredLeft);

    const double fs = sampleRate();
    g.setFont (theme::mono (10.0f));
    g.setColour (theme::faint);
    g.drawText (juce::String (scopeLen) + " smp  " + theme::num (1000.0 * scopeLen / fs, scopeLen / fs < 0.01 ? 1 : 0)
                    + " ms  /  ZOOM +" + theme::num (scopeZoomDb, 0) + " dB",
                a.reduced (6.0f, 3.0f).removeFromBottom (12.0f), juce::Justification::centredRight);

    if (scopeCount < 2)
        return;

    // traces: L magenta, R cyan; min/max envelope when there are more samples than pixels
    const int w = juce::jmax (2, (int) a.getWidth());
    auto trace = [&] (const std::vector<float>& s, juce::Colour c, float width)
    {
        const int count = scopeCount;
        const int offset = scopeLen - count; // left-pad while the buffer is still filling
        juce::Path p;
        if (scopeLen > 2 * w)
        {
            for (int x = 0; x < w; ++x)
            {
                const int i0 = (int) ((int64_t) x * scopeLen / w) - offset;
                const int i1 = (int) ((int64_t) (x + 1) * scopeLen / w) - offset;
                if (i1 <= 0)
                    continue;
                float lo = 1.0e9f, hi = -1.0e9f;
                for (int i = juce::jmax (0, i0); i < juce::jmin (count, i1); ++i)
                {
                    lo = juce::jmin (lo, s[(size_t) i]);
                    hi = juce::jmax (hi, s[(size_t) i]);
                }
                if (lo > hi)
                    continue;
                const float px = a.getX() + (float) x;
                p.addRectangle (px, cy - juce::jlimit (-half - 4.0f, half + 4.0f, hi * gain * half), 1.0f,
                                juce::jmax (1.0f, (hi - lo) * gain * half));
            }
            g.setColour (c);
            g.fillPath (p);
            return;
        }
        for (int i = 0; i < count; ++i)
        {
            const float x = a.getX() + a.getWidth() * (float) (i + offset) / (float) (scopeLen - 1);
            const float y = cy - juce::jlimit (-half - 4.0f, half + 4.0f, s[(size_t) i] * gain * half);
            if (i == 0)
                p.startNewSubPath (x, y);
            else
                p.lineTo (x, y);
        }
        theme::glowStroke (g, p, c, width);
    };
    trace (scopeR, theme::cyan.withAlpha (0.75f), 1.0f);
    trace (scopeL, theme::magenta, 1.2f);
}
