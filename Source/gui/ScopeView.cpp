#include "ScopeView.h"

namespace
{
// windowed-sinc (Lanczos, 8 lobes) for drawing the band-limited curve between samples
constexpr int kernelHalf = 8, kernelRes = 256;

const std::vector<float>& kernelTable()
{
    static const std::vector<float> table = []
    {
        std::vector<float> t ((size_t) (kernelHalf * kernelRes + 2), 0.0f);
        auto sinc = [] (double a) { return std::abs (a) < 1.0e-9 ? 1.0 : std::sin (juce::MathConstants<double>::pi * a) / (juce::MathConstants<double>::pi * a); };
        for (size_t i = 0; i < t.size(); ++i)
        {
            const double x = (double) i / kernelRes;
            t[i] = x >= kernelHalf ? 0.0f : (float) (sinc (x) * sinc (x / kernelHalf));
        }
        return t;
    }();
    return table;
}

inline float kernelAt (double x) noexcept
{
    const auto& t = kernelTable();
    const double p = std::abs (x) * kernelRes;
    const auto i = (size_t) p;
    if (i + 1 >= t.size())
        return 0.0f;
    const float f = (float) (p - (double) i);
    return t[i] + f * (t[i + 1] - t[i]);
}

double nowSeconds() { return juce::Time::getMillisecondCounterHiRes() * 0.001; }
} // namespace

ScopeView::ScopeView (AnalysisHub& h, AudioColorProcessor& p) : hub (h), proc (p)
{
    setOpaque (true);
}

ScopeView::~ScopeView()
{
    stopTimer();
}

void ScopeView::setRunning (bool shouldRun)
{
    running = shouldRun;
    if (! running)
    {
        stopTimer();
        timerMs = 0;
    }
    else
    {
        timerCallback();
    }
}

void ScopeView::timerCallback()
{
    if (! running)
        return;

    // poll at about twice the snapshot rate so the cadence stays even (1 ms timer resolution)
    const double hz = juce::jlimit (1.0, maxRefreshHz, (double) proc.uiState.getProperty (ui::scopeRefreshHz, 240.0));
    const int ms = juce::jlimit (1, 16, (int) std::floor (500.0 / hz));
    if (ms != timerMs)
    {
        timerMs = ms;
        startTimer (ms);
    }
    if (isShowing())
        refresh (nowSeconds());
}

void ScopeView::refresh (double now)
{
    // settings the picture shows without a new snapshot (zoom, the FROZEN tag, the status line): a
    // change redraws at once, a frozen scope included
    const bool frozen = (bool) proc.uiState.getProperty (ui::scopeFreeze, false);
    const std::array<double, 4> shown { (double) proc.uiState.getProperty (ui::scopeZoom, 1.0), frozen ? 1.0 : 0.0,
                                        (double) proc.uiState.getProperty (ui::scopeRefreshHz, 240.0),
                                        (bool) proc.uiState.getProperty (ui::scopeTrigger, true) ? 1.0 : 0.0 };
    if (shown != shownSettings)
    {
        shownSettings = shown;
        repaint();
    }
    if (frozen)
        return;

    const double hz = juce::jlimit (1.0, maxRefreshHz, (double) proc.uiState.getProperty (ui::scopeRefreshHz, 240.0));
    if (lastSnap > now + 1.0)
        lastSnap = -1.0; // a different clock (offline rendering): start over
    if (lastSnap >= 0.0 && now - lastSnap < 1.0 / hz - 0.0004)
        return;

    // keep the cadence steady instead of drifting with the timer
    lastSnap = (lastSnap >= 0.0 && now - lastSnap < 2.0 / hz) ? lastSnap + 1.0 / hz : now;
    if (lastSnap > now)
        lastSnap = now;

    hub.update(); // the newest audio, not what the last UI frame saw

    // no new audio since the last snapshot (a stopped transport, or the gap between two host blocks)
    // and the same settings: the snapshot and the picture would be identical, so skip both
    const std::array<double, 5> source { (double) hub.getTotal(), hub.getSampleRate(),
                                         (double) proc.uiState.getProperty (ui::scopeWindowMs, 2000.0),
                                         (double) (int) proc.uiState.getProperty (ui::viewMode, 0),
                                         (bool) proc.uiState.getProperty (ui::scopeTrigger, true) ? 1.0 : 0.0 };
    if (source == snapshotSource && ! lanes.empty())
        return;
    snapshotSource = source;

    ++snapCount;
    if (now - rateWindowStart >= 1.0)
    {
        measuredHz = snapCount / (now - rateWindowStart);
        snapCount = 0;
        rateWindowStart = now;
    }

    takeSnapshot();
    repaint();
}

void ScopeView::takeSnapshot()
{
    const double fs = hub.getSampleRate();
    if (fs <= 0.0)
        return;
    ++snapshotsSoFar;

    constexpr int pad = kernelHalf;
    windowMs = juce::jlimit (1.0, 2000.0, (double) proc.uiState.getProperty (ui::scopeWindowMs, 2000.0));
    const int w = juce::jlimit (16, AnalysisHub::histSize / 2 - 1, (int) std::lround (windowMs * fs / 1000.0));
    const bool useTrigger = (bool) proc.uiState.getProperty (ui::scopeTrigger, true);
    const int span = useTrigger ? juce::jlimit ((int) (0.05 * fs), (int) (0.25 * fs), w) : 0;
    const int total = w + span + 2 * pad;

    int sigs[2] = { AnalysisHub::sigL, AnalysisHub::sigR };
    const char* names[2] = { "L", "R" };
    int numLanes = 2;

    switch ((int) proc.uiState.getProperty (ui::viewMode, 0))
    {
        case ui::viewLeft:    sigs[0] = AnalysisHub::sigL; names[0] = "LEFT";  numLanes = 1; break;
        case ui::viewRight:   sigs[0] = AnalysisHub::sigR; names[0] = "RIGHT"; numLanes = 1; break;
        case ui::viewMid:     sigs[0] = AnalysisHub::sigM; names[0] = "MID";   numLanes = 1; break;
        case ui::viewSide:    sigs[0] = AnalysisHub::sigS; names[0] = "SIDE";  numLanes = 1; break;
        case ui::viewMidSide: sigs[0] = AnalysisHub::sigM; sigs[1] = AnalysisHub::sigS; names[0] = "MID"; names[1] = "SIDE"; break;
        default: break;
    }

    work.resize ((size_t) total);
    workColour.resize ((size_t) total);
    lanes.resize ((size_t) numLanes);

    // ---- trigger: latest rising zero crossing of a low-passed copy of lane 0 ----
    // the window is [start, start + w); 'pad' extra samples on both sides feed the drawing interpolator
    int start = pad + span;
    triggered = false;
    hub.copyLatest (sigs[0], work.data(), total);
    if (useTrigger)
    {
        trig.resize ((size_t) total);
        const double a = 1.0 - std::exp (-2.0 * juce::MathConstants<double>::pi * 180.0 / fs);
        double s1 = 0.0, s2 = 0.0;
        for (int i = 0; i < total; ++i)
        {
            s1 += a * (work[(size_t) i] - s1);
            s2 += a * (s1 - s2);
            trig[(size_t) i] = (float) s2;
        }

        float level = 0.0f;
        for (int i = pad + span / 2; i < total - pad; ++i)
            level = juce::jmax (level, std::abs (trig[(size_t) i]));
        const float hysteresis = level * 0.05f;

        for (int i = pad + span; i > pad + 1; --i)
        {
            if (trig[(size_t) i - 1] < 0.0f && trig[(size_t) i] >= 0.0f)
            {
                // require a real swing below zero shortly before (ignores noise wiggles)
                bool armed = false;
                for (int j = i - 1; j >= juce::jmax (0, i - (int) (0.03 * fs)); --j)
                    if (trig[(size_t) j] < -hysteresis) { armed = true; break; }
                if (armed)
                {
                    start = i;
                    triggered = true;
                    break;
                }
            }
        }
    }

    for (int l = 0; l < numLanes; ++l)
    {
        auto& lane = lanes[(size_t) l];
        lane.name = names[l];
        if (l > 0)
            hub.copyLatest (sigs[l], work.data(), total);
        hub.copyLatestColour (sigs[l], workColour.data(), total);
        lane.pad = pad;
        lane.samples.assign (work.begin() + (start - pad), work.begin() + (start + w + pad));
        lane.colours.assign (workColour.begin() + (start - pad), workColour.begin() + (start + w + pad));
    }
}

float ScopeView::interpolate (const Lane& lane, double pos) noexcept
{
    const int size = (int) lane.samples.size();
    const double p = pos + lane.pad;
    const int i0 = (int) std::floor (p);
    const double frac = p - i0;
    if (frac < 1.0e-9 && i0 >= 0 && i0 < size)
        return lane.samples[(size_t) i0]; // exactly on a sample: the sample itself
    double acc = 0.0, wsum = 0.0;
    for (int k = -kernelHalf + 1; k <= kernelHalf; ++k)
    {
        const int idx = i0 + k;
        if (idx < 0 || idx >= size)
            continue;
        const double w = kernelAt (frac - k);
        acc += w * lane.samples[(size_t) idx];
        wsum += w;
    }
    return std::abs (wsum) > 1.0e-9 ? (float) (acc / wsum) : 0.0f;
}

void ScopeView::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    background.draw (g, getLocalBounds(), [&] (juce::Graphics& bgG) { theme::drawPanel (bgG, bounds); });

    const double now = nowSeconds();
    ++paintCount;
    ++paintsSoFar;
    if (now - fpsWindowStart >= 1.0)
    {
        measuredFps = paintCount / (now - fpsWindowStart);
        paintCount = 0;
        fpsWindowStart = now;
    }

    auto area = bounds.reduced (12.0f, 8.0f).withTrimmedBottom (12.0f).withTrimmedTop (16.0f);
    if (! lanes.empty())
    {
        const float laneH = area.getHeight() / (float) lanes.size();
        for (size_t i = 0; i < lanes.size(); ++i)
            paintLane (g, lanes[i],
                       area.withY (area.getY() + laneH * (float) i).withHeight (laneH - (i + 1 < lanes.size() ? 5.0f : 0.0f)),
                       i + 1 == lanes.size());
    }

    // status: window, snapshots per second (asked / measured), frames shown per second
    const double asked = (double) proc.uiState.getProperty (ui::scopeRefreshHz, 240.0);
    juce::String status;
    status << theme::num (windowMs, windowMs < 10.0 ? 1 : 0) << " MS  //  " << theme::num (asked, 0) << " HZ";
    if (running && measuredFps > 0.5)
        status << "  //  " << theme::num (measuredFps, 0) << " FPS";
    g.setFont (theme::label (10.0f));
    g.setColour (theme::dim);
    g.drawText ("OSCILLOSCOPE", bounds.reduced (18.0f, 6.0f).withHeight (14.0f), juce::Justification::centredLeft);
    g.drawText (status, bounds.reduced (16.0f, 6.0f).withHeight (14.0f).withTrimmedRight (110.0f), juce::Justification::centredRight);

    const bool frozen = (bool) proc.uiState.getProperty (ui::scopeFreeze, false);
    const bool trigOn = (bool) proc.uiState.getProperty (ui::scopeTrigger, true);
    const auto tagArea = juce::Rectangle<float> (bounds.getRight() - 112.0f, bounds.getY() + 5.0f, 96.0f, 15.0f);
    if (frozen)
        theme::tag (g, tagArea, "FROZEN", theme::cyan, true);
    else if (trigOn)
        theme::tag (g, tagArea, triggered ? "TRIG LOCK" : "FREE RUN", triggered ? theme::good : theme::warn, false);
}

void ScopeView::paintLane (juce::Graphics& g, const Lane& lane, juce::Rectangle<float> area, bool showTimeLabels) const
{
    const float midY = area.getCentreY();
    const float zoom = (float) juce::jlimit (1.0, 32.0, (double) proc.uiState.getProperty (ui::scopeZoom, 1.0));
    const float amp = area.getHeight() * 0.46f * zoom;

    theme::drawInset (g, area);

    // grid
    g.setColour (theme::cyan.withAlpha (0.06f));
    for (int i = 1; i < 10; ++i)
        g.drawVerticalLine ((int) (area.getX() + area.getWidth() * (float) i / 10.0f), area.getY(), area.getBottom());
    for (float lv : { -0.5f, 0.5f })
    {
        const float y = midY - lv * amp;
        if (y > area.getY() && y < area.getBottom())
            g.drawHorizontalLine ((int) y, area.getX(), area.getRight());
    }
    g.setColour (theme::cyan.withAlpha (0.22f));
    g.drawHorizontalLine ((int) midY, area.getX(), area.getRight());

    theme::tag (g, juce::Rectangle<float> (area.getX() + 6.0f, area.getY() + 5.0f, 12.0f + 8.0f * (float) lane.name.length(), 14.0f),
                lane.name, theme::cyan, false);

    if (showTimeLabels)
    {
        g.setFont (theme::mono (10.5f));
        g.setColour (theme::faint);
        for (int i = 0; i <= 10; i += 2)
        {
            const float x = area.getX() + area.getWidth() * (float) i / 10.0f;
            const double ms = windowMs * i / 10.0;
            const auto text = theme::num (ms, ms < 10.0 && ms > 0.0 ? 1 : 0) + (i == 10 ? " ms" : "");
            // the last one ends with the picture (centred on its edge, half of it would be cut off)
            const auto box = juce::Rectangle<float> (52.0f, 11.0f).withPosition (i == 10 ? area.getRight() - 52.0f : x - 26.0f, area.getBottom() + 1.0f);
            g.drawText (text, box, i == 10 ? juce::Justification::centredRight : juce::Justification::centred, false);
        }
    }

    const int n = (int) lane.samples.size() - 2 * lane.pad;
    if (n < 2)
        return;
    const float* s = lane.samples.data() + lane.pad;
    const uint8_t* col = lane.colours.data() + lane.pad;

    juce::Graphics::ScopedSaveState clip (g);
    g.reduceClipRegion (area.reduced (1.0f).toNearestInt());

    const float limit = 4.0f * area.getHeight();
    auto yFor = [&] (float v) { return midY - juce::jlimit (-limit, limit, v * amp); };
    const int width = juce::jmax (2, (int) area.getWidth());
    const double spp = (double) n / width;

    if (spp >= 1.0)
    {
        // more samples than pixels: per column min / max (and RMS core), drawn as smooth anti-aliased bands
        std::vector<float> top ((size_t) width), bot ((size_t) width), coreTop ((size_t) width), coreBot ((size_t) width),
            tint ((size_t) width);
        for (int x = 0; x < width; ++x)
        {
            const int i0 = (int) (x * spp);
            const int i1 = juce::jmin (n, juce::jmax (i0 + 1, (int) ((x + 1) * spp)));
            float mn = 1.0e9f, mx = -1.0e9f;
            double sq = 0.0, ct = 0.0, cw = 0.0;
            for (int i = i0; i < i1; ++i)
            {
                const float v = s[i];
                mn = juce::jmin (mn, v);
                mx = juce::jmax (mx, v);
                sq += (double) v * v;
                const double a = std::abs (v) + 1.0e-9;
                ct += a * col[i];
                cw += a;
            }
            const float rms = (float) std::sqrt (sq / (i1 - i0));
            auto setBand = [] (float& t, float& b, float yt, float yb, float minH)
            {
                if (yb - yt < minH)
                {
                    const float c = 0.5f * (yt + yb);
                    yt = c - 0.5f * minH;
                    yb = c + 0.5f * minH;
                }
                t = yt;
                b = yb;
            };
            setBand (top[(size_t) x], bot[(size_t) x], yFor (mx), yFor (mn), 1.3f);
            setBand (coreTop[(size_t) x], coreBot[(size_t) x], yFor (juce::jmin (rms, mx)), yFor (juce::jmax (-rms, mn)), 1.0f);
            tint[(size_t) x] = (float) (ct / cw / 255.0);
        }

        auto band = [&] (const std::vector<float>& a, const std::vector<float>& b)
        {
            juce::Path p;
            p.startNewSubPath (area.getX() + 0.5f, a[0]);
            for (int x = 1; x < width; ++x)
                p.lineTo (area.getX() + (float) x + 0.5f, a[(size_t) x]);
            for (int x = width - 1; x >= 0; --x)
                p.lineTo (area.getX() + (float) x + 0.5f, b[(size_t) x]);
            p.closeSubPath();
            return p;
        };
        auto tintGradient = [&] (float alpha)
        {
            juce::ColourGradient gr (theme::gradient (tint.front(), alpha), area.getX(), 0.0f,
                                     theme::gradient (tint.back(), alpha), area.getRight(), 0.0f, false);
            for (int x = 6; x < width - 6; x += 6)
                gr.addColour ((double) x / width, theme::gradient (tint[(size_t) x], alpha));
            return gr;
        };
        g.setGradientFill (tintGradient (0.38f));
        g.fillPath (band (top, bot));
        g.setGradientFill (tintGradient (1.0f));
        g.fillPath (band (coreTop, coreBot));
        return;
    }

    // fewer samples than pixels: the band-limited curve through the samples (display only - the curve
    // passes exactly through every sample), one anti-aliased neon stroke
    const double pxPerSample = area.getWidth() / (double) (n - 1);
    const int points = juce::jlimit (2, 4096, width * 2);
    juce::Path curve;
    for (int k = 0; k < points; ++k)
    {
        const double pos = (double) k / (points - 1) * (n - 1);
        const float x = area.getX() + (float) (pos * pxPerSample);
        const float y = yFor (interpolate (lane, pos));
        if (k == 0)
            curve.startNewSubPath (x, y);
        else
            curve.lineTo (x, y);
    }
    const int stride = juce::jmax (1, n / 160);
    juce::ColourGradient gr (theme::gradient (col[0] / 255.0f), area.getX(), 0.0f, theme::gradient (col[n - 1] / 255.0f),
                             area.getRight(), 0.0f, false);
    for (int i = stride; i < n - 1; i += stride)
        gr.addColour ((double) i / (n - 1), theme::gradient (col[i] / 255.0f));
    theme::glowStroke (g, curve, gr, 1.7f);

    // far zoomed in: show where the real samples are
    if (pxPerSample >= 6.0)
        for (int i = 0; i < n; ++i)
        {
            const float x = area.getX() + (float) (i * pxPerSample), y = yFor (s[i]);
            g.setColour (theme::gradient (col[i] / 255.0f));
            g.fillEllipse (x - 2.2f, y - 2.2f, 4.4f, 4.4f);
            g.setColour (theme::bg.withAlpha (0.8f));
            g.fillEllipse (x - 0.9f, y - 0.9f, 1.8f, 1.8f);
        }
}
