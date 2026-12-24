#include "LoudnessPanel.h"

LoudnessPanel::LoudnessPanel (AudioColorProcessor& p) : proc (p)
{
    setOpaque (true);
    for (auto& t : ui::lufsTargets)
        target.addItem (t.name, t.id);
    target.getSelectedIdAsValue().referTo (proc.uiState.getPropertyAsValue (ui::lufsTarget, nullptr));
    target.setTooltip ("Loudness target used for colouring the readouts");
    help::tag (target, "loudness.target");
    addAndMakeVisible (target);

    histMom.fill (-200.0f);
    histSt.fill (-200.0f);
}

void LoudnessPanel::resized()
{
    target.setBounds (getLocalBounds().reduced (10).removeFromTop (22).removeFromRight (juce::jlimit (96, 150, getWidth() - 132)));
}

void LoudnessPanel::refresh (double dt, bool covered)
{
    const auto& L = proc.getLoudness();
    momentary = L.getMomentary();
    shortTerm = L.getShortTerm();
    integrated = L.getIntegrated();
    lra = L.getLoudnessRange();
    momMax = L.getMomentaryMax();
    stMax = L.getShortTermMax();
    tpMax = proc.getTruePeakMaxDb();
    tpNow = juce::jmax (proc.getTruePeakRecentDb(), tpNow - (float) (20.0 * dt)); // 20 dB/s fall
    spMax = proc.getStereo().getMaxSamplePeakDb();
    corr = proc.getStereo().getCorrelation();
    sideDb = proc.getStereo().getSideToMidDb();

    histClock += dt;
    while (histClock >= 0.1)
    {
        histClock -= 0.1;
        histMom[(size_t) histPos] = momentary;
        histSt[(size_t) histPos] = shortTerm;
        histPos = (histPos + 1) % historyLen;
    }
    if (! covered)
        repaint();
}

void LoudnessPanel::animate (double dt)
{
    corrMeter.update (corr, dt, true);
    if (! corrArea.isEmpty())
        repaint (corrArea.expanded (12.0f, 8.0f).getSmallestIntegerContainer());
}

void LoudnessPanel::drawRow (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& name,
                             const juce::String& value, juce::Colour c) const
{
    g.setFont (theme::font (12.5f));
    g.setColour (theme::dim);
    g.drawText (name, r, juce::Justification::centredLeft);
    g.setFont (theme::mono (14.5f));
    g.setColour (c);
    g.drawText (value, r, juce::Justification::centredRight);
}

void LoudnessPanel::drawBar (juce::Graphics& g, juce::Rectangle<float> r, float value, float maxValue,
                             const juce::String& label, float targetLufs) const
{
    constexpr float lo = -48.0f, hi = 0.0f;
    auto yFor = [&] (float v) { return r.getBottom() - juce::jlimit (0.0f, 1.0f, (v - lo) / (hi - lo)) * r.getHeight(); };

    g.setColour (theme::bg);
    g.fillRect (r.expanded (2.0f));

    // LED segments: green at the bottom through yellow and orange to red at the top
    theme::segmentBar (g, r, (value - lo) / (hi - lo), true, [] (float pos)
    {
        const float t = std::pow (juce::jlimit (0.0f, 1.0f, pos), 1.3f);
        return juce::Colour::fromHSV (0.33f * (1.0f - t), 0.88f, 1.0f, 1.0f);
    }, 3.0f, 1.0f);

    if (maxValue > lo)
    {
        g.setColour (theme::text);
        g.fillRect (r.getX() - 2.0f, yFor (maxValue) - 1.0f, r.getWidth() + 4.0f, 2.0f);
    }

    const float ty = yFor (targetLufs);
    g.setColour (theme::yellow);
    theme::diamond (g, { r.getX() - 5.0f, ty }, 3.5f);
    g.fillRect (r.getX() - 2.0f, ty - 0.5f, r.getWidth() + 4.0f, 1.0f);

    g.setFont (theme::label (9.5f));
    g.setColour (theme::dim);
    g.drawText (label, r.withY (r.getBottom() + 3.0f).withHeight (12.0f).expanded (8.0f, 0.0f), juce::Justification::centred);
}

void LoudnessPanel::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    background.draw (g, getLocalBounds(), [&] (juce::Graphics& bgG) { theme::drawPanel (bgG, r, "LOUDNESS"); });
    r = r.reduced (14.0f, 10.0f);
    r.removeFromTop (24.0f);

    const float targetLufs = ui::lufsForId ((int) proc.uiState.getProperty (ui::lufsTarget, 1));
    helpRegions.clear();

    auto colourFor = [targetLufs] (float v)
    {
        if (v <= -150.0f) return theme::faint;
        const float d = std::abs (v - targetLufs);
        return d <= 1.0f ? theme::good : d <= 3.0f ? theme::yellow : theme::text;
    };

    // ---- Integrated (big) ----
    {
        auto top = r.removeFromTop (60.0f);
        const auto caption = top.removeFromTop (14.0f);
        g.setFont (theme::label (10.0f));
        g.setColour (theme::dim);
        g.drawText ("INTEGRATED", caption, juce::Justification::centredLeft);
        if (proc.isListeningToReference())
        {
            // A/B: you hear the reference, the meters keep measuring your master
            g.setFont (theme::label (8.5f));
            g.setColour (theme::warn);
            g.drawText ("B PLAYS / METERS: YOUR MIX", caption, juce::Justification::centredRight, true);
        }

        g.setFont (theme::mono (40.0f));
        g.setColour (colourFor (integrated));
        g.drawText (theme::formatDb (integrated, 1), top.withTrimmedRight (64.0f), juce::Justification::centredLeft);

        auto unitArea = top.removeFromRight (64.0f);
        g.setFont (theme::label (11.0f));
        g.setColour (theme::cyan);
        g.drawText ("LUFS", unitArea.removeFromTop (top.getHeight() * 0.5f), juce::Justification::bottomRight);
        if (integrated > -150.0f)
        {
            const float d = integrated - targetLufs;
            g.setFont (theme::mono (13.0f));
            g.setColour (colourFor (integrated));
            g.drawText ((d >= 0 ? "+" : "") + juce::String (d, 1) + " LU", unitArea, juce::Justification::topRight);
        }
    }

    r.removeFromTop (6.0f);

    // ---- bars + readouts ----
    {
        auto block = r.removeFromTop (juce::jmin (200.0f, r.getHeight() * 0.5f));
        auto bars = block.removeFromLeft (80.0f).withTrimmedBottom (16.0f).withTrimmedLeft (8.0f);
        drawBar (g, bars.removeFromLeft (24.0f), momentary, momMax, "MOM", targetLufs);
        bars.removeFromLeft (14.0f);
        drawBar (g, bars.removeFromLeft (24.0f), shortTerm, stMax, "ST", targetLufs);

        block.removeFromLeft (8.0f);
        const float rowH = block.getHeight() / 8.0f;
        auto row = [&] { return block.removeFromTop (rowH); };

        drawRow (g, row(), "Momentary", theme::formatDb (momentary, 1), colourFor (momentary));
        drawRow (g, row(), "  max", theme::formatDb (momMax, 1), theme::dim);
        drawRow (g, row(), "Short-term", theme::formatDb (shortTerm, 1), colourFor (shortTerm));
        drawRow (g, row(), "  max", theme::formatDb (stMax, 1), theme::dim);
        auto lraRow = row();
        helpRegions.add (lraRow, "lra");
        drawRow (g, lraRow, "Range (LRA)", juce::String (lra, 1) + " LU", theme::text);
        auto tpRow = row(), spRow = row();
        helpRegions.add (tpRow.getUnion (spRow), "truepeak");
        drawRow (g, tpRow, "True peak", theme::formatDb (tpMax, 1, "dBTP"), tpMax > -1.0f ? theme::bad : tpMax > -2.0f ? theme::yellow : theme::text);
        drawRow (g, spRow, "Sample peak", theme::formatDb (spMax, 1, "dB"), spMax >= 0.0f ? theme::bad : theme::text);
        const float plr = (tpMax > -150.0f && integrated > -150.0f) ? tpMax - integrated : 0.0f;
        auto plrRow = row();
        helpRegions.add (plrRow, "plr");
        drawRow (g, plrRow, "PLR", plr > 0.0f ? juce::String (plr, 1) + " LU" : juce::String ("-"), theme::text);
    }

    r.removeFromTop (10.0f);

    // ---- correlation: animated meter ----
    {
        auto c = r.removeFromTop (34.0f);
        corrArea = c;
        helpRegions.add (c.expanded (0.0f, 4.0f), "correlation");
        auto head = c.removeFromTop (14.0f);
        const float shown = corrMeter.getValue();
        g.setFont (theme::label (10.0f));
        g.setColour (corrMeter.isOutOfPhase() ? theme::bad : theme::dim);
        g.drawText (corrMeter.isOutOfPhase() ? "CORRELATION  /  OUT OF PHASE" : "CORRELATION", head, juce::Justification::centredLeft);
        g.setFont (theme::mono (13.0f));
        g.setColour (CorrelationMeter::colourFor (shown));
        g.drawText ((shown >= 0 ? "+" : "") + juce::String (shown, 2), head, juce::Justification::centredRight);
        corrMeter.paint (g, c.reduced (2.0f, 5.0f).withTrimmedTop (1.0f));
    }

    r.removeFromTop (10.0f);

    // ---- history (60 s) ----
    {
        auto footer = r.removeFromBottom (14.0f);
        auto h = r;
        g.setFont (theme::label (10.0f));
        g.setColour (theme::dim);
        g.drawText ("HISTORY  60 S", h.removeFromTop (15.0f), juce::Justification::centredLeft);
        theme::drawInset (g, h);

        constexpr float lo = -42.0f, hi = -3.0f;
        auto yFor = [&] (float v) { return h.getBottom() - juce::jlimit (0.0f, 1.0f, (v - lo) / (hi - lo)) * h.getHeight(); };

        g.setColour (theme::yellow.withAlpha (0.5f));
        const float dashes[] = { 4.0f, 4.0f };
        g.drawDashedLine ({ h.getX(), yFor (targetLufs), h.getRight(), yFor (targetLufs) }, dashes, 2, 1.0f);

        auto build = [&] (const std::array<float, historyLen>& data)
        {
            juce::Path p;
            bool started = false;
            for (int i = 0; i < historyLen; ++i)
            {
                const float v = data[(size_t) ((histPos + i) % historyLen)];
                const float x = h.getX() + h.getWidth() * (float) i / (historyLen - 1);
                if (v <= lo) { started = false; continue; }
                if (! started) { p.startNewSubPath (x, yFor (v)); started = true; }
                else p.lineTo (x, yFor (v));
            }
            return p;
        };
        {
            juce::Graphics::ScopedSaveState s (g);
            g.reduceClipRegion (h.toNearestInt());
            g.setColour (theme::violet.withAlpha (0.55f));
            g.strokePath (build (histMom), juce::PathStrokeType (1.0f));
            theme::glowStroke (g, build (histSt), theme::cyan, 1.6f);
        }

        g.setFont (theme::label (9.0f));
        g.setColour (theme::faint);
        const juce::String latency = proc.isPitchOn() ? "PITCH: " + juce::String (juce::roundToInt (AudioColorProcessor::pitchLatencyMs())) + " MS LATENCY"
                                                      : juce::String ("ZERO LATENCY");
        g.drawFittedText ("BS.1770-4  //  EBU R128  //  " + latency, footer.toNearestInt(), juce::Justification::centredLeft, 1, 0.75f);
    }
}
