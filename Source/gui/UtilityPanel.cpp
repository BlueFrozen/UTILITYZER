#include "UtilityPanel.h"
#include "HelpTexts.h"

namespace
{
const juce::String degree (juce::CharPointer_UTF8 ("\xc2\xb0"));
const juce::String phi (juce::CharPointer_UTF8 ("\xc3\x98"));
const juce::String minus (juce::CharPointer_UTF8 ("\xe2\x88\x92"));

float raw (AudioColorProcessor& p, const juce::String& id)
{
    return p.apvts.getRawParameterValue (id)->load();
}

juce::String signedText (double v, int decimals, const juce::String& unit)
{
    const double shown = std::abs (v) < 0.5 * std::pow (10.0, -decimals) ? 0.0 : v;
    return (shown > 0.0 ? "+" : shown < 0.0 ? minus : juce::String()) + theme::num (std::abs (shown), decimals) + unit;
}

/** DC values in % of full scale with enough decimals to see small offsets. */
juce::String dcText (double percent)
{
    return signedText (percent, std::abs (percent) < 1.0 ? 3 : 2, " %");
}
} // namespace

bool UtilityPanel::isEngaged (AudioColorProcessor& p)
{
    if (raw (p, ParamIDs::utilBypass) > 0.5f)
        return false;
    if (raw (p, ParamIDs::invertL) > 0.5f || raw (p, ParamIDs::invertR) > 0.5f)
        return true;
    const float deg = raw (p, ParamIDs::phaseRotate);
    if (deg > 0.05f && deg < 359.95f)
        return true;
    if (std::abs (raw (p, ParamIDs::gain)) > 0.05f || std::abs (raw (p, ParamIDs::inputGain)) > 0.05f
        || raw (p, ParamIDs::gainMatch) > 0.5f)
        return true;
    if (raw (p, ParamIDs::dcFilter) > 0.5f || std::abs (raw (p, ParamIDs::dcOffset)) > 0.0005f)
        return true;
    const int nb = juce::jlimit (1, ml::BandSplitter::maxBands, (int) raw (p, ParamIDs::widthBands));
    for (int b = 0; b < nb; ++b)
        if (std::abs (raw (p, ParamIDs::width (b)) - 100.0f) > 0.01f)
            return true;
    return false;
}

UtilityPanel::UtilityPanel (AudioColorProcessor& p)
    : proc (p),
      deltaGain (p, AudioColorProcessor::deltaGainStage, "the gains (input, output and unity gain)"),
      deltaPolarity (p, AudioColorProcessor::deltaPolarity, "the polarity flip"),
      deltaPhase (p, AudioColorProcessor::deltaPhase, "the phase offset"),
      deltaDc (p, AudioColorProcessor::deltaDc, "the DC filter and DC offset")
{
    // hover help: the explanation behind each control
    help::tag (gain, "utility.gain");
    help::tag (unity, "utility.gain");
    help::tag (inputGain, "utility.gain");
    help::tag (inputUnity, "utility.gain");
    help::tag (match, "utility.unity");
    help::tag (phase, "utility.phase");
    for (auto& b : quickPhase)
        help::tag (b, "utility.phase");
    for (auto& b : targetButtons)
        help::tag (b, "utility.phase");
    help::tag (invertL, "utility.polarity");
    help::tag (invertR, "utility.polarity");
    help::tag (dcOffset, "utility.dc");
    help::tag (dcFilter, "utility.dc");
    help::tag (bypass, "utility.bypass");

    setOpaque (true);

    auto setupKnob = [this] (juce::Slider& s, juce::Colour c, int textW)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, textW, 20);
        s.setColour (juce::Slider::rotarySliderFillColourId, c);
        s.setMouseDragSensitivity (620); // heavy: about 3x the mouse travel of a light knob
        s.getProperties().set ("cleanKnob", true); // solid ring, smooth skirt: no dark segment lines
        addAndMakeVisible (s);
    };

    for (auto* d : { &deltaGain, &deltaPolarity, &deltaPhase, &deltaDc })
        addAndMakeVisible (d);

    // ---- gains: input (first in the chain) and output (last) ----
    auto setupGain = [this, &setupKnob] (juce::Slider& k, std::unique_ptr<SliderAtt>& att, const juce::String& id,
                                         juce::TextButton& zero, const juce::String& what)
    {
        setupKnob (k, theme::violet, 84);
        att = std::make_unique<SliderAtt> (proc.apvts, id, k);
        k.getProperties().set ("origin", k.valueToProportionOfLength (0.0));
        k.textFromValueFunction = [] (double v) { return signedText (v, 1, " dB"); };
        k.valueFromTextFunction = [&k] (const juce::String& t)
        {
            // "1,5" is 1.5 dB (not 15); an empty box or a word keeps the value
            return juce::jlimit (-24.0, 24.0, ml::parseNumber (t).value_or (k.getValue()));
        };
        k.updateText();
        // the linked knob is let go together with this one: grabbing it right after would otherwise begin
        // a second gesture on it inside the first, and the host may stop recording it halfway
        k.onDragEnd = [this] { proc.finishGainMove(); };
        zero.getProperties().set ("keepCase", true);
        zero.setTooltip ("Reset the " + what + " gain to unity (0 dB)");
        zero.onClick = [this, id] { setParam (id, 0.0f); };
        addAndMakeVisible (zero);
    };
    setupGain (inputGain, inputGainAtt, ParamIDs::inputGain, inputUnity, "input");
    setupGain (gain, gainAtt, ParamIDs::gain, unity, "output");
    inputGain.setTooltip ("Input gain, -24 to +24 dB: the first thing in the chain, before the DC filter, phase and width. "
                          "With UNITY GAIN on the output knob turns the opposite way (double-click: 0 dB)");
    gain.setTooltip ("Output gain, -24 to +24 dB: the last gain in the chain. With UNITY GAIN on it moves opposite to "
                     "the input knob, so the two cancel (double-click: 0 dB)");

    match.setClickingTogglesState (true);
    match.setColour (juce::TextButton::buttonOnColourId, theme::violet);
    match.setTooltip ("Unity gain: keeps the output exactly as loud as the signal that came in. The two gain knobs "
                      "counter-move - turn one and the other turns the opposite way (switching it on sets the output to "
                      "minus the input) - and whatever width, phase, polarity and DC change is matched (K-weighted, like "
                      "LUFS), so you judge the change, not the loudness.");
    matchAtt = std::make_unique<ButtonAtt> (proc.apvts, ParamIDs::gainMatch, match);
    addAndMakeVisible (match);

    // ---- phase offset: a full-circle knob, the pointer angle is the phase angle ----
    setupKnob (phase, theme::cyan, 84);
    phase.setRotaryParameters (0.0f, juce::MathConstants<float>::twoPi, false);
    phaseAtt = std::make_unique<SliderAtt> (proc.apvts, ParamIDs::phaseRotate, phase);
    phase.getProperties().set ("origin", 0.0);
    phase.textFromValueFunction = [] (double v) { return juce::String (juce::roundToInt (v)) + degree; };
    phase.valueFromTextFunction = [this] (const juce::String& t)
    {
        const auto typed = ml::parseNumber (t);
        if (! typed.has_value())
            return phase.getValue();
        double v = *typed; // -90 is 270 (the same rotation the other way round), 450 is 90
        if (v < 0.0 || v > 360.0)
            v -= 360.0 * std::floor (v / 360.0);
        return v;
    };
    phase.updateText();
    phase.setTooltip ("Phase offset 0-360" + degree + ": rotates the phase of every frequency by the same angle, "
                      "zero latency. On LEFT or RIGHT, 180" + degree + " flips that channel against the other; 90" + degree
                      + " reshapes peaks without changing the tone. For an exact polarity flip use " + phi
                      + " (double-click: 0" + degree + ")");

    const int quick[4] = { 0, 90, 180, 270 };
    for (int i = 0; i < 4; ++i)
    {
        auto& b = quickPhase[(size_t) i];
        b.setButtonText (juce::String (quick[i]) + degree);
        b.setTooltip ("Set the phase offset to " + juce::String (quick[i]) + degree);
        b.onClick = [this, v = (float) quick[i]] { setParam (ParamIDs::phaseRotate, v); };
        addAndMakeVisible (b);
    }

    const char* targetNames[3] = { "BOTH", "LEFT", "RIGHT" };
    const char* targetTips[3] = { "Rotate both channels (the stereo image is unchanged)",
                                  "Rotate the left channel only (offsets it against the right)",
                                  "Rotate the right channel only (offsets it against the left)" };
    for (int i = 0; i < 3; ++i)
    {
        auto& b = targetButtons[(size_t) i];
        b.setButtonText (targetNames[i]);
        b.setRadioGroupId (2001);
        b.setColour (juce::TextButton::buttonOnColourId, theme::cyan);
        b.setTooltip (targetTips[i]);
        b.onClick = [this, i] { if (targetAtt) targetAtt->setValueAsCompleteGesture ((float) i); };
        addAndMakeVisible (b);
    }
    targetAtt = std::make_unique<juce::ParameterAttachment> (
        *proc.apvts.getParameter (ParamIDs::phaseTarget),
        [this] (float v)
        {
            for (int i = 0; i < 3; ++i)
                targetButtons[(size_t) i].setToggleState (i == juce::roundToInt (v), juce::dontSendNotification);
        },
        nullptr);
    targetAtt->sendInitialUpdate();

    // ---- polarity ----
    invertL.setButtonText (phi + " LEFT");
    invertR.setButtonText (phi + " RIGHT");
    for (auto* b : { &invertL, &invertR })
    {
        b->setClickingTogglesState (true);
        b->setColour (juce::TextButton::buttonOnColourId, theme::magenta);
        addAndMakeVisible (b);
    }
    invertL.setTooltip ("Flip the polarity of the left channel");
    invertR.setTooltip ("Flip the polarity of the right channel");
    invertLAtt = std::make_unique<ButtonAtt> (proc.apvts, ParamIDs::invertL, invertL);
    invertRAtt = std::make_unique<ButtonAtt> (proc.apvts, ParamIDs::invertR, invertR);

    // ---- DC: offset knob (bipolar, fine near zero) + filter ----
    setupKnob (dcOffset, theme::yellow, 76);
    dcOffset.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 76, 18);
    dcOffsetAtt = std::make_unique<SliderAtt> (proc.apvts, ParamIDs::dcOffset, dcOffset);
    dcOffset.getProperties().set ("origin", dcOffset.valueToProportionOfLength (0.0));
    dcOffset.textFromValueFunction = [] (double v) { return dcText (v); };
    dcOffset.valueFromTextFunction = [this] (const juce::String& t)
    {
        return juce::jlimit (-25.0, 25.0, ml::parseNumber (t).value_or (dcOffset.getValue()));
    };
    dcOffset.updateText();
    dcOffset.setTooltip ("DC offset: adds a constant to the output, -25 % to +25 % of full scale (fine steps near 0). "
                         "Use it to cancel a measured offset by hand or to test how a chain reacts to DC "
                         "(double-click: 0)");

    dcFilter.setClickingTogglesState (true);
    dcFilter.setColour (juce::TextButton::buttonOnColourId, theme::yellow);
    dcFilter.setTooltip ("DC filter: removes DC offset and sub-sonic drift from the input "
                         "(4 Hz high-pass, 6 dB/oct, zero latency). The DC OFFSET knob adds its constant after it, at the output");
    dcFilterAtt = std::make_unique<ButtonAtt> (proc.apvts, ParamIDs::dcFilter, dcFilter);
    addAndMakeVisible (dcFilter);

    // ---- bypass ----
    bypass.setClickingTogglesState (true);
    bypass.setColour (juce::TextButton::buttonOnColourId, theme::yellow);
    bypass.setTooltip ("Bypass the whole utility (DC, polarity, phase, width and gain) - crossfaded, click-free");
    bypassAtt = std::make_unique<ButtonAtt> (proc.apvts, ParamIDs::utilBypass, bypass);
    addAndMakeVisible (bypass);

    refresh();
}

void UtilityPanel::setParam (const juce::String& id, float value)
{
    if (auto* param = proc.apvts.getParameter (id))
    {
        param->beginChangeGesture();
        param->setValueNotifyingHost (param->convertTo0to1 (value));
        param->endChangeGesture();
    }
}

void UtilityPanel::resized()
{
    const auto bounds = getLocalBounds();
    bypass.setBounds (bounds.getRight() - 14 - 74, 7, 74, 20);

    auto r = bounds.reduced (14, 10);
    r.removeFromTop (26);

    constexpr int capH = 20, labelH = 15, textH = 20, rowH = 24, quickH = 22, infoH = 15, dcBodyH = 84;
    // two gain knobs side by side; the phase knob takes what is left
    const int colW = (r.getWidth() - 10) / 2;
    const int gainKnob = juce::jlimit (60, 104, colW - 18);
    constexpr int fixed = (capH + labelH + textH + 4 + rowH + 5 + rowH + infoH) // gains (without the knobs)
                        + (capH + rowH)                                      // polarity
                        + (capH + textH + 6 + rowH + 5 + quickH)             // phase (without the knob)
                        + (capH + dcBodyH);                                  // dc
    const int knob = juce::jlimit (72, 150, juce::jmin (r.getHeight() - fixed - gainKnob - 3 * 8, r.getWidth() - 40));
    const int slack = juce::jmax (0, r.getHeight() - fixed - gainKnob - knob);
    const int gap = juce::jmin (24, slack / 3);

    auto captionRow = [&] (juce::Rectangle<float>& caption, DeltaButton& delta)
    {
        auto row = r.removeFromTop (capH);
        delta.setBounds (row.removeFromRight (34).withSizeKeepingCentre (34, 17));
        caption = row.toFloat();
    };

    // gains: INPUT | OUTPUT, each with its own 0 dB button, UNITY GAIN under both
    captionRow (gainCaption, deltaGain);
    {
        auto labels = r.removeFromTop (labelH);
        inputLabel = labels.removeFromLeft (colW).toFloat();
        outputLabel = labels.removeFromRight (colW).toFloat();
        auto knobs = r.removeFromTop (gainKnob + textH);
        inputGain.setBounds (knobs.removeFromLeft (colW).withSizeKeepingCentre (juce::jmin (colW, juce::jmax (gainKnob, 96)), gainKnob + textH));
        gain.setBounds (knobs.removeFromRight (colW).withSizeKeepingCentre (juce::jmin (colW, juce::jmax (gainKnob, 96)), gainKnob + textH));
        r.removeFromTop (4);
        auto zeros = r.removeFromTop (rowH);
        inputUnity.setBounds (zeros.removeFromLeft (colW).withSizeKeepingCentre (juce::jmin (colW, 84), rowH));
        unity.setBounds (zeros.removeFromRight (colW).withSizeKeepingCentre (juce::jmin (colW, 84), rowH));
        r.removeFromTop (5);
        match.setBounds (r.removeFromTop (rowH));
    }
    matchArea = r.removeFromTop (infoH).toFloat();
    r.removeFromTop (gap);

    // polarity
    captionRow (polarityCaption, deltaPolarity);
    {
        auto pol = r.removeFromTop (rowH);
        invertL.setBounds (pol.removeFromLeft (pol.getWidth() / 2).withTrimmedRight (4));
        invertR.setBounds (pol.withTrimmedLeft (4));
    }
    r.removeFromTop (gap);

    // phase
    captionRow (phaseCaption, deltaPhase);
    phase.setBounds (r.removeFromTop (knob + textH).withSizeKeepingCentre (juce::jmax (knob, 96), knob + textH));
    phaseKnobArea = phase.getBounds().toFloat().withTrimmedBottom ((float) textH);
    r.removeFromTop (6);
    {
        auto targetRow = r.removeFromTop (rowH);
        targetCaption = targetRow.removeFromLeft (64).toFloat();
        const int tw = targetRow.getWidth() / 3;
        for (auto& b : targetButtons)
            b.setBounds (targetRow.removeFromLeft (tw).reduced (2, 0));
    }
    r.removeFromTop (5);
    {
        auto quickRow = r.removeFromTop (quickH);
        const int qw = quickRow.getWidth() / 4;
        for (auto& b : quickPhase)
            b.setBounds (quickRow.removeFromLeft (qw).reduced (2, 0));
    }
    r.removeFromTop (gap);

    // dc
    captionRow (dcCaption, deltaDc);
    {
        auto body = r.removeFromTop (dcBodyH);
        dcOffset.setBounds (body.removeFromLeft (84));
        body.removeFromLeft (10);
        dcFilter.setBounds (body.removeFromTop (rowH));
        dcInfoArea = body.withTrimmedTop (6).toFloat();
    }
}

void UtilityPanel::refresh()
{
    const bool byp = raw (proc, ParamIDs::utilBypass) > 0.5f;

    // net level change, input to output: with unity gain the knobs cancel (input + output = 0 dB),
    // so what is left is the match for the processing
    juce::String m;
    const double inDb = raw (proc, ParamIDs::inputGain), outDb = raw (proc, ParamIDs::gain);
    if (! byp && raw (proc, ParamIDs::gainMatch) > 0.5f)
    {
        const double match_ = proc.getMatchDb();
        m = "MATCH " + signedText (match_, 1, " dB") + "   NET " + signedText (match_, 1, " dB"); // the knobs cancel
    }
    else if (! byp && (std::abs (inDb) > 0.05 || std::abs (outDb) > 0.05))
    {
        m = "NET " + signedText (inDb + outDb, 1, " dB");
    }

    auto dcPair = [] (double l, double r, int& level)
    {
        const double worst = juce::jmax (std::abs (l), std::abs (r));
        level = worst >= 1.0 ? 2 : worst >= 0.2 ? 1 : 0;
        return "L " + dcText (l) + "   R " + dcText (r);
    };
    const auto d = dcPair (proc.getInputDc (0) * 100.0, proc.getInputDc (1) * 100.0, dcLevel);
    const auto dOut = dcPair (proc.getOutputDc (0) * 100.0, proc.getOutputDc (1) * 100.0, dcOutLevel);

    if (m != matchText || d != dcReadout || dOut != dcOutReadout || byp != bypassed)
    {
        matchText = m;
        dcReadout = d;
        dcOutReadout = dOut;
        bypassed = byp;
        repaint();
    }
}

void UtilityPanel::paint (juce::Graphics& g)
{
    background.draw (g, getLocalBounds(), [this] (juce::Graphics& bgG)
    {
        theme::drawPanel (bgG, getLocalBounds().toFloat(), "GAIN / PHASE / DC", theme::violet);
    });

    auto caption = [&g] (juce::Rectangle<float> r, const juce::String& t)
    {
        g.setFont (theme::label (10.0f));
        g.setColour (theme::dim);
        g.drawText (t, r, juce::Justification::centredLeft, true);
        // hairline from the caption to its delta button
        const float x0 = r.getX() + theme::textWidth (theme::label (10.0f), t) + 8.0f;
        if (r.getRight() - 6.0f > x0)
        {
            g.setColour (theme::edge);
            g.fillRect (x0, r.getCentreY(), r.getRight() - 6.0f - x0, 1.0f);
        }
    };
    caption (gainCaption, "GAIN");
    g.setFont (theme::label (9.5f));
    g.setColour (theme::faint);
    g.drawText ("INPUT", inputLabel, juce::Justification::centred, false);
    g.drawText ("OUTPUT", outputLabel, juce::Justification::centred, false);
    caption (polarityCaption, "POLARITY");
    caption (phaseCaption, "PHASE OFFSET");
    caption (dcCaption, "DC OFFSET / FILTER");

    g.setFont (theme::label (10.0f));
    g.setColour (theme::dim);
    g.drawText ("APPLY TO", targetCaption, juce::Justification::centredLeft, true);

    // unity-gain readout
    g.setFont (theme::mono (12.0f));
    if (matchText.isNotEmpty())
    {
        g.setColour (theme::violet.brighter (0.35f));
        g.drawText (matchText, matchArea, juce::Justification::centred, true);
    }
    else
    {
        g.setColour (theme::faint);
        g.setFont (theme::label (9.0f));
        g.drawText (bypassed ? "UTILITY BYPASSED" : "UNITY: THE GAIN KNOBS COUNTER-MOVE", matchArea, juce::Justification::centred, true);
    }

    // cardinal ticks around the phase ring: 0 / 90 / 180 / 270
    if (! phaseKnobArea.isEmpty())
    {
        const auto c = phaseKnobArea.getCentre();
        const float ringR = juce::jmin (phaseKnobArea.getWidth(), phaseKnobArea.getHeight()) * 0.5f - 4.0f;
        g.setColour (theme::cyan.withAlpha (0.55f));
        for (int i = 0; i < 4; ++i)
        {
            const float a = juce::MathConstants<float>::halfPi * (float) i;
            const juce::Point<float> dir (std::sin (a), -std::cos (a));
            g.drawLine (juce::Line<float> (c + dir * (ringR + 6.0f), c + dir * (ringR + 10.0f)), 1.4f);
        }
        g.setFont (theme::mono (10.0f));
        g.setColour (theme::faint);
        g.drawText ("90", juce::Rectangle<float> (c.x + ringR + 11.0f, c.y - 7.0f, 22.0f, 14.0f), juce::Justification::centredLeft);
        g.drawText ("270", juce::Rectangle<float> (c.x - ringR - 35.0f, c.y - 7.0f, 24.0f, 14.0f), juce::Justification::centredRight);
    }

    // DC meters: what comes in, and what leaves (after the filter, the gains and the offset)
    if (! dcInfoArea.isEmpty())
    {
        auto a = dcInfoArea;
        auto line = [&g, &a] (const juce::String& label, const juce::String& value, int level)
        {
            auto row = a.removeFromTop (17.0f);
            g.setFont (theme::label (9.0f));
            g.setColour (theme::faint);
            g.drawText (label, row.removeFromLeft (30.0f), juce::Justification::centredLeft, false);
            g.setFont (theme::mono (11.5f));
            g.setColour (level == 2 ? theme::bad : level == 1 ? theme::warn : theme::dim);
            g.drawFittedText (value, row.toNearestInt(), juce::Justification::centredLeft, 1, 0.75f);
        };
        line ("IN", dcReadout, dcLevel);
        line ("OUT", dcOutReadout, dcOutLevel);
    }
}
