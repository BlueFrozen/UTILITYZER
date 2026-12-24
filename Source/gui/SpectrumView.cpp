#include "SpectrumView.h"

SpectrumView::SpectrumView (AnalysisHub& h, AudioColorProcessor& p) : hub (h), proc (p)
{
    setOpaque (true);
    setMouseCursor (juce::MouseCursor::CrosshairCursor);
    vblank = juce::VBlankAttachment (this, [this] { onVBlank(); });
}

int SpectrumView::numBands() const
{
    return juce::jlimit (1, ml::BandSplitter::maxBands, (int) proc.apvts.getRawParameterValue (ParamIDs::numBands)->load());
}

bool SpectrumView::stepCrossovers()
{
    const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
    const double dt = lastStep > 0.0 ? now - lastStep : 0.0;
    lastStep = now;
    float req[CrossoverAnimator::maxXo];
    for (int k = 0; k < CrossoverAnimator::maxXo; ++k)
        req[k] = proc.apvts.getRawParameterValue (ParamIDs::xover (k))->load();
    const double fs = hub.getSampleRate() > 0.0 ? hub.getSampleRate() : 48000.0;
    xo.setTargets (ml::BandSplitter::orderedCrossovers (req, fs), numBands() - 1);
    xo.setHeld (dragging);
    return xo.step (dt);
}

void SpectrumView::onVBlank()
{
    lastVBlank = juce::Time::getMillisecondCounterHiRes() * 0.001;
    if (! isShowing())
        return;
    // once per display frame: lines that glide, the dragged line and the hover readout are
    // redrawn over the cached curves - cheap, so it can keep pace with any refresh rate
    if (stepCrossovers() || overlayDirty)
    {
        overlayDirty = false;
        repaint();
    }
}

juce::String SpectrumView::bandName (double lo, double hi)
{
    const double c = std::sqrt (lo * hi);
    if (c < 60.0)   return "SUB";
    if (c < 250.0)  return "BASS";
    if (c < 800.0)  return "LOW MID";
    if (c < 2500.0) return "MID";
    if (c < 6000.0) return "PRESENCE";
    return "AIR";
}

juce::Rectangle<float> SpectrumView::plotArea() const
{
    return getLocalBounds().toFloat().withTrimmedLeft (34.0f).withTrimmedBottom (17.0f).withTrimmedTop (18.0f).withTrimmedRight (8.0f);
}

float SpectrumView::bottomDb() const
{
    return topDb() - (float) (int) proc.uiState.getProperty (ui::rangeDb, 90);
}

float SpectrumView::xForFreq (double f) const
{
    const auto r = plotArea();
    return r.getX() + r.getWidth() * (float) (std::log (f / fLo) / std::log (fHi / fLo));
}

double SpectrumView::freqForX (float x) const
{
    const auto r = plotArea();
    return fLo * std::pow (fHi / fLo, (double) ((x - r.getX()) / r.getWidth()));
}

float SpectrumView::yForDb (float db) const
{
    const auto r = plotArea();
    const float t = (db - bottomDb()) / (topDb() - bottomDb());
    return r.getBottom() - juce::jlimit (-0.02f, 1.02f, t) * r.getHeight();
}

void SpectrumView::refresh (double dt)
{
    // no display frames (no window yet, or headless): animate from the timer instead
    if (juce::Time::getMillisecondCounterHiRes() * 0.001 - lastVBlank > 0.1)
        stepCrossovers();
    const int range = (int) proc.uiState.getProperty (ui::rangeDb, 90);
    if (range != staticRange)
    {
        staticRange = range;
        background.invalidate();
    }

    const int order = (int) proc.uiState.getProperty (ui::fftOrder, 13);
    if (order != fft.getOrder())
    {
        fft.setOrder (order);
        const auto nb = (size_t) fft.getNumBins();
        input.assign ((size_t) fft.getSize(), 0.0f);
        powA.assign (nb, 0.0f);
        powB.assign (nb, 0.0f);
        smoothA.assign (nb, -200.0f);
        smoothB.assign (nb, -200.0f);
        peak.assign (nb, -200.0f);
    }

    const double fs = hub.getSampleRate();
    if (fs <= 0.0)
        return;

    fHi = juce::jmin (22000.0, 0.5 * fs);
    binHz = fs / fft.getSize();
    if (std::abs (fHi - staticHi) > 0.5)
    {
        staticHi = fHi;
        background.invalidate();
    }

    const int n = fft.getSize();
    auto compute = [this, n] (int sig, std::vector<float>& out)
    {
        hub.copyLatest (sig, input.data(), n);
        fft.power (input.data(), out.data());
    };

    const int mode = (int) proc.uiState.getProperty (ui::viewMode, 0);
    hasSecondary = false;
    switch (mode)
    {
        case ui::viewLeft:  compute (AnalysisHub::sigL, powA); break;
        case ui::viewRight: compute (AnalysisHub::sigR, powA); break;
        case ui::viewMid:   compute (AnalysisHub::sigM, powA); break;
        case ui::viewSide:  compute (AnalysisHub::sigS, powA); break;
        case ui::viewMidSide:
            compute (AnalysisHub::sigM, powA);
            compute (AnalysisHub::sigS, powB);
            hasSecondary = true;
            break;
        default:
            compute (AnalysisHub::sigL, powA);
            compute (AnalysisHub::sigR, powB);
            for (size_t k = 0; k < powA.size(); ++k)
                powA[k] = 0.5f * (powA[k] + powB[k]);
            break;
    }

    const float tilt = ui::tiltForId ((int) proc.uiState.getProperty (ui::tilt, 3));
    const double releaseMs = juce::jlimit (20.0, 5000.0, (double) proc.uiState.getProperty (ui::response, 350.0));
    const float cAttack = (float) (1.0 - std::exp (-dt / 0.012));
    const float cRelease = (float) (1.0 - std::exp (-dt / (releaseMs * 0.001)));
    const float peakFall = (float) (12.0 * dt);

    for (size_t k = 1; k < powA.size(); ++k)
    {
        const float tiltDb = tilt * (float) std::log2 ((double) k * binHz / 1000.0);
        const float a = 10.0f * std::log10 (powA[k] + 1.0e-20f) + tiltDb;
        smoothA[k] += (a > smoothA[k] ? cAttack : cRelease) * (a - smoothA[k]);

        if (hasSecondary)
        {
            const float b = 10.0f * std::log10 (powB[k] + 1.0e-20f) + tiltDb;
            smoothB[k] += (b > smoothB[k] ? cAttack : cRelease) * (b - smoothB[k]);
        }

        peak[k] = smoothA[k] > peak[k] ? smoothA[k] : peak[k] - peakFall;
    }

    computeColumns();
    curveLayer.invalidate();
    repaint();
}

float SpectrumView::dbAtFreq (const std::vector<float>& bins, double f) const
{
    if (bins.size() < 3)
        return -200.0f;
    const double k = f / binHz;
    const int k0 = juce::jlimit (1, (int) bins.size() - 2, (int) k);
    const float t = (float) juce::jlimit (0.0, 1.0, k - k0);
    return bins[(size_t) k0] + t * (bins[(size_t) k0 + 1] - bins[(size_t) k0]);
}

void SpectrumView::computeColumns()
{
    const auto r = plotArea();
    const int w = juce::jmax (1, (int) r.getWidth());
    colA.assign ((size_t) w, -200.0f);
    colB.assign ((size_t) w, -200.0f);
    colPeak.assign ((size_t) w, -200.0f);

    if (smoothA.size() < 3)
        return;

    const int maxBin = (int) smoothA.size() - 1;
    for (int x = 0; x < w; ++x)
    {
        const double f0 = freqForX (r.getX() + (float) x - 0.5f);
        const double f1 = freqForX (r.getX() + (float) x + 0.5f);
        const int k0 = (int) std::ceil (f0 / binHz), k1 = (int) std::floor (f1 / binHz);

        if (k1 >= k0 && k0 >= 1) // several bins per pixel: keep the maximum
        {
            float a = -200.0f, b = -200.0f, p = -200.0f;
            for (int k = k0; k <= juce::jmin (k1, maxBin); ++k)
            {
                a = juce::jmax (a, smoothA[(size_t) k]);
                b = juce::jmax (b, smoothB[(size_t) k]);
                p = juce::jmax (p, peak[(size_t) k]);
            }
            colA[(size_t) x] = a; colB[(size_t) x] = b; colPeak[(size_t) x] = p;
        }
        else // fewer bins than pixels: interpolate
        {
            const double f = freqForX (r.getX() + (float) x);
            colA[(size_t) x] = dbAtFreq (smoothA, f);
            colB[(size_t) x] = dbAtFreq (smoothB, f);
            colPeak[(size_t) x] = dbAtFreq (peak, f);
        }
    }
}

void SpectrumView::buildCurve (const std::vector<float>& cols, juce::Path& p, bool closed) const
{
    const auto r = plotArea();
    if (cols.empty())
        return;

    p.startNewSubPath (r.getX(), closed ? r.getBottom() : yForDb (cols[0]));
    for (size_t x = 0; x < cols.size(); ++x)
        p.lineTo (r.getX() + (float) x, yForDb (cols[x]));
    if (closed)
    {
        p.lineTo (r.getX() + (float) cols.size(), r.getBottom());
        p.closeSubPath();
    }
}

float SpectrumView::crossoverHz (int k) const
{
    return (float) xo.shownHz (k);
}

int SpectrumView::crossoverNear (float x) const
{
    const int nb = numBands();
    int best = -1;
    float bestDist = 7.0f;
    for (int k = 0; k < nb - 1; ++k)
    {
        const float d = std::abs (xForFreq (crossoverHz (k)) - x);
        if (d < bestDist) { bestDist = d; best = k; }
    }
    return best;
}

void SpectrumView::setCrossover (int k, double hz)
{
    const int nb = numBands();
    const double lo = k > 0 ? xo.targetHz (k - 1) * 1.13 : 20.0;
    const double hi = k < nb - 2 ? xo.targetHz (k + 1) / 1.13 : 20000.0;
    hz = juce::jlimit (lo, juce::jmax (lo, hi), hz);

    if (auto* param = proc.apvts.getParameter (ParamIDs::xover (k)))
        param->setValueNotifyingHost (param->convertTo0to1 ((float) hz));
    stepCrossovers(); // the dragged line is drawn exactly where the parameter now is
    overlayDirty = true;
}

void SpectrumView::paintStatic (juce::Graphics& g)
{
    theme::drawPanel (g, getLocalBounds().toFloat());

    const auto r = plotArea();
    const float bDb = bottomDb();
    g.setColour (theme::bg.withAlpha (0.65f));
    g.fillRect (r);

    // ---- grid ----
    g.setFont (theme::mono (11.0f));
    for (float db = 0.0f; db >= bDb; db -= (bDb < -100.0f ? 20.0f : 10.0f))
    {
        const float y = yForDb (db);
        g.setColour (theme::cyan.withAlpha (db == 0.0f ? 0.22f : 0.07f));
        g.drawHorizontalLine ((int) y, r.getX(), r.getRight());
        g.setColour (theme::faint);
        g.drawText (juce::String ((int) db), juce::Rectangle<float> (2.0f, y - 7.0f, 28.0f, 14.0f), juce::Justification::centredRight);
    }

    static const double gridFreqs[] = { 20, 30, 40, 50, 60, 70, 80, 90, 100, 200, 300, 400, 500, 600, 700, 800, 900,
                                        1000, 2000, 3000, 4000, 5000, 6000, 7000, 8000, 9000, 10000, 20000 };
    for (double f : gridFreqs)
    {
        if (f > fHi) break;
        const float x = xForFreq (f);
        const bool major = f == 20 || f == 50 || f == 100 || f == 200 || f == 500 || f == 1000 || f == 2000
                           || f == 5000 || f == 10000 || f == 20000;
        g.setColour (theme::cyan.withAlpha (major ? 0.11f : 0.04f));
        g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
        if (major)
        {
            g.setColour (theme::faint);
            const juce::String label = f >= 1000.0 ? juce::String ((int) (f / 1000.0)) + "k" : juce::String ((int) f);
            g.drawText (label, juce::Rectangle<float> (x - 20.0f, r.getBottom() + 1.0f, 40.0f, 14.0f), juce::Justification::centred);
        }
    }
}

void SpectrumView::paint (juce::Graphics& g)
{
    if (! xo.hasStarted())
        stepCrossovers();
    background.draw (g, getLocalBounds(), [this] (juce::Graphics& bg) { paintStatic (bg); });
    const auto r = plotArea();

    // ---- band regions (solo / mute): they follow the crossovers frame by frame ----
    const int nb = numBands();
    bool anySolo = false;
    std::array<bool, 6> solo {}, mute {};
    for (int b = 0; b < nb; ++b)
    {
        solo[(size_t) b] = proc.apvts.getRawParameterValue (ParamIDs::solo (b))->load() > 0.5f;
        mute[(size_t) b] = proc.apvts.getRawParameterValue (ParamIDs::mute (b))->load() > 0.5f;
        anySolo = anySolo || solo[(size_t) b];
    }

    for (int b = 0; b < nb; ++b)
    {
        const double lo = b == 0 ? fLo : crossoverHz (b - 1);
        const double hi = b == nb - 1 ? fHi : crossoverHz (b);
        const float x0 = juce::jmax (r.getX(), xForFreq (lo));
        const float x1 = juce::jmin (r.getRight(), xForFreq (hi));
        const auto region = juce::Rectangle<float> (x0, r.getY(), x1 - x0, r.getHeight());
        const bool silenced = anySolo ? ! solo[(size_t) b] : mute[(size_t) b];

        if (silenced)
        {
            juce::Graphics::ScopedSaveState s (g);
            g.reduceClipRegion (region.toNearestInt());
            g.setColour (juce::Colours::black.withAlpha (0.5f));
            g.fillRect (region);
            g.setColour (theme::faint.withAlpha (0.35f));
            for (float x = region.getX() - region.getHeight(); x < region.getRight(); x += 9.0f)
                g.drawLine (x, region.getBottom(), x + region.getHeight(), region.getY(), 1.0f);
        }
        else if (solo[(size_t) b])
        {
            g.setColour (theme::yellow.withAlpha (0.05f));
            g.fillRect (region);
        }

        if (nb > 1)
        {
            g.setFont (theme::label (10.0f));
            g.setColour (silenced ? theme::faint : (solo[(size_t) b] ? theme::yellow : theme::dim));
            g.drawText (bandName (lo, hi) + (mute[(size_t) b] ? "  [M]" : solo[(size_t) b] ? "  [S]" : ""),
                        juce::Rectangle<float> (x0, 2.0f, x1 - x0, 15.0f), juce::Justification::centred, true);
        }
    }

    // ---- curves: a cached layer, redrawn when new analysis data arrives ----
    curveLayer.draw (g, r.toNearestInt(), [this] (juce::Graphics& lg) { paintCurves (lg); });

    // ---- crossovers ----
    for (int k = 0; k < nb - 1; ++k)
    {
        const float x = xForFreq (crossoverHz (k));
        const bool active = dragging == k || (mouseInside && crossoverNear (mousePos.x) == k);
        theme::crossoverLine (g, x, r.getY(), r.getBottom(), active ? theme::yellow : theme::cyan.withAlpha (0.8f), active);
        if (active)
            theme::tag (g, juce::Rectangle<float> (x + 6.0f, r.getBottom() - 34.0f, 78.0f, 16.0f), theme::formatHz (crossoverHz (k)),
                        theme::yellow, true);
    }

    // ---- mode legend / preview tag ----
    {
        static const char* modeNames[] = { "STEREO", "LEFT", "RIGHT", "MID", "SIDE", "MID + SIDE" };
        const int mode = juce::jlimit (0, 5, (int) proc.uiState.getProperty (ui::viewMode, 0));
        theme::tag (g, juce::Rectangle<float> (r.getX() + 6.0f, r.getY() + 6.0f, mode == 5 ? 92.0f : 66.0f, 16.0f),
                    modeNames[mode], theme::cyan, false);
        if (hasSecondary)
        {
            const auto font = theme::label (9.5f);
            const juce::String legend ("BLUE = SIDE");
            const auto box = juce::Rectangle<float> (r.getX() + 100.0f, r.getY() + 6.0f, theme::textWidth (font, legend) + 10.0f, 16.0f);
            g.setColour (theme::bg.withAlpha (0.9f)); // (a crossover line can run behind it)
            g.fillRect (box);
            g.setFont (font);
            g.setColour (theme::side);
            g.drawText (legend, box.withTrimmedLeft (5.0f), juce::Justification::centredLeft, false);
        }

        if (proc.isPreviewActive())
        {
            juce::String txt = "PREVIEW";
            if (proc.apvts.getRawParameterValue (ParamIDs::srcOn)->load() > 0.5f)
                txt << "  " << ml::PreviewRates::format (proc.apvts.getRawParameterValue (ParamIDs::srcRate)->load()).toUpperCase();
            if (proc.apvts.getRawParameterValue (ParamIDs::bitsOn)->load() > 0.5f)
                txt << "  " << ml::PreviewBits::format (proc.apvts.getRawParameterValue (ParamIDs::bitDepth)->load()).toUpperCase();
            const float w = 34.0f + 7.0f * (float) txt.length();
            theme::tag (g, juce::Rectangle<float> (r.getRight() - w - 6.0f, r.getY() + 6.0f, w, 16.0f), txt, theme::yellow, true);
        }
    }

    // ---- hover readout ----
    if (mouseInside && dragging < 0 && r.contains (mousePos))
    {
        const double f = freqForX (mousePos.x);
        int cents = 0;
        const auto note = theme::noteName (f, &cents);
        const float db = dbAtFreq (smoothA, f);
        g.setColour (theme::cyan.withAlpha (0.35f));
        g.drawVerticalLine ((int) mousePos.x, r.getY(), r.getBottom());

        const juce::String txt = theme::formatHz (f) + "   " + note + (cents >= 0 ? " +" : " ") + juce::String (cents) + "c   "
                                 + theme::formatDb (db, 1, "dB");
        auto box = juce::Rectangle<float> (mousePos.x + 12.0f, mousePos.y - 24.0f, 212.0f, 20.0f);
        if (box.getRight() > r.getRight()) box.setX (mousePos.x - 224.0f);
        const auto shape = theme::chamfer (box, 5.0f);
        g.setColour (theme::bg.withAlpha (0.92f));
        g.fillPath (shape);
        g.setColour (theme::cyan.withAlpha (0.8f));
        g.strokePath (shape, juce::PathStrokeType (1.0f));
        g.setColour (theme::text);
        g.setFont (theme::mono (12.5f));
        g.drawText (txt, box.reduced (8.0f, 0.0f), juce::Justification::centredLeft);
    }
}

void SpectrumView::paintCurves (juce::Graphics& g)
{
    const auto r = plotArea();
    // ---- curves: wide gradient fill + neon line ----
    if (! colA.empty())
    {
        g.saveState();
        g.reduceClipRegion (r.toNearestInt());

        juce::Path fill, line;
        buildCurve (colA, fill, true);
        buildCurve (colA, line, false);
        const auto grad = theme::frequencyGradient (r.getX(), r.getRight(), fLo, fHi, 1.0f);

        g.setGradientFill (theme::withAlpha (grad, 0.62f));
        g.fillPath (fill);
        {
            // gentle fade towards the floor: the colour stays visible all the way down
            juce::Graphics::ScopedSaveState s (g);
            g.reduceClipRegion (fill);
            g.setGradientFill (juce::ColourGradient (theme::bg.withAlpha (0.0f), 0.0f, r.getY() + r.getHeight() * 0.15f,
                                                     theme::bg.withAlpha (0.55f), 0.0f, r.getBottom(), false));
            g.fillRect (r);
        }

        if ((bool) proc.uiState.getProperty (ui::peakHold, true))
        {
            juce::Path pk;
            buildCurve (colPeak, pk, false);
            g.setGradientFill (theme::withAlpha (grad, 0.5f));
            g.strokePath (pk, juce::PathStrokeType (1.0f));
        }

        theme::glowStroke (g, line, grad, 1.8f);

        if (hasSecondary)
        {
            juce::Path side;
            buildCurve (colB, side, false);
            theme::glowStroke (g, side, theme::side, 1.3f);
        }

        g.restoreState();
    }

    theme::scanlines (g, r, 0.16f);
}

void SpectrumView::mouseMove (const juce::MouseEvent& e)
{
    mouseInside = true;
    mousePos = e.position;
    overlayDirty = true;
    setMouseCursor (crossoverNear (e.position.x) >= 0 ? juce::MouseCursor::LeftRightResizeCursor
                                                      : juce::MouseCursor::CrosshairCursor);
}

void SpectrumView::mouseExit (const juce::MouseEvent&)
{
    mouseInside = false;
    overlayDirty = true;
}

void SpectrumView::mouseDown (const juce::MouseEvent& e)
{
    dragging = crossoverNear (e.position.x);
    xo.setHeld (dragging);
    overlayDirty = true;
    if (dragging >= 0)
        if (auto* param = proc.apvts.getParameter (ParamIDs::xover (dragging)))
            param->beginChangeGesture();
}

void SpectrumView::mouseDrag (const juce::MouseEvent& e)
{
    mousePos = e.position;
    if (dragging >= 0)
        setCrossover (dragging, freqForX (e.position.x));
}

void SpectrumView::mouseUp (const juce::MouseEvent&)
{
    if (dragging >= 0)
        if (auto* param = proc.apvts.getParameter (ParamIDs::xover (dragging)))
            param->endChangeGesture();
    dragging = -1;
    xo.setHeld (-1);
    overlayDirty = true;
}

void SpectrumView::mouseDoubleClick (const juce::MouseEvent&)
{
    // reset peak hold
    std::fill (peak.begin(), peak.end(), -200.0f);
}

juce::Point<float> SpectrumView::crossoverPointForTesting (int k) const
{
    return { xForFreq (crossoverHz (k)), plotArea().getCentreY() };
}
