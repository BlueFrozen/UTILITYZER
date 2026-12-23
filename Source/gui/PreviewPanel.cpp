#include "PreviewPanel.h"

PreviewPanel::PreviewPanel (AudioColorProcessor& p)
    : proc (p),
      srcDelta (p, AudioColorProcessor::deltaSrc, "the sample-rate conversion"),
      bitsDelta (p, AudioColorProcessor::deltaBits, "the bit depth reduction and dither")
{
    setOpaque (true);
    addAndMakeVisible (srcDelta);
    addAndMakeVisible (bitsDelta);
    for (auto* b : { &srcOn, &bitsOn, &dither })
    {
        b->setClickingTogglesState (true);
        addAndMakeVisible (b);
    }
    srcOn.setColour (juce::TextButton::buttonOnColourId, theme::yellow);
    bitsOn.setColour (juce::TextButton::buttonOnColourId, theme::yellow);
    dither.setColour (juce::TextButton::buttonOnColourId, theme::cyan);
    help::tag (dither, "dither");
    help::tag (shape, "dither.shape");
    srcOn.setTooltip ("Hear the track converted to another sample rate and back, in real time");
    bitsOn.setTooltip ("Hear the track at another word length (fixed point, clips at 0 dBFS like an integer file)");
    dither.setTooltip ("Dither: turns quantisation distortion into a constant, benign noise floor. "
                       "Pick the algorithm (noise shaping) below");

    srcOnAtt = std::make_unique<ButtonAtt> (proc.apvts, ParamIDs::srcOn, srcOn);
    bitsOnAtt = std::make_unique<ButtonAtt> (proc.apvts, ParamIDs::bitsOn, bitsOn);
    ditherAtt = std::make_unique<ButtonAtt> (proc.apvts, ParamIDs::dither, dither);

    // item id = parameter index + 1; listed from cleanest to roughest
    srcMode.addItem ("Clean", 1);
    srcMode.addItem ("Stepped", 3);
    srcMode.addItem ("Raw", 2);
    srcMode.setTooltip ("Clean: a proper converter - exactly what a file at this rate sounds like on a good DAC (everything above "
                        "half the rate is gone, nothing else changes).  Stepped: each low-rate sample is held until the next one "
                        "(no output filter, like early samplers) - you hear the rate.  Raw: no filters at all, aliasing too");
    srcModeAtt = std::make_unique<juce::ParameterAttachment> (
        *proc.apvts.getParameter (ParamIDs::srcMode),
        [this] (float v) { srcMode.setSelectedId (juce::jlimit (0, 2, juce::roundToInt (v)) + 1, juce::dontSendNotification); },
        nullptr);
    srcMode.onChange = [this]
    {
        if (srcModeAtt != nullptr && srcMode.getSelectedId() > 0)
            srcModeAtt->setValueAsCompleteGesture ((float) (srcMode.getSelectedId() - 1));
    };
    srcModeAtt->sendInitialUpdate();
    addAndMakeVisible (srcMode);

    for (int i = 0; i < ml::BitDepthPreview::numShapes; ++i)
        shape.addItem (ml::BitDepthPreview::shapeName (i), i + 1);
    shape.setTooltip ("Dither algorithm. Flat TPDF: the safe standard.  RPDF: lighter, but its noise pumps.  "
                      "High-pass TPDF: TPDF leaning to the highs.  Basic / Optimized / Weighted: noise shaping "
                      "that moves the noise to where the ear is least sensitive (like the shaping modes of "
                      "mastering limiters).  Weighted 9-tap: classic psychoacoustic shaper (Wannamaker). "
                      "Use the BITS delta + DELTA GAIN to hear and compare them");
    shapeAtt = std::make_unique<ComboAtt> (proc.apvts, ParamIDs::ditherShape, shape);
    addAndMakeVisible (shape);

    for (auto* s : { &srcRate, &bitDepth })
    {
        s->setSliderStyle (juce::Slider::LinearHorizontal);
        s->setTextBoxStyle (juce::Slider::TextBoxRight, false, 92, 22);
        s->setColour (juce::Slider::trackColourId, theme::yellow);
        s->setColour (juce::Slider::textBoxTextColourId, theme::yellow);
        s->setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        s->setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        s->setMouseDragSensitivity (600);
        s->setVelocityModeParameters (0.35, 1, 0.0, true, juce::ModifierKeys::shiftModifier); // Shift = fine
        addAndMakeVisible (s);
    }
    srcRate.setTooltip ("Target sample rate: any value from 1 Hz to 192 kHz. Drag (Shift = fine), click the number to type "
                        "one (e.g. 44.1k, 37000, 250 Hz), or pick a standard rate with the arrow");
    bitDepth.setTooltip ("Word length: any value from 1 to 32 bits - fractions give the step sizes in between. Drag "
                         "(Shift = fine), click the number to type one, or pick a standard length with the arrow");
    srcRateAtt = std::make_unique<SliderAtt> (proc.apvts, ParamIDs::srcRate, srcRate);
    bitDepthAtt = std::make_unique<SliderAtt> (proc.apvts, ParamIDs::bitDepth, bitDepth);
    // typed values: an empty box or a word keeps the value (it used to give 1 Hz / 1 bit - full-scale
    // noise), "44,1k" and "13,5" read the comma as a decimal point
    srcRate.valueFromTextFunction = [this] (const juce::String& t) { return ml::PreviewRates::parse (t, srcRate.getValue()); };
    bitDepth.valueFromTextFunction = [this] (const juce::String& t) { return ml::PreviewBits::parse (t, bitDepth.getValue()); };

    srcStd.setTooltip ("Standard sample rates (and a few extremes)");
    bitsStd.setTooltip ("Standard word lengths");
    srcStd.onClick = [this] { showStandardValues (true); };
    bitsStd.onClick = [this] { showStandardValues (false); };
    for (auto* b : { &srcStd, &bitsStd })
    {
        b->getProperties().set ("keepCase", true);
        addAndMakeVisible (b);
    }
}

void PreviewPanel::showStandardValues (bool rates)
{
    auto* param = proc.apvts.getParameter (rates ? ParamIDs::srcRate : ParamIDs::bitDepth);
    if (param == nullptr)
        return;
    const double current = param->convertFrom0to1 (param->getValue());
    juce::PopupMenu m;
    m.setLookAndFeel (&getLookAndFeel());
    std::vector<double> values;
    auto add = [&] (double v, const juce::String& text)
    {
        values.push_back (v);
        m.addItem ((int) values.size(), text, true, std::abs (current - v) < 1.0e-3 * juce::jmax (1.0, v));
    };
    if (rates)
    {
        m.addSectionHeader ("Standard rates");
        for (int hz : ml::PreviewRates::standardHz)
            add (hz, ml::PreviewRates::format (hz));
        m.addSectionHeader ("Extremes");
        for (double hz : { 4000.0, 2000.0, 1000.0, 500.0, 100.0, 20.0, 1.0 })
            add (hz, ml::PreviewRates::format (hz));
    }
    else
    {
        m.addSectionHeader ("Word lengths");
        for (int b : ml::PreviewBits::standard)
            add (b, ml::PreviewBits::format (b));
    }

    juce::Component::SafePointer<PreviewPanel> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (rates ? &srcStd : &bitsStd),
                     [safe, rates, values] (int result)
                     {
                         if (safe == nullptr || result <= 0 || result > (int) values.size())
                             return;
                         if (auto* p = safe->proc.apvts.getParameter (rates ? ParamIDs::srcRate : ParamIDs::bitDepth))
                         {
                             p->beginChangeGesture();
                             p->setValueNotifyingHost (p->convertTo0to1 ((float) values[(size_t) result - 1]));
                             p->endChangeGesture();
                         }
                     });
}

void PreviewPanel::resized()
{
    auto r = getLocalBounds().reduced (14, 10);
    r.removeFromTop (24);

    auto row = r.removeFromTop (22);
    srcOn.setBounds (row.removeFromLeft (juce::jmin (112, row.getWidth() / 2)));
    srcDelta.setBounds (row.removeFromRight (34));
    row.removeFromRight (6);
    srcMode.setBounds (row.removeFromRight (72));
    r.removeFromTop (4);
    auto sliderRow = r.removeFromTop (22);
    srcStd.setBounds (sliderRow.removeFromRight (22));
    sliderRow.removeFromRight (2);
    srcRate.setBounds (sliderRow);
    srcStatusArea = r.removeFromTop (30).toFloat();
    r.removeFromTop (6);

    row = r.removeFromTop (22);
    bitsOn.setBounds (row.removeFromLeft (juce::jmin (112, row.getWidth() / 2)));
    bitsDelta.setBounds (row.removeFromRight (34));
    row.removeFromRight (6);
    dither.setBounds (row.removeFromRight (72));
    r.removeFromTop (4);
    sliderRow = r.removeFromTop (22);
    bitsStd.setBounds (sliderRow.removeFromRight (22));
    sliderRow.removeFromRight (2);
    bitDepth.setBounds (sliderRow);
    r.removeFromTop (5);
    row = r.removeFromTop (22);
    shapeCaption = row.removeFromLeft (56).toFloat();
    shape.setBounds (row);
    r.removeFromTop (3);
    bitStatusArea = r.removeFromTop (44).toFloat();
    peakArea = r.toFloat();
}

juce::String PreviewPanel::getHelpId (juce::Point<int> p)
{
    const auto pf = p.toFloat();
    if (shapeCaption.contains (pf) || bitStatusArea.contains (pf) || shape.getBounds().contains (p))
        return "dither.shape";
    return p.y >= bitsOn.getY() - 4 ? "bits" : "src";
}

juce::String PreviewPanel::describeShape (const ml::BitDepthPreview& bp, int s, bool withDither)
{
    if (! withDither)
        return "No dither: plain rounding - on fades and quiet passages the error becomes distortion.";

    const double mid = bp.bandErrorDb (s, 1000.0, 6000.0, true);
    const double total = bp.bandErrorDb (s, 0.0, 0.5 * bp.getSampleRate(), true);
    auto db = [] (double v)
    {
        const double r = std::round (v * 10.0) / 10.0;
        return (r > 0.0 ? "+" : "") + theme::num (r, std::abs (r) < 10.0 ? 1 : 0) + " dB";
    };
    switch (s)
    {
        case ml::BitDepthPreview::flatTpdf:     return "Flat TPDF: even, signal-independent noise. The safe default.";
        case ml::BitDepthPreview::rpdf:         return "RPDF: " + db (total) + " quieter than TPDF, but the noise level pumps with the music.";
        case ml::BitDepthPreview::highpassTpdf: return "High-pass TPDF: TPDF-safe, its noise leans to the highs (" + db (mid) + " at 1-6 kHz).";
        case ml::BitDepthPreview::basic:        return "Basic: " + db (mid) + " at 1-6 kHz, a little more noise above 6 kHz.";
        case ml::BitDepthPreview::optimized:    return "Optimized: " + db (mid) + " at 1-6 kHz, pushes the noise hard above 10 kHz.";
        case ml::BitDepthPreview::weighted:     return "Weighted: follows the ear (" + db (mid) + " at 1-6 kHz, " + db (total) + " in total). For 44.1/48 kHz.";
        case ml::BitDepthPreview::weighted9:    return "Weighted 9-tap: classic psychoacoustic shaper, " + db (mid) + " at 1-6 kHz.";
        default: break;
    }
    return {};
}

void PreviewPanel::refresh()
{
    const double session = proc.getAnalysisRate();
    const double target = proc.apvts.getRawParameterValue (ParamIDs::srcRate)->load();
    const int srcModeIndex = juce::jlimit (0, 2, juce::roundToInt (proc.apvts.getRawParameterValue (ParamIDs::srcMode)->load()));
    const bool raw = srcModeIndex == ml::SampleRatePreview::raw;
    const bool stepped = srcModeIndex == ml::SampleRatePreview::stepped;
    const bool srcEnabled = proc.apvts.getRawParameterValue (ParamIDs::srcOn)->load() > 0.5f;
    const bool bitsEnabled = proc.apvts.getRawParameterValue (ParamIDs::bitsOn)->load() > 0.5f;

    const auto targetText = ml::PreviewRates::format (target);
    const auto sessionText = theme::formatHz (session);
    const auto path = ml::SampleRatePreview::pathFor (target, srcModeIndex, session);
    const auto delayText = path == ml::SampleRatePreview::sincPath
                               ? " +" + juce::String (1000.0 * ml::SampleRatePreview::sincDelay / juce::jmax (1.0, session), 1) + " ms while on."
                               : juce::String();
    if (path == ml::SampleRatePreview::transparentPath)
        srcStatus = "At/above the " + sessionText + " session rate: nothing exists above "
                    + theme::formatHz (session * 0.5) + " to keep, so it sounds identical.";
    else if (raw)
        srcStatus = "Raw: held at " + targetText + ", no filters - content above " + ml::PreviewRates::format (target * 0.5)
                    + " folds back as aliasing, and the steps add images.";
    else if (stepped)
        srcStatus = "Stepped: sampled cleanly at " + targetText + ", each sample held until the next (no output filter) - "
                    + "the steps add images above " + ml::PreviewRates::format (target * 0.5) + "." + delayText;
    else if (target < 40.0)
        srcStatus = "Clean at " + targetText + ": only content below " + ml::PreviewRates::format (0.4535 * target)
                    + " survives - silence to the ear. STEPPED or RAW let you hear the rate.";
    else
        srcStatus = "Clean " + targetText + ": like a file at this rate on a good DAC - everything above "
                    + ml::PreviewRates::format (0.4535 * target) + " is gone, nothing else changes." + delayText;
    if (! srcEnabled)
        srcStatus = "Off.  " + srcStatus;

    const double bits = proc.apvts.getRawParameterValue (ParamIDs::bitDepth)->load();
    const bool dith = proc.apvts.getRawParameterValue (ParamIDs::dither)->load() > 0.5f;
    const int shapeIndex = juce::jlimit (0, ml::BitDepthPreview::numShapes - 1,
                                         (int) proc.apvts.getRawParameterValue (ParamIDs::ditherShape)->load());
    // what the word length does, in plain terms: the error it adds and how far under the music that sits
    // (the reason 16-24 bits sound identical on a loud master and 8 bits only hiss in the quiet parts)
    const double snapped = ml::PreviewBits::snap (bits);
    const double lsb = std::exp2 (1.0 - snapped);
    const auto& algorithms = theory.at (session);
    double errRms = dith ? 0.5 * lsb : lsb / std::sqrt (12.0); // TPDF: LSB^2/12 + LSB^2/6;  rounding: LSB^2/12
    if (dith) // shaped noise: judge it where the ear is most sensitive (1-6 kHz)
        errRms *= std::pow (10.0, algorithms.bandErrorDb (shapeIndex, 1000.0, 6000.0, true) / 20.0);
    const double errDb = 20.0 * std::log10 (errRms);
    const double levels = std::floor (std::exp2 (snapped - 1.0)) + std::ceil (std::exp2 (snapped - 1.0));
    juce::String what = ml::PreviewBits::format (snapped) + ": " + juce::String ((juce::int64) juce::jmax (3.0, levels)) + " levels. "
                        + (dith ? "Hiss" : "Rounding error (distortion)") + " at " + theme::num (errDb, 0) + " dBFS";
    const double mix = proc.getLoudness().getShortTerm();
    if (mix > -70.0)
    {
        const double margin = mix - (errDb + 5.9); // white error, K-weighted, both channels -> LUFS
        const char* verdict = margin >= 75.0 ? "below hearing"
                              : margin >= 55.0 ? "only in silence and fades"
                              : margin >= 35.0 ? "audible in quiet parts"
                              : margin >= 18.0 ? "clearly audible"
                                               : "as loud as the music";
        what << ", " << theme::num (margin, 0) << " dB under the mix: " << verdict << ".";
    }
    else
    {
        what << ".";
    }
    bitStatus = what + "  " + describeShape (algorithms, shapeIndex, dith);
    if (! bitsEnabled)
        bitStatus = "Off.  " + bitStatus;
    shape.setAlpha (dith ? 1.0f : 0.45f);
    srcRate.setColour (juce::Slider::textBoxTextColourId, srcEnabled ? theme::yellow : theme::dim);
    bitDepth.setColour (juce::Slider::textBoxTextColourId, bitsEnabled ? theme::yellow : theme::dim);

    previewPeak = proc.getPreviewTruePeakDb();
    if (proc.getAndClearPreviewClip())
        clipUntil = juce::Time::getMillisecondCounterHiRes() * 0.001 + 1.5;

    repaint();
}

void PreviewPanel::paint (juce::Graphics& g)
{
    background.draw (g, getLocalBounds(), [this] (juce::Graphics& bgG) { theme::drawPanel (bgG, getLocalBounds().toFloat(), "FORMAT PREVIEW", theme::yellow); });

    g.setFont (theme::font (11.5f));
    g.setColour (theme::dim);
    g.drawFittedText (srcStatus, srcStatusArea.toNearestInt(), juce::Justification::topLeft, 2, 0.9f);
    g.drawFittedText (bitStatus, bitStatusArea.toNearestInt(), juce::Justification::topLeft, 3, 0.9f);

    g.setFont (theme::label (10.0f));
    g.setColour (dither.getToggleState() ? theme::dim : theme::faint);
    g.drawText ("SHAPE", shapeCaption, juce::Justification::centredLeft);

    auto r = peakArea;
    if (r.getHeight() < 14.0f)
        return;
    const bool active = proc.isPreviewActive();
    g.setFont (theme::label (10.0f));
    g.setColour (theme::dim);
    g.drawText ("PEAK AFTER CONVERSION", r.removeFromTop (16.0f), juce::Justification::centredLeft);
    g.setFont (theme::mono (17.0f));
    g.setColour (! active ? theme::faint : previewPeak > -1.0f ? theme::bad : previewPeak > -2.0f ? theme::yellow : theme::text);
    const auto line = r.removeFromTop (20.0f);
    g.drawText (active ? theme::formatDb (previewPeak, 1, "dBTP") : juce::String ("-"), line, juce::Justification::centredLeft);

    if (juce::Time::getMillisecondCounterHiRes() * 0.001 < clipUntil)
        theme::tag (g, line.withLeft (line.getRight() - 58.0f).reduced (0.0f, 2.0f), "CLIP", theme::bad, true);
}
