#include "WidthPanel.h"
#include "SpectrumView.h"

namespace
{
constexpr int fftOrder = 13;
constexpr float plotLeft = 30.0f, plotBottom = 16.0f, headerH = 30.0f;

juce::String widthText (double v)
{
    return v < 0.5 ? juce::String ("MONO") : juce::String (juce::roundToInt (v)) + " %";
}

juce::String shortHz (double hz)
{
    return hz >= 1000.0 ? theme::num (hz / 1000.0, hz >= 10000.0 ? 0 : 1) + "k" : theme::num (hz, 0);
}
} // namespace

WidthPanel::WidthPanel (AnalysisHub& h, AudioColorProcessor& p)
    : hub (h), proc (p), deltaButton (p, AudioColorProcessor::deltaWidth, "the width settings")
{
    setOpaque (true);
    addAndMakeVisible (deltaButton);

    for (int b = 0; b < maxBands; ++b)
    {
        auto& k = knobs[(size_t) b];
        k.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 62, 18);
        k.setMouseDragSensitivity (560); // heavy: about 3x the mouse travel of a light knob
        knobAtts[(size_t) b] = std::make_unique<SliderAtt> (proc.apvts, ParamIDs::width (b), k);
        k.getProperties().set ("origin", k.valueToProportionOfLength (100.0));
        k.textFromValueFunction = widthText;
        k.valueFromTextFunction = [&k] (const juce::String& t)
        {
            if (t.containsIgnoreCase ("mono"))
                return 0.0;
            return juce::jlimit (0.0, 200.0, std::abs (ml::parseNumber (t).value_or (k.getValue()))); // "120,5" = 120.5 %
        };
        k.updateText();
        k.setTooltip ("Stereo width of band " + juce::String (b + 1)
                      + ": 0 % = mono, 100 % = unchanged, 200 % = twice the side signal (double-click: 100 %)");
        k.onValueChange = [this] { overlayDirty = true; };
        addChildComponent (k);

        // solo / mute: hear this band on its own, or without it
        auto& so = soloButtons[(size_t) b];
        auto& mu = muteButtons[(size_t) b];
        so.setButtonText ("S");
        mu.setButtonText ("M");
        for (auto* btn : { &so, &mu })
        {
            btn->setClickingTogglesState (true);
            btn->getProperties().set ("noLed", true);
            addChildComponent (btn);
        }
        so.setColour (juce::TextButton::buttonOnColourId, theme::yellow);
        mu.setColour (juce::TextButton::buttonOnColourId, theme::bad);
        so.setTooltip ("Solo band " + juce::String (b + 1) + ": hear only this band (several can be soloed)");
        mu.setTooltip ("Mute band " + juce::String (b + 1) + ": hear the mix without this band");
        soloAtts[(size_t) b] = std::make_unique<ButtonAtt> (proc.apvts, ParamIDs::widthSolo (b), so);
        muteAtts[(size_t) b] = std::make_unique<ButtonAtt> (proc.apvts, ParamIDs::widthMute (b), mu);
        // every band soloed sounds like none, every band muted is silence: then they all cancel
        auto bands = [this] { return (int) proc.apvts.getRawParameterValue (ParamIDs::widthBands)->load(); };
        so.onClick = [this, bands] { proc.cancelWhenAllOn (ParamIDs::widthSolo, bands()); };
        mu.onClick = [this, bands] { proc.cancelWhenAllOn (ParamIDs::widthMute, bands()); };
    }

    for (int i = 0; i < maxBands; ++i)
    {
        auto& b = countButtons[(size_t) i];
        b.setButtonText (juce::String (i + 1));
        b.setRadioGroupId (3001);
        b.setColour (juce::TextButton::buttonOnColourId, theme::magenta);
        b.setTooltip ("Split the width control into " + juce::String (i + 1) + (i == 0 ? " band" : " bands"));
        b.onClick = [this, i] { if (countAtt) countAtt->setValueAsCompleteGesture ((float) (i + 1)); };
        addAndMakeVisible (b);
    }
    countAtt = std::make_unique<juce::ParameterAttachment> (
        *proc.apvts.getParameter (ParamIDs::widthBands),
        [this] (float v)
        {
            for (int i = 0; i < maxBands; ++i)
                countButtons[(size_t) i].setToggleState (i + 1 == juce::roundToInt (v), juce::dontSendNotification);
        },
        nullptr);
    countAtt->sendInitialUpdate();

    resetButton.getProperties().set ("accent", (juce::int64) theme::magenta.getARGB());
    resetButton.setTooltip ("Set every band back to 100 % width");
    resetButton.onClick = [this]
    {
        for (int b = 0; b < maxBands; ++b)
            if (auto* param = proc.apvts.getParameter (ParamIDs::width (b)))
            {
                param->beginChangeGesture();
                param->setValueNotifyingHost (param->convertTo0to1 (100.0f));
                param->endChangeGesture();
            }
    };
    addAndMakeVisible (resetButton);

    setMouseCursor (juce::MouseCursor::CrosshairCursor);
    vblank = juce::VBlankAttachment (this, [this] { onVBlank(); });
}

//==============================================================================
int WidthPanel::getNumBands() const
{
    return juce::jlimit (1, maxBands, (int) proc.apvts.getRawParameterValue (ParamIDs::widthBands)->load());
}

bool WidthPanel::stepCrossovers()
{
    // the parameters, ordered exactly like the processor's BandSplitter, so lines sit where the audio splits
    const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
    const double dt = lastStep > 0.0 ? now - lastStep : 0.0;
    lastStep = now;
    float req[maxXo];
    for (int k = 0; k < maxXo; ++k)
        req[k] = proc.apvts.getRawParameterValue (ParamIDs::widthXover (k))->load();
    const double fs = hub.getSampleRate() > 0.0 ? hub.getSampleRate() : proc.getAnalysisRate();
    xo.setTargets (ml::BandSplitter::orderedCrossovers (req, fs), getNumBands() - 1);
    xo.setHeld (dragging);
    return xo.step (dt);
}

void WidthPanel::onVBlank()
{
    lastVBlank = juce::Time::getMillisecondCounterHiRes() * 0.001;
    if (! isShowing())
        return;
    if (stepCrossovers() || overlayDirty)
    {
        overlayDirty = false;
        repaintDynamic();
    }
}

void WidthPanel::repaintDynamic()
{
    // the plot (lines, band tints, headers), the leaders above the knobs and the ranges under
    // them - never the knobs themselves, so a drag costs one cached blit plus the overlays
    repaint (plot.toNearestInt().expanded (4));
    repaint (juce::Rectangle<int> (strip.getX() - 6, strip.getY() - 2, strip.getWidth() + 12, 18));
    repaint (juce::Rectangle<int> (strip.getX() - 6, strip.getBottom() - 17, strip.getWidth() + 12, 17));
}

double WidthPanel::bandLo (int b) const   { return b == 0 ? fLo : xo.shownHz (b - 1); }
double WidthPanel::bandHi (int b) const   { return b >= shownBands - 1 ? fHi : xo.shownHz (b); }
double WidthPanel::targetLo (int b) const { return b == 0 ? fLo : xo.targetHz (b - 1); }
double WidthPanel::targetHi (int b) const { return b >= shownBands - 1 ? fHi : xo.targetHz (b); }

float WidthPanel::xForFreq (double f) const
{
    return plot.getX() + plot.getWidth() * (float) (std::log (juce::jmax (f, 1.0) / fLo) / std::log (fHi / fLo));
}

double WidthPanel::freqForX (float x) const
{
    return fLo * std::pow (fHi / fLo, (double) ((x - plot.getX()) / plot.getWidth()));
}

float WidthPanel::bottomDb() const
{
    return topDb() - (float) (int) proc.uiState.getProperty (ui::rangeDb, 90);
}

float WidthPanel::yForDb (float db) const
{
    const float t = (db - bottomDb()) / (topDb() - bottomDb());
    return plot.getBottom() - juce::jlimit (-0.02f, 1.02f, t) * plot.getHeight();
}

//==============================================================================
void WidthPanel::resized()
{
    auto r = getLocalBounds().reduced (14, 10);
    auto title = r.removeFromTop (22);
    resetButton.setBounds (title.removeFromRight (62));
    title.removeFromRight (6);
    deltaButton.setBounds (title.removeFromRight (34).withSizeKeepingCentre (34, 20));
    title.removeFromRight (10);
    for (int i = maxBands; --i >= 0;)
        countButtons[(size_t) i].setBounds (title.removeFromRight (26).reduced (1, 0));
    countCaption = title.removeFromRight (56);
    r.removeFromTop (8);

    knobSize = juce::jlimit (54, 84, (int) ((float) r.getWidth() / 7.2f));
    const int stripH = 16 + knobSize + 18 + 4 + 22 + 2 + 16; // wire, knob + value, S/M buttons, frequency range
    strip = r.removeFromBottom (stripH);
    r.removeFromBottom (4);

    plot = r.toFloat().withTrimmedLeft (plotLeft).withTrimmedBottom (plotBottom).withTrimmedRight (2.0f);
    shownBands = -1; // force a knob layout pass
    updateLayout();
    computeColumns();
}

void WidthPanel::updateLayout()
{
    const double fs = hub.getSampleRate() > 0.0 ? hub.getSampleRate() : proc.getAnalysisRate();
    fHi = juce::jmin (22000.0, 0.5 * fs);

    const int nb = getNumBands();
    const int range = (int) proc.uiState.getProperty (ui::rangeDb, 90);
    if (nb == shownBands && range == shownRange && std::abs (fHi - shownHi) < 0.5)
        return;

    if (range != shownRange || std::abs (fHi - shownHi) >= 0.5)
        background.invalidate(); // the grid
    shownBands = nb;
    shownRange = range;
    shownHi = fHi;
    stepCrossovers();

    // knobs: fixed slots, evenly spread for the number of bands - moving a crossover never moves them
    const float slotW = (float) strip.getWidth() / (float) nb;
    for (int b = 0; b < maxBands; ++b)
    {
        auto& k = knobs[(size_t) b];
        const bool on = b < nb;
        k.setVisible (on);
        soloButtons[(size_t) b].setVisible (on);
        muteButtons[(size_t) b].setVisible (on);
        if (! on)
            continue;
        const float x = (float) strip.getX() + slotW * ((float) b + 0.5f);
        knobCentreX[(size_t) b] = x;
        k.setBounds (juce::roundToInt (x - (float) knobSize * 0.5f) - 4, strip.getY() + 16, knobSize + 8, knobSize + 18);
        const int bw = juce::jmin (30, (knobSize + 4) / 2), by = strip.getY() + 16 + knobSize + 18 + 4;
        soloButtons[(size_t) b].setBounds (juce::roundToInt (x) - bw - 1, by, bw, 22);
        muteButtons[(size_t) b].setBounds (juce::roundToInt (x) + 1, by, bw, 22);
    }
    knobColours.fill (0);
    updateKnobColours();
    curveLayer.invalidate();
    repaint();
}

void WidthPanel::updateKnobColours()
{
    // each knob wears its band's colour (where the band sits in the spectrum); set through a
    // property + repaint, which is cheap - a Slider colour change would rebuild its text box
    for (int b = 0; b < shownBands; ++b)
    {
        const auto c = theme::gradient (theme::freqToT (std::sqrt (targetLo (b) * targetHi (b)))).getARGB();
        if (c != knobColours[(size_t) b])
        {
            knobColours[(size_t) b] = c;
            knobs[(size_t) b].getProperties().set ("ringColour", (juce::int64) c);
            knobs[(size_t) b].repaint();
        }
    }
}

//==============================================================================
void WidthPanel::refresh (double dt)
{
    if (fft.getOrder() != fftOrder)
    {
        fft.setOrder (fftOrder);
        const auto nb = (size_t) fft.getNumBins();
        input.assign ((size_t) fft.getSize(), 0.0f);
        powM.assign (nb, 0.0f);
        powS.assign (nb, 0.0f);
        smoothM.assign (nb, -200.0f);
        smoothS.assign (nb, -200.0f);
    }

    // no display frames (no window yet, or headless): animate from the timer instead
    if (juce::Time::getMillisecondCounterHiRes() * 0.001 - lastVBlank > 0.1)
        if (stepCrossovers())
            overlayDirty = true;

    const double fs = hub.getSampleRate();
    if (fs <= 0.0)
        return;
    binHz = fs / fft.getSize();
    updateLayout();
    {
        const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
        if (now - lastColourUpdate > 0.1)
        {
            lastColourUpdate = now;
            updateKnobColours();
        }
    }

    const int n = fft.getSize();
    hub.copyLatest (AnalysisHub::sigM, input.data(), n);
    fft.power (input.data(), powM.data());
    hub.copyLatest (AnalysisHub::sigS, input.data(), n);
    fft.power (input.data(), powS.data());

    const float tilt = ui::tiltForId ((int) proc.uiState.getProperty (ui::tilt, 3));
    const double releaseMs = juce::jlimit (20.0, 5000.0, (double) proc.uiState.getProperty (ui::response, 350.0));
    const float cAttack = (float) (1.0 - std::exp (-dt / 0.012));
    const float cRelease = (float) (1.0 - std::exp (-dt / (releaseMs * 0.001)));

    for (size_t k = 1; k < powM.size(); ++k)
    {
        const float tiltDb = tilt * (float) std::log2 ((double) k * binHz / 1000.0);
        const float m = 10.0f * std::log10 (powM[k] + 1.0e-20f) + tiltDb;
        const float s = 10.0f * std::log10 (powS[k] + 1.0e-20f) + tiltDb;
        smoothM[k] += (m > smoothM[k] ? cAttack : cRelease) * (m - smoothM[k]);
        smoothS[k] += (s > smoothS[k] ? cAttack : cRelease) * (s - smoothS[k]);
    }

    // per-band mid / side energy of the output (for the measured correlation), in the bands the audio uses
    const double cBand = 1.0 - std::exp (-dt / 0.35);
    const int maxBin = (int) powM.size() - 1;
    for (int b = 0; b < shownBands; ++b)
    {
        const int k0 = juce::jlimit (1, maxBin, (int) std::ceil (targetLo (b) / binHz));
        const int k1 = juce::jlimit (k0, maxBin, (int) std::floor (targetHi (b) / binHz));
        double m = 0.0, s = 0.0;
        for (int k = k0; k <= k1; ++k)
        {
            m += powM[(size_t) k];
            s += powS[(size_t) k];
        }
        bandMid[(size_t) b] += cBand * (m - bandMid[(size_t) b]);
        bandSide[(size_t) b] += cBand * (s - bandSide[(size_t) b]);
    }

    computeColumns();
    curveLayer.invalidate();
    repaint (plot.toNearestInt().expanded (4));
}

float WidthPanel::dbAtFreq (const std::vector<float>& bins, double f) const
{
    if (bins.size() < 3)
        return -200.0f;
    const double k = f / binHz;
    const int k0 = juce::jlimit (1, (int) bins.size() - 2, (int) k);
    const float t = (float) juce::jlimit (0.0, 1.0, k - k0);
    return bins[(size_t) k0] + t * (bins[(size_t) k0 + 1] - bins[(size_t) k0]);
}

void WidthPanel::computeColumns()
{
    const int w = juce::jmax (1, (int) plot.getWidth());
    colM.assign ((size_t) w, -200.0f);
    colS.assign ((size_t) w, -200.0f);
    if (smoothM.size() < 3)
        return;

    const int maxBin = (int) smoothM.size() - 1;
    for (int x = 0; x < w; ++x)
    {
        const double f0 = freqForX (plot.getX() + (float) x - 0.5f);
        const double f1 = freqForX (plot.getX() + (float) x + 0.5f);
        const int k0 = (int) std::ceil (f0 / binHz), k1 = (int) std::floor (f1 / binHz);
        if (k1 >= k0 && k0 >= 1)
        {
            float m = -200.0f, s = -200.0f;
            for (int k = k0; k <= juce::jmin (k1, maxBin); ++k)
            {
                m = juce::jmax (m, smoothM[(size_t) k]);
                s = juce::jmax (s, smoothS[(size_t) k]);
            }
            colM[(size_t) x] = m;
            colS[(size_t) x] = s;
        }
        else
        {
            const double f = freqForX (plot.getX() + (float) x);
            colM[(size_t) x] = dbAtFreq (smoothM, f);
            colS[(size_t) x] = dbAtFreq (smoothS, f);
        }
    }
}

void WidthPanel::buildCurve (const std::vector<float>& cols, juce::Path& p, bool closed) const
{
    if (cols.empty())
        return;
    p.startNewSubPath (plot.getX(), closed ? plot.getBottom() : yForDb (cols[0]));
    for (size_t x = 0; x < cols.size(); ++x)
        p.lineTo (plot.getX() + (float) x, yForDb (cols[x]));
    if (closed)
    {
        p.lineTo (plot.getX() + (float) cols.size(), plot.getBottom());
        p.closeSubPath();
    }
}

//==============================================================================
void WidthPanel::paintStatic (juce::Graphics& g)
{
    theme::drawPanel (g, getLocalBounds().toFloat(), "STEREO WIDTH", theme::magenta);

    g.setFont (theme::label (10.0f));
    g.setColour (theme::dim);
    g.drawText ("BANDS", countCaption.toFloat(), juce::Justification::centredRight);

    g.setColour (theme::bg.withAlpha (0.65f));
    g.fillRect (plot);

    // grid
    const float bDb = bottomDb();
    g.setFont (theme::mono (11.0f));
    for (float db = 0.0f; db >= bDb; db -= (bDb < -100.0f ? 20.0f : 10.0f))
    {
        const float y = yForDb (db);
        g.setColour (theme::cyan.withAlpha (db == 0.0f ? 0.20f : 0.07f));
        g.drawHorizontalLine ((int) y, plot.getX(), plot.getRight());
        g.setColour (theme::faint);
        g.drawText (juce::String ((int) db), juce::Rectangle<float> (plot.getX() - plotLeft, y - 7.0f, plotLeft - 4.0f, 14.0f),
                    juce::Justification::centredRight);
    }
    static const double gridFreqs[] = { 20, 30, 40, 50, 60, 70, 80, 90, 100, 200, 300, 400, 500, 600, 700, 800, 900,
                                        1000, 2000, 3000, 4000, 5000, 6000, 7000, 8000, 9000, 10000, 20000 };
    for (double f : gridFreqs)
    {
        if (f > fHi)
            break;
        const float x = xForFreq (f);
        const bool major = f == 20 || f == 50 || f == 100 || f == 200 || f == 500 || f == 1000 || f == 2000
                           || f == 5000 || f == 10000 || f == 20000;
        g.setColour (theme::cyan.withAlpha (major ? 0.10f : 0.035f));
        g.drawVerticalLine ((int) x, plot.getY(), plot.getBottom());
        if (major)
        {
            g.setColour (theme::faint);
            g.drawText (shortHz (f), juce::Rectangle<float> (x - 20.0f, plot.getBottom() + 1.0f, 40.0f, 14.0f),
                        juce::Justification::centred);
        }
    }

}

void WidthPanel::paintLeaders (juce::Graphics& g)
{
    // leaders: band centre on the axis -> its knob (fixed slot), circuit-trace style
    const float y0 = (float) strip.getY() + 1.0f;
    for (int b = 0; b < shownBands; ++b)
    {
        const double centre = std::sqrt (bandLo (b) * bandHi (b));
        const float xb = juce::jlimit (plot.getX(), plot.getRight(), xForFreq (centre));
        const float xk = knobCentreX[(size_t) b];
        const auto col = theme::gradient (theme::freqToT (centre));
        juce::Path p;
        p.startNewSubPath (xb, y0);
        p.lineTo (xb, y0 + 4.0f);
        p.lineTo (xk, y0 + 11.0f);
        p.lineTo (xk, y0 + 14.0f);
        g.setColour (col.withAlpha (0.55f));
        g.strokePath (p, juce::PathStrokeType (1.0f));
        g.fillRect (xb - 1.5f, y0 - 1.0f, 3.0f, 3.0f);

        // the band's frequency range under its knob (the edges the audio uses)
        g.setFont (theme::mono (10.5f));
        g.setColour (theme::faint);
        g.drawText (shortHz (targetLo (b)) + "-" + shortHz (targetHi (b)) + " Hz",
                    juce::Rectangle<float> (xk - 50.0f, (float) strip.getBottom() - 16.0f, 100.0f, 15.0f),
                    juce::Justification::centred);
    }
}

void WidthPanel::paintCurves (juce::Graphics& g)
{
    // ---- curves: Mid = wide gradient, Side = cyan-blue ----
    if (! colM.empty())
    {
        juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (plot.toNearestInt());

        const auto grad = theme::frequencyGradient (plot.getX(), plot.getRight(), fLo, fHi, 1.0f);
        juce::Path fillM, lineM, fillS, lineS;
        buildCurve (colM, fillM, true);
        buildCurve (colM, lineM, false);
        buildCurve (colS, fillS, true);
        buildCurve (colS, lineS, false);

        g.setGradientFill (theme::withAlpha (grad, 0.42f));
        g.fillPath (fillM);
        {
            juce::Graphics::ScopedSaveState s (g);
            g.reduceClipRegion (fillM);
            g.setGradientFill (juce::ColourGradient (theme::bg.withAlpha (0.0f), 0.0f, plot.getY() + plot.getHeight() * 0.15f,
                                                     theme::bg.withAlpha (0.55f), 0.0f, plot.getBottom(), false));
            g.fillRect (plot);
        }
        g.setColour (theme::side.withAlpha (0.16f));
        g.fillPath (fillS);

        theme::glowStroke (g, lineM, grad, 1.7f);
        theme::glowStroke (g, lineS, theme::side, 1.4f);
    }

    theme::scanlines (g, plot, 0.14f);
}

void WidthPanel::paint (juce::Graphics& g)
{
    background.draw (g, getLocalBounds(), [this] (juce::Graphics& bg) { paintStatic (bg); });

    const int nb = shownBands;
    if (nb < 1 || plot.isEmpty())
        return;
    if (! xo.hasStarted())
        stepCrossovers();
    paintLeaders (g);

    // ---- band regions tinted by their width setting ----
    const int hoverBand = mouseInside && dragging < 0 && plot.contains (mousePos) ? bandAt (mousePos.x) : -1;
    for (int b = 0; b < nb; ++b)
    {
        const float x0 = juce::jmax (plot.getX(), xForFreq (bandLo (b)));
        const float x1 = juce::jmin (plot.getRight(), xForFreq (bandHi (b)));
        const auto region = juce::Rectangle<float> (x0, plot.getY(), x1 - x0, plot.getHeight());
        const float w = (float) knobs[(size_t) b].getValue() * 0.01f;
        if (w < 0.995f)
            g.setColour (theme::cyan.withAlpha (0.10f * (1.0f - w)));
        else if (w > 1.005f)
            g.setColour (theme::magenta.withAlpha (0.10f * (w - 1.0f)));
        else
            g.setColour (juce::Colours::transparentBlack);
        g.fillRect (region);
        if (b == hoverBand)
        {
            g.setColour (theme::text.withAlpha (0.035f));
            g.fillRect (region);
        }
    }

    // ---- curves: a cached layer, redrawn when new analysis data arrives ----
    curveLayer.draw (g, plot.toNearestInt(), [this] (juce::Graphics& lg) { paintCurves (lg); });

    // ---- solo / mute: the bands you don't hear are shaded, soloed ones lit ----
    {
        bool anySolo = false;
        for (int b = 0; b < nb; ++b)
            anySolo = anySolo || soloButtons[(size_t) b].getToggleState();
        for (int b = 0; b < nb; ++b)
        {
            const bool solo = soloButtons[(size_t) b].getToggleState();
            const bool silent = anySolo ? ! solo : muteButtons[(size_t) b].getToggleState();
            if (! silent && ! solo)
                continue;
            const float x0 = juce::jmax (plot.getX(), xForFreq (bandLo (b)));
            const float x1 = juce::jmin (plot.getRight(), xForFreq (bandHi (b)));
            const auto band = juce::Rectangle<float> (x0, plot.getY(), juce::jmax (0.0f, x1 - x0), plot.getHeight());
            g.setColour (silent ? theme::bg.withAlpha (0.62f) : theme::yellow.withAlpha (0.07f));
            g.fillRect (band);
            if (band.getWidth() > 44.0f)
            {
                g.setFont (theme::label (10.5f));
                g.setColour (silent ? theme::bad.withAlpha (0.8f) : theme::yellow);
                g.drawText (silent ? "MUTED" : "SOLO", band.withTrimmedTop (band.getHeight() * 0.5f - 8.0f).withHeight (16.0f),
                            juce::Justification::centred, false);
            }
        }
    }

    // ---- band headers: name + measured correlation ----
    std::array<juce::String, maxBands> names;
    for (int b = 0; b < nb; ++b)
        names[(size_t) b] = nb > 1 ? SpectrumView::bandName (bandLo (b), bandHi (b)) : juce::String ("FULL RANGE");
    for (int b = 0; b < nb; ++b) // two neighbours with the same name: show their ranges instead
        if ((b > 0 && names[(size_t) b] == SpectrumView::bandName (bandLo (b - 1), bandHi (b - 1)))
            || (b < nb - 1 && names[(size_t) b] == SpectrumView::bandName (bandLo (b + 1), bandHi (b + 1))))
            names[(size_t) b] = shortHz (bandLo (b)) + "-" + shortHz (bandHi (b));

    for (int b = 0; b < nb; ++b)
    {
        const float x0 = juce::jmax (plot.getX(), xForFreq (bandLo (b)));
        const float x1 = juce::jmin (plot.getRight(), xForFreq (bandHi (b)));
        const float bw = x1 - x0;
        if (bw < 26.0f)
            continue;

        const double m = bandMid[(size_t) b], s = bandSide[(size_t) b];
        const bool valid = m + s > 1.0e-11;
        const float corr = valid ? (float) ((m - s) / (m + s)) : 1.0f;
        const auto cc = ! valid ? theme::faint : corr < 0.0f ? theme::bad : corr < 0.3f ? theme::yellow : theme::good;

        g.setFont (theme::label (9.5f));
        g.setColour (theme::dim);
        g.drawText (names[(size_t) b], juce::Rectangle<float> (x0, plot.getY() + 3.0f, bw, 12.0f), juce::Justification::centred, true);

        // two-sided mini bar, -1 .. +1, with the value when there is room
        auto bar = juce::Rectangle<float> (x0 + 6.0f, plot.getY() + 18.0f, bw - 12.0f, 4.0f);
        if (bw >= 96.0f)
        {
            g.setFont (theme::mono (10.5f));
            g.setColour (cc);
            const auto valueArea = bar.removeFromRight (34.0f).withHeight (12.0f).translated (0.0f, -4.0f);
            g.drawText (valid ? ((corr >= 0.0f ? "+" : "") + juce::String (corr, 2)) : juce::String ("-"), valueArea,
                        juce::Justification::centredRight);
            bar.removeFromRight (4.0f);
        }
        g.setColour (theme::edge);
        g.fillRect (bar);
        if (valid)
        {
            const float cx = bar.getCentreX();
            const float xv = cx + corr * bar.getWidth() * 0.5f;
            g.setColour (cc);
            g.fillRect (juce::Rectangle<float> (juce::jmin (cx, xv), bar.getY(), std::abs (xv - cx), bar.getHeight()));
        }
        g.setColour (theme::text.withAlpha (0.5f));
        g.fillRect (bar.getCentreX() - 0.5f, bar.getY() - 2.0f, 1.0f, bar.getHeight() + 4.0f);
    }

    // ---- legend, on a box of its own (the curves run through that corner; a crossover stays on top) ----
    {
        const auto font = theme::label (9.5f);
        const auto lg = juce::Rectangle<float> (plot.getX() + 8.0f, plot.getBottom() - 20.0f, 86.0f + theme::textWidth (font, "SIDE"), 14.0f);
        g.setColour (theme::bg.withAlpha (0.8f));
        g.fillRect (lg.expanded (4.0f, 2.0f));
        g.setGradientFill (theme::frequencyGradient (lg.getX(), lg.getX() + 18.0f, 20.0, 20000.0, 1.0f));
        g.fillRect (lg.getX(), lg.getCentreY() - 1.0f, 18.0f, 2.0f);
        g.setFont (font);
        g.setColour (theme::text);
        g.drawText ("MID", lg.withTrimmedLeft (24.0f), juce::Justification::centredLeft, false);
        g.setColour (theme::side);
        g.fillRect (lg.getX() + 60.0f, lg.getCentreY() - 1.0f, 18.0f, 2.0f);
        g.drawText ("SIDE", lg.withTrimmedLeft (84.0f), juce::Justification::centredLeft, false);
    }

    // ---- crossovers ----
    for (int k = 0; k < nb - 1; ++k)
    {
        const float x = xForFreq (xo.shownHz (k));
        const bool active = dragging == k || (mouseInside && dragging < 0 && crossoverNear (mousePos.x) == k);
        theme::crossoverLine (g, x, plot.getY() + 26.0f, plot.getBottom(), active ? theme::yellow : theme::magenta, active);
        if (active)
            theme::tag (g, juce::Rectangle<float> (x + 6.0f, plot.getBottom() - 34.0f, 78.0f, 16.0f),
                        theme::formatHz (xo.targetHz (k)), theme::yellow, true);
    }

    // ---- hover readout ----
    if (hoverBand >= 0)
    {
        const double f = freqForX (mousePos.x);
        const juce::String txt = theme::formatHz (f) + "   M " + theme::formatDb (dbAtFreq (smoothM, f), 1)
                                 + "   S " + theme::formatDb (dbAtFreq (smoothS, f), 1) + " dB   W "
                                 + widthText (knobs[(size_t) hoverBand].getValue());
        auto box = juce::Rectangle<float> (mousePos.x + 12.0f, mousePos.y - 24.0f, 270.0f, 20.0f);
        if (box.getRight() > plot.getRight())
            box.setX (mousePos.x - 282.0f);
        const auto shape = theme::chamfer (box, 5.0f);
        g.setColour (theme::bg.withAlpha (0.92f));
        g.fillPath (shape);
        g.setColour (theme::magenta.withAlpha (0.8f));
        g.strokePath (shape, juce::PathStrokeType (1.0f));
        g.setColour (theme::text);
        g.setFont (theme::mono (12.0f));
        g.drawText (txt, box.reduced (8.0f, 0.0f), juce::Justification::centredLeft);
    }
}

//==============================================================================
int WidthPanel::crossoverNear (float x) const
{
    int best = -1;
    float bestDist = 7.0f;
    for (int k = 0; k < shownBands - 1; ++k)
    {
        const float d = std::abs (xForFreq (xo.shownHz (k)) - x);
        if (d < bestDist)
        {
            bestDist = d;
            best = k;
        }
    }
    return best;
}

int WidthPanel::bandAt (float x) const
{
    const double f = freqForX (x);
    for (int b = 0; b < shownBands; ++b)
        if (f < bandHi (b))
            return b;
    return shownBands - 1;
}

void WidthPanel::setCrossover (int k, double hz)
{
    const double lo = k > 0 ? xo.targetHz (k - 1) * 1.13 : 20.0;
    const double hi = k < shownBands - 2 ? xo.targetHz (k + 1) / 1.13 : 20000.0;
    hz = juce::jlimit (lo, juce::jmax (lo, hi), hz);
    if (auto* param = proc.apvts.getParameter (ParamIDs::widthXover (k)))
        param->setValueNotifyingHost (param->convertTo0to1 ((float) hz));
    stepCrossovers(); // drawn exactly where the parameter now is; the knobs stay put
    overlayDirty = true;
}

void WidthPanel::mouseMove (const juce::MouseEvent& e)
{
    mouseInside = true;
    mousePos = e.position;
    overlayDirty = true;
    setMouseCursor (plot.contains (e.position) && crossoverNear (e.position.x) >= 0 ? juce::MouseCursor::LeftRightResizeCursor
                                                                                     : juce::MouseCursor::CrosshairCursor);
}

void WidthPanel::mouseExit (const juce::MouseEvent&)
{
    mouseInside = false;
    overlayDirty = true;
}

void WidthPanel::mouseDown (const juce::MouseEvent& e)
{
    dragging = plot.contains (e.position) ? crossoverNear (e.position.x) : -1;
    xo.setHeld (dragging);
    overlayDirty = true;
    if (dragging >= 0)
        if (auto* param = proc.apvts.getParameter (ParamIDs::widthXover (dragging)))
            param->beginChangeGesture();
}

void WidthPanel::mouseDrag (const juce::MouseEvent& e)
{
    mousePos = e.position;
    if (dragging >= 0)
        setCrossover (dragging, freqForX (e.position.x));
}

void WidthPanel::mouseUp (const juce::MouseEvent&)
{
    if (dragging >= 0)
        if (auto* param = proc.apvts.getParameter (ParamIDs::widthXover (dragging)))
            param->endChangeGesture();
    dragging = -1;
    xo.setHeld (-1);
    overlayDirty = true;
    updateKnobColours();
}

juce::Point<float> WidthPanel::crossoverPointForTesting (int k) const
{
    return { xForFreq (xo.shownHz (k)), plot.getCentreY() };
}
