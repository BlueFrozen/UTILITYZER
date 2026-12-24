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

/** The algorithms as they stand on the panel, three in a row, and what each is for. */
constexpr int pitchOrder[ml::PitchShifter::numModes] = { ml::PitchShifter::vocal, ml::PitchShifter::melody, ml::PitchShifter::modern,
                                                         ml::PitchShifter::classic, ml::PitchShifter::beats, ml::PitchShifter::sampler };
const char* pitchPurpose (int mode)
{
    switch (mode)
    {
        case ml::PitchShifter::vocal:   return "Voices, keeps the formants";
        case ml::PitchShifter::melody:  return "Chords, keys, pads, strings";
        case ml::PitchShifter::classic: return "Old-school splices, punchy";
        case ml::PitchShifter::beats:   return "Drums and 808s, tight hits";
        case ml::PitchShifter::sampler: return "Gritty, like old samplers";
        default:                        return "Full beats and masters";
    }
}
const char* pitchTip (int mode)
{
    switch (mode)
    {
        case ml::PitchShifter::vocal:   return "Vocal: for a voice on its own. Its formants stay where they are, so it keeps its character (no chipmunk, no monster)";
        case ml::PitchShifter::melody:  return "Melody: for chords, keys, pads and strings. The longest analysis window, so the notes stay cleanest";
        case ml::PitchShifter::classic: return "Classic: short pieces of the sound, joined where the waveforms fit, like the first digital pitch shifters. "
                                               "Strong punch, best on single notes and basses";
        case ml::PitchShifter::beats:   return "Beats: for drum loops with 808s. A short window for the drums, a long one for the low end";
        case ml::PitchShifter::sampler: return "Sampler: fixed 40 ms cycles, the gritty stretch of the early hardware samplers - an effect, not a clean tool";
        default:                        return "Modern: for a whole beat or a finished master, everything at once";
    }
}

/** DC values in % of full scale with enough decimals to see small offsets. */
juce::String dcText (double percent)
{
    return signedText (percent, std::abs (percent) < 1.0 ? 3 : 2, " %");
}
} // namespace

void PitchKnob::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& details)
{
    if (! isEnabled() || e.mods.isAnyMouseButtonDown() || e.eventTime == lastWheel) // (some systems send an event twice)
        return;
    lastWheel = e.eventTime;
    // Shift turns the wheel sideways on some systems
    const float delta = (std::abs (details.deltaX) > std::abs (details.deltaY) ? -details.deltaX : details.deltaY) * (details.isReversed ? -1.0f : 1.0f);
    if (delta * wheel < 0.0f)
        wheel = 0.0f; // the other way: at once
    // One notch of a wheel is one step. JUCE makes 0.234 of it on Windows and 0.195 on Linux; trackpads and
    // wheels without notches send small parts of that.
    float travel = juce::jlimit (-1.0f, 1.0f, 5.2f * delta);
   #if JUCE_MAC
    if (! details.isSmooth) // a mouse on a Mac: one event per notch, and its size says how fast, down to 0.004
        travel = delta > 0.0f ? 1.0f : delta < 0.0f ? -1.0f : 0.0f;
   #endif
    wheel += travel;
    const int steps = (int) wheel;
    if (steps == 0)
        return;
    wheel -= (float) steps;
    hideTextBox (false); // a value typed but not entered yet counts
    const double size = step (e.mods), now = getValue() / size;
    const double next = (steps > 0 ? std::floor (now + 1.0e-3) : std::ceil (now - 1.0e-3)) + steps; // onto the steps
    juce::Slider::ScopedDragNotification moving (*this);
    setValue (juce::jlimit (getMinimum(), getMaximum(), next * size), juce::sendNotificationSync);
}

bool UtilityPanel::isEngaged (AudioColorProcessor& p)
{
    if (raw (p, ParamIDs::utilBypass) > 0.5f)
        return false;
    if (p.isPitchOn() && std::abs (p.getPitchSemitones()) > 0.0005f)
        return true;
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
    help::tag (pitch, "utility.pitch");
    help::tag (cents, "utility.pitch");
    help::tag (pitchOn, "utility.pitch");
    for (auto& b : pitchModes)
        help::tag (b, "utility.pitch");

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
    inputGain.setTooltip ("Input gain, -24 to +24 dB: first in the chain after the pitch, before the DC filter, phase and width. "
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

    // ---- pitch: the two knobs, their switch and the algorithms ----
    setupKnob (pitch, theme::good, 84);
    pitchAtt = std::make_unique<SliderAtt> (proc.apvts, ParamIDs::pitch, pitch);
    pitch.textFromValueFunction = [] (double v) { return ml::semitonesToText (v).replaceCharacter ('-', minus[0]) + " st"; };
    pitch.valueFromTextFunction = [this] (const juce::String& t)
    {
        constexpr double octave = ml::PitchShifter::maxSemitones;
        return juce::jlimit (-octave, octave, ml::parseSemitones (t).value_or (pitch.getValue()));
    };
    pitch.setTooltip ("Pitch, -12 to +12 semitones: the key changes, tempo and timing stay. Turning the knob switches it on. "
                      "It goes in whole semitones; CENTS beside it does the rest. Double-click: 0");
    setupKnob (cents, theme::good, 84);
    centsAtt = std::make_unique<SliderAtt> (proc.apvts, ParamIDs::pitchCents, cents);
    cents.textFromValueFunction = [] (double v) { return ml::centsToText (v).replaceCharacter ('-', minus[0]) + " ct"; };
    cents.valueFromTextFunction = [this] (const juce::String& t)
    {
        constexpr double semitone = ml::PitchShifter::maxCents;
        return juce::jlimit (-semitone, semitone, ml::parseCents (t).value_or (cents.getValue()));
    };
    cents.setTooltip ("Fine pitch, -100 to +100 cents (hundredths of a semitone), added to the semitones: to match another tuning, "
                      "or by ear. One cent at a time, with Shift a tenth of one, or type (\"-31.8\"). Double-click: 0");
    // turning a knob is meant to be heard: it switches PITCH on (automation of it doesn't)
    for (auto* k : { &pitch, &cents })
    {
        k->getProperties().set ("origin", 0.5);
        k->updateText();
        k->onDragStart = [this] { pitchHeld = true; };
        k->onDragEnd = [this] { pitchHeld = false; };
        k->onValueChange = [this, k]
        {
            if (pitchHeld && std::abs (k->getValue()) > 1.0e-6 && ! proc.isPitchOn())
                setParam (ParamIDs::pitchOn, 1.0f);
        };
    }

    pitchOn.setClickingTogglesState (true);
    pitchOn.setColour (juce::TextButton::buttonOnColourId, theme::good);
    pitchOn.setTooltip ("Pitch on / off. While it is on the plug-in works 120 ms ahead of what you hear, to find every hit in time: "
                        "your DAW is told and keeps all tracks in sync. Off: no delay");
    pitchOnAtt = std::make_unique<ButtonAtt> (proc.apvts, ParamIDs::pitchOn, pitchOn);
    addAndMakeVisible (pitchOn);

    for (size_t i = 0; i < pitchModes.size(); ++i)
    {
        auto& b = pitchModes[i];
        const int mode = pitchOrder[i];
        b.setButtonText (juce::String (ml::PitchShifter::modeName (mode)).toUpperCase());
        b.setRadioGroupId (2002);
        b.setColour (juce::TextButton::buttonOnColourId, theme::good);
        b.setTooltip (pitchTip (mode));
        b.onClick = [this, mode] { if (pitchModeAtt) pitchModeAtt->setValueAsCompleteGesture ((float) mode); };
        addAndMakeVisible (b);
    }
    pitchModeAtt = std::make_unique<juce::ParameterAttachment> (
        *proc.apvts.getParameter (ParamIDs::pitchMode), [this] (float v) { updatePitchButtons (juce::roundToInt (v)); }, nullptr);
    pitchModeAtt->sendInitialUpdate();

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
        b.getProperties().set ("noLed", true); // narrow: the lit cap says it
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
    bypass.setTooltip ("Bypass the whole utility (pitch, DC, polarity, phase, width and gain) - crossfaded, click-free");
    bypassAtt = std::make_unique<ButtonAtt> (proc.apvts, ParamIDs::utilBypass, bypass);
    addAndMakeVisible (bypass);

    refresh();
}

void UtilityPanel::updatePitchButtons (int mode)
{
    for (size_t i = 0; i < pitchModes.size(); ++i)
        pitchModes[i].setToggleState (pitchOrder[i] == mode, juce::dontSendNotification);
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

    constexpr int capH = 20, labelH = 15, textH = 20, rowH = 24, smallH = 22, infoH = 15, dcBodyH = 84, noteH = 16;
    // gain and pitch: two knobs side by side, all four of a size, their buttons below; phase: the knob on the left,
    // its buttons on the right
    const int colW = (r.getWidth() - 10) / 2;
    constexpr int phaseBody = labelH + 3 * smallH + 6 + 4;
    constexpr int fixed = (capH + labelH + textH + 4 + rowH + 5 + rowH + infoH) // gains (without the knobs)
                        + (rowH + 2 + labelH + textH + 5 + 2 * smallH + 4 + noteH) // pitch (without the knobs)
                        + (capH + rowH)                                         // polarity
                        + (capH + phaseBody)                                    // phase
                        + (capH + dcBodyH);                                     // dc
    const int knob = juce::jlimit (56, juce::jmin (104, colW - 18), (r.getHeight() - fixed - 4 * 10) / 2);
    const int gap = juce::jlimit (2, 22, (r.getHeight() - fixed - 2 * knob) / 4);
    constexpr int phaseW = 104, sideGap = 10;

    auto captionRow = [&] (juce::Rectangle<float>& caption, DeltaButton& delta)
    {
        auto row = r.removeFromTop (capH);
        delta.setBounds (row.removeFromRight (34).withSizeKeepingCentre (34, 17));
        caption = row.toFloat();
    };

    // two knobs side by side, a label over each
    auto knobPair = [&] (juce::Slider& a, juce::Rectangle<float>& labelA, juce::Slider& b, juce::Rectangle<float>& labelB)
    {
        auto labels = r.removeFromTop (labelH);
        labelA = labels.removeFromLeft (colW).toFloat();
        labelB = labels.removeFromRight (colW).toFloat();
        auto knobs = r.removeFromTop (knob + textH);
        a.setBounds (knobs.removeFromLeft (colW).withSizeKeepingCentre (juce::jmin (colW, juce::jmax (knob, 96)), knob + textH));
        b.setBounds (knobs.removeFromRight (colW).withSizeKeepingCentre (juce::jmin (colW, juce::jmax (knob, 96)), knob + textH));
    };

    // gains: INPUT | OUTPUT, each with its own 0 dB button, UNITY GAIN under both
    captionRow (gainCaption, deltaGain);
    {
        knobPair (inputGain, inputLabel, gain, outputLabel);
        r.removeFromTop (4);
        auto zeros = r.removeFromTop (rowH);
        inputUnity.setBounds (zeros.removeFromLeft (colW).withSizeKeepingCentre (juce::jmin (colW, 84), rowH));
        unity.setBounds (zeros.removeFromRight (colW).withSizeKeepingCentre (juce::jmin (colW, 84), rowH));
        r.removeFromTop (5);
        match.setBounds (r.removeFromTop (rowH));
    }
    matchArea = r.removeFromTop (infoH).toFloat();
    r.removeFromTop (gap);

    // pitch: the switch in the caption's place, SEMITONES | CENTS, the algorithms three in a row, what the chosen one is for
    {
        auto head = r.removeFromTop (rowH);
        pitchOn.setBounds (head.removeFromLeft (86).withSizeKeepingCentre (86, 21));
        pitchLine = head.toFloat();
        r.removeFromTop (2);
        knobPair (pitch, semitonesLabel, cents, centsLabel);
        r.removeFromTop (5);
        for (size_t row = 0; row < 2; ++row)
        {
            auto line = r.removeFromTop (smallH);
            const int w = line.getWidth() / 3;
            for (size_t i = 0; i < 3; ++i)
                pitchModes[3 * row + i].setBounds ((i < 2 ? line.removeFromLeft (w) : line).withTrimmedLeft (i == 0 ? 0 : 2).withTrimmedRight (i == 2 ? 0 : 2));
            if (row == 0)
                r.removeFromTop (4);
        }
        pitchNote = r.removeFromTop (noteH).toFloat();
    }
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
    {
        auto body = r.removeFromTop (phaseBody);
        phase.setBounds (body.removeFromLeft (phaseW));
        phaseKnobArea = phase.getBounds().toFloat().withTrimmedBottom ((float) textH);
        body.removeFromLeft (sideGap);
        targetCaption = body.removeFromTop (labelH).toFloat();
        auto targetRow = body.removeFromTop (smallH);
        const int tw = targetRow.getWidth() / 3;
        for (auto& b : targetButtons)
            b.setBounds (targetRow.removeFromLeft (tw).reduced (1, 0));
        body.removeFromTop (6);
        for (size_t row = 0; row < 2; ++row)
        {
            auto line = body.removeFromTop (smallH);
            quickPhase[2 * row].setBounds (line.removeFromLeft (line.getWidth() / 2).withTrimmedRight (2));
            quickPhase[2 * row + 1].setBounds (line.withTrimmedLeft (2));
            body.removeFromTop (4);
        }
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

    const bool pitchIsOn = raw (proc, ParamIDs::pitchOn) > 0.5f;
    const juce::String pitchNow = pitchIsOn ? pitchPurpose (juce::roundToInt (raw (proc, ParamIDs::pitchMode)))
                                            : "Off - turn a knob to start";
    const bool both = std::abs (raw (proc, ParamIDs::pitch)) > 1.0e-6f && std::abs (raw (proc, ParamIDs::pitchCents)) > 1.0e-6f;
    const auto sum = both ? ml::semitonesToText (proc.getPitchSemitones()).replaceCharacter ('-', minus[0]) + " st" : juce::String();

    if (m != matchText || d != dcReadout || dOut != dcOutReadout || byp != bypassed || pitchNow != pitchText || sum != pitchSum || pitchIsOn != pitchLit)
    {
        pitchText = pitchNow;
        pitchSum = sum;
        pitchLit = pitchIsOn;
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
        theme::drawPanel (bgG, getLocalBounds().toFloat(), "GAIN / PITCH / PHASE / DC", theme::violet);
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
    g.drawText ("SEMITONES", semitonesLabel, juce::Justification::centred, false);
    g.drawText ("CENTS", centsLabel, juce::Justification::centred, false);
    caption (polarityCaption, "POLARITY");
    caption (phaseCaption, "PHASE OFFSET");
    caption (dcCaption, "DC OFFSET / FILTER");

    g.setFont (theme::label (10.0f));
    g.setColour (theme::dim);
    g.drawText ("APPLY TO", targetCaption, juce::Justification::centredLeft, true);

    // pitch: a hairline from its switch to the delay it needs, what the knobs add up to, a mark at every semitone and
    // every ten cents, what the algorithm is for
    if (! pitchLine.isEmpty())
    {
        const juce::String delay = juce::String (juce::roundToInt (AudioColorProcessor::pitchLatencyMs())) + " ms";
        const auto f = theme::label (9.5f), sumFont = theme::mono (12.0f);
        const float w = theme::textWidth (f, delay) + 2.0f;
        auto line = pitchLine.withTrimmedLeft (8.0f);
        g.setFont (f);
        g.setColour (pitchLit ? theme::good.withAlpha (0.85f) : theme::faint);
        g.drawText (delay, line.removeFromRight (w), juce::Justification::centredRight, false);
        line.removeFromRight (6.0f);
        if (pitchSum.isNotEmpty())
        {
            g.setFont (sumFont);
            g.setColour (pitchLit ? theme::good : theme::dim);
            g.drawText (pitchSum, line.removeFromLeft (theme::textWidth (sumFont, pitchSum) + 2.0f), juce::Justification::centredLeft, false);
            line.removeFromLeft (6.0f);
        }
        g.setColour (theme::edge);
        if (! line.isEmpty())
            g.fillRect (line.getX(), line.getCentreY(), line.getWidth(), 1.0f);

        for (auto* k : { &pitch, &cents })
        {
            const auto area = k->getBounds().toFloat().withTrimmedBottom ((float) k->getTextBoxHeight());
            const auto c = area.getCentre();
            const float ringR = juce::jmin (area.getWidth(), area.getHeight()) * 0.5f - 4.0f;
            const auto rotary = k->getRotaryParameters();
            const int marks = k == &pitch ? 12 : 10; // on either side of 0
            for (int i = -marks; i <= marks; ++i)
            {
                if (i == 0)
                    continue; // (the label is there, and 0 is easy to see)
                const float a = rotary.startAngleRadians + (rotary.endAngleRadians - rotary.startAngleRadians) * (float) (i + marks) / (float) (2 * marks);
                const juce::Point<float> dir (std::sin (a), -std::cos (a));
                const bool main = std::abs (i) == marks || (k == &cents && std::abs (i) == marks / 2);
                g.setColour (theme::good.withAlpha (main ? 0.6f : 0.28f));
                g.drawLine (juce::Line<float> (c + dir * (ringR + 5.0f), c + dir * (ringR + (main ? 9.0f : 7.5f))), 1.0f);
            }
        }
        g.setFont (theme::font (11.0f));
        g.setColour (pitchLit ? theme::dim.brighter (0.25f) : theme::faint.brighter (0.2f));
        g.drawFittedText (pitchText, pitchNote.toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
    }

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

    // ticks beside the phase ring: 90 and 270 (its caption is right above 0, the value box where 180 would be)
    if (! phaseKnobArea.isEmpty())
    {
        const auto c = phaseKnobArea.getCentre();
        const float ringR = juce::jmin (phaseKnobArea.getWidth(), phaseKnobArea.getHeight()) * 0.5f - 4.0f;
        g.setColour (theme::cyan.withAlpha (0.55f));
        for (int i : { 1, 3 })
        {
            const float a = juce::MathConstants<float>::halfPi * (float) i;
            const juce::Point<float> dir (std::sin (a), -std::cos (a));
            g.drawLine (juce::Line<float> (c + dir * (ringR + 6.0f), c + dir * (ringR + 10.0f)), 1.4f);
        }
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
