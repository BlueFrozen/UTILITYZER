#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "gui/UIState.h"
#include <limits>

namespace
{
constexpr float defaultCrossovers[ml::BandSplitter::maxCrossovers] = { 60.0f, 200.0f, 800.0f, 3000.0f, 9000.0f };

juce::NormalisableRange<float> logRange (float lo, float hi)
{
    juce::NormalisableRange<float> r (lo, hi);
    r.setSkewForCentre (std::sqrt (lo * hi));
    return r;
}

/** A knob from -limit to +limit with so many steps to a unit, each step exactly the number it says. JUCE counts
    the steps from the start of the range, and where a multiply-add is one operation (Apple Silicon) 0 dB came
    out as 0.0000004 dB. */
juce::NormalisableRange<float> exactRange (float limit, float stepsPerUnit)
{
    juce::NormalisableRange<float> r (
        -limit, limit,
        [] (float start, float end, float t) { return start + (end - start) * t; },
        [] (float start, float end, float v) { return (v - start) / (end - start); },
        [stepsPerUnit] (float start, float end, float v)
        {
            const float steps = std::round (juce::jlimit (start, end, v) * stepsPerUnit);
            return steps == 0.0f ? 0.0f : steps / stepsPerUnit; // (never -0)
        });
    r.interval = 1.0f / stepsPerUnit; // the step of the mouse wheel and the arrow keys
    return r;
}

juce::NormalisableRange<float> gainRange()  { return exactRange (24.0f, 10.0f); }
juce::NormalisableRange<float> pitchRange() { return exactRange (ml::PitchShifter::maxSemitones, 100.0f); } // (whole ones by hand, glides by automation)
juce::NormalisableRange<float> centsRange() { return exactRange (ml::PitchShifter::maxCents, 10.0f); }

juce::String hzToText (float v, int)
{
    return v >= 1000.0f ? juce::String (v / 1000.0f, 2) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz";
}

/** Typed frequencies ("1.5k", "1,5 kHz", "800"); text without a number gives the default, not 20 Hz. */
std::function<float (const juce::String&)> textToHz (float defaultHz)
{
    return [defaultHz] (const juce::String& t) { return (float) ml::parseHz (t, defaultHz); };
}

/** Typed numbers in the host's own fields: a decimal comma reads as one ("1,5" = 1.5, not 15), and
    text without a number gives the default instead of 0. */
std::function<float (const juce::String&)> textToNumber (float defaultValue)
{
    return [defaultValue] (const juce::String& t) { return (float) ml::parseNumber (t).value_or ((double) defaultValue); };
}

// Listen matrix rows: outL = a*L + b*R, outR = c*L + d*R
constexpr float listenMatrix[5][4] = {
    { 1.0f, 0.0f, 0.0f, 1.0f },   // Stereo
    { 1.0f, 0.0f, 0.0f, 0.0f },   // Left only: the left channel on the left speaker, right speaker silent
    { 0.0f, 0.0f, 0.0f, 1.0f },   // Right only: the right channel on the right speaker, left speaker silent
    { 0.5f, 0.5f, 0.5f, 0.5f },   // Mid
    { 0.5f, -0.5f, 0.5f, -0.5f }, // Side
};
} // namespace

AudioColorProcessor::AudioColorProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    pListen     = apvts.getRawParameterValue (ParamIDs::listenMode);
    pNumBands   = apvts.getRawParameterValue (ParamIDs::numBands);
    pBassCutoff = apvts.getRawParameterValue (ParamIDs::bassCutoff);
    pBassSlope  = apvts.getRawParameterValue (ParamIDs::bassSlope);
    pBassListen = apvts.getRawParameterValue (ParamIDs::bassListen);
    pSrcOn      = apvts.getRawParameterValue (ParamIDs::srcOn);
    pSrcRate    = apvts.getRawParameterValue (ParamIDs::srcRate);
    pSrcMode    = apvts.getRawParameterValue (ParamIDs::srcMode);
    pBitsOn     = apvts.getRawParameterValue (ParamIDs::bitsOn);
    pBitDepth   = apvts.getRawParameterValue (ParamIDs::bitDepth);
    pDither     = apvts.getRawParameterValue (ParamIDs::dither);
    pUtilBypass = apvts.getRawParameterValue (ParamIDs::utilBypass);
    pPitch      = apvts.getRawParameterValue (ParamIDs::pitch);
    pPitchCents = apvts.getRawParameterValue (ParamIDs::pitchCents);
    pPitchOn    = apvts.getRawParameterValue (ParamIDs::pitchOn);
    pPitchMode  = apvts.getRawParameterValue (ParamIDs::pitchMode);
    pGain       = apvts.getRawParameterValue (ParamIDs::gain);
    pInputGain  = apvts.getRawParameterValue (ParamIDs::inputGain);
    pInvertL    = apvts.getRawParameterValue (ParamIDs::invertL);
    pInvertR    = apvts.getRawParameterValue (ParamIDs::invertR);
    pPhaseRotate = apvts.getRawParameterValue (ParamIDs::phaseRotate);
    pPhaseTarget = apvts.getRawParameterValue (ParamIDs::phaseTarget);
    pWidthBands = apvts.getRawParameterValue (ParamIDs::widthBands);
    pDcFilter   = apvts.getRawParameterValue (ParamIDs::dcFilter);
    pDcOffset   = apvts.getRawParameterValue (ParamIDs::dcOffset);
    pGainMatch  = apvts.getRawParameterValue (ParamIDs::gainMatch);
    pDeltaStage = apvts.getRawParameterValue (ParamIDs::deltaStage);
    pDeltaGain  = apvts.getRawParameterValue (ParamIDs::deltaGain);
    pDitherShape = apvts.getRawParameterValue (ParamIDs::ditherShape);
    for (int k = 0; k < ml::BandSplitter::maxCrossovers; ++k)
        pWidthXover[(size_t) k] = apvts.getRawParameterValue (ParamIDs::widthXover (k));
    for (int b = 0; b < ml::BandSplitter::maxBands; ++b)
        pWidth[(size_t) b] = apvts.getRawParameterValue (ParamIDs::width (b));

    for (int k = 0; k < ml::BandSplitter::maxCrossovers; ++k)
        pXover[(size_t) k] = apvts.getRawParameterValue (ParamIDs::xover (k));

    for (int b = 0; b < ml::BandSplitter::maxBands; ++b)
    {
        pSolo[(size_t) b] = apvts.getRawParameterValue (ParamIDs::solo (b));
        pMute[(size_t) b] = apvts.getRawParameterValue (ParamIDs::mute (b));
        pWidthSolo[(size_t) b] = apvts.getRawParameterValue (ParamIDs::widthSolo (b));
        pWidthMute[(size_t) b] = apvts.getRawParameterValue (ParamIDs::widthMute (b));
    }

    gainLink.input = apvts.getParameter (ParamIDs::inputGain);
    gainLink.output = apvts.getParameter (ParamIDs::gain);
    gainLink.unity = apvts.getParameter (ParamIDs::gainMatch);
    for (auto* prm : { gainLink.input, gainLink.output, gainLink.unity })
        prm->addListener (&gainLink);
    for (auto* prm : getParameters())
        prm->addListener (&openGestures);
    apvts.getParameter (ParamIDs::pitchOn)->addListener (&pitchSwitch);

    ui::ensureDefaults (uiState);
}

AudioColorProcessor::~AudioColorProcessor()
{
    for (auto* prm : { gainLink.input, gainLink.output, gainLink.unity })
        prm->removeListener (&gainLink);
    for (auto* prm : getParameters())
        prm->removeListener (&openGestures);
    apvts.getParameter (ParamIDs::pitchOn)->removeListener (&pitchSwitch);
}

namespace
{
thread_local int gainLinkDepth = 0; // > 0 while the link itself moves a knob (on this thread)
}

namespace
{
float counterValue (juce::RangedAudioParameter& from, juce::RangedAudioParameter& to)
{
    const float db = from.convertFrom0to1 (from.getValue());
    return to.convertTo0to1 (to.getNormalisableRange().snapToLegalValue (-db));
}
} // namespace

void AudioColorProcessor::GainLink::counterMove (juce::RangedAudioParameter& from, juce::RangedAudioParameter& to)
{
    const float want = counterValue (from, to);
    if (std::abs (to.getValue() - want) < 1.0e-7f)
        return;
    ++gainLinkDepth;
    to.setValueNotifyingHost (want);
    --gainLinkDepth;
}

// The callbacks run on whichever thread changed the parameter (the message thread, or the audio thread
// for automation) and inside JUCE's lock on it: they only record, never touch the other knob.
void AudioColorProcessor::GainLink::parameterValueChanged (int index, float newValue)
{
    if (gainLinkDepth > 0 || loading.load())
        return;
    if (index == unity->getParameterIndex())
    {
        switchedOn.store (newValue > 0.5f);
        if (newValue <= 0.5f)
            movedLast.store (-1);
    }
    else if (unity->getValue() < 0.5f)
        return;
    else if (index == input->getParameterIndex())
        movedLast.store (0);
    else if (index == output->getParameterIndex())
        movedLast.store (1);
    else
        return;
    triggerAsyncUpdate();
}

void AudioColorProcessor::GainLink::parameterGestureChanged (int index, bool starting)
{
    if (gainLinkDepth > 0)
        return;
    const int side = index == input->getParameterIndex() ? 0 : index == output->getParameterIndex() ? 1 : -1;
    if (side < 0)
        return;
    touching[(size_t) side].store (starting);
    triggerAsyncUpdate();
}

void AudioColorProcessor::OpenGestures::parameterGestureChanged (int index, bool starting)
{
    if (gainLinkDepth > 0) // the link's own: it lets go of them itself
        return;
    if (starting)
        held.add (index);
    else
        held.removeFirstMatchingValue (index);
}

void AudioColorProcessor::endOpenGestures()
{
    const auto held = openGestures.held; // (ending them takes them out)
    for (int index : held)
        if (auto* prm = getParameters()[index])
            prm->endChangeGesture();
    gainLink.flush();
}

void AudioColorProcessor::GainLink::applyPending()
{
    const bool on = unity->getValue() > 0.5f;
    ++gainLinkDepth; // the link's own moves and gestures don't count as the user's

    // a knob is being turned: the host records the other one too, as a gesture of its own
    for (size_t side : { (size_t) 0, (size_t) 1 })
        if (on && touching[side].load() && ! mirrored[side] && ! touching[1 - side].load())
        {
            mirrored[side] = true;
            (side == 0 ? output : input)->beginChangeGesture();
        }

    // the other knob takes minus the one that moved (switching on: the output takes minus the input)
    auto follow = [this] (int src)
    {
        auto& from = src == 0 ? *input : *output;
        auto& to = src == 0 ? *output : *input;
        if (std::abs (to.getValue() - counterValue (from, to)) < 1.0e-7f)
            return;
        // inside a gesture already (the one mirrored from the moving knob, or the user holding this knob)?
        const bool inGesture = mirrored[(size_t) src] || touching[(size_t) (1 - src)].load();
        if (! inGesture)
            to.beginChangeGesture(); // as one change for the host
        counterMove (from, to);
        if (! inGesture)
            to.endChangeGesture();
    };
    // a knob moved since UNITY went on (moves only count while it is on) wins over the switching on itself
    const bool switched = switchedOn.exchange (false);
    const int moved = movedLast.exchange (-1);
    if (on && moved >= 0)
        follow (moved);
    else if (on && switched)
        follow (0);

    // the turning ended (or UNITY went off): close what the link opened
    for (size_t side : { (size_t) 0, (size_t) 1 })
        if (mirrored[side] && (! on || ! touching[side].load()))
        {
            mirrored[side] = false;
            (side == 0 ? output : input)->endChangeGesture();
        }

    --gainLinkDepth;
}

bool AudioColorProcessor::cancelWhenAllOn (juce::String (*paramId) (int), int count)
{
    count = juce::jlimit (1, ml::BandSplitter::maxBands, count);
    for (int b = 0; b < count; ++b)
        if (apvts.getRawParameterValue (paramId (b))->load() < 0.5f)
            return false;
    for (int b = 0; b < ml::BandSplitter::maxBands; ++b)
        if (auto* prm = apvts.getParameter (paramId (b)); prm != nullptr && prm->getValue() > 0.5f)
        {
            prm->beginChangeGesture();
            prm->setValueNotifyingHost (0.0f);
            prm->endChangeGesture();
        }
    return true;
}

juce::AudioProcessorValueTreeState::ParameterLayout AudioColorProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::listenMode, 1 }, "Listen",
                                                        StringArray { "Stereo", "Left", "Right", "Mid", "Side" }, 0));

    layout.add (std::make_unique<AudioParameterInt> (ParameterID { ParamIDs::numBands, 1 }, "Bands", 1, 6, 6));

    for (int k = 0; k < ml::BandSplitter::maxCrossovers; ++k)
        layout.add (std::make_unique<AudioParameterFloat> (
            ParameterID { ParamIDs::xover (k), 1 }, "Crossover " + String (k + 1), logRange (20.0f, 20000.0f),
            defaultCrossovers[k],
            AudioParameterFloatAttributes().withStringFromValueFunction (hzToText).withValueFromStringFunction (textToHz (defaultCrossovers[k]))));

    for (int b = 0; b < ml::BandSplitter::maxBands; ++b)
    {
        layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::solo (b), 1 }, "Band " + String (b + 1) + " Solo", false));
        layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::mute (b), 1 }, "Band " + String (b + 1) + " Mute", false));
    }

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { ParamIDs::bassCutoff, 1 }, "Bass Cutoff", logRange (20.0f, 800.0f), 120.0f,
        AudioParameterFloatAttributes().withStringFromValueFunction (hzToText).withValueFromStringFunction (textToHz (120.0f))));

    StringArray slopes;
    for (int i = 0; i < ml::BassSlope::numChoices; ++i)
        slopes.add (ml::BassSlope::name (i));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::bassSlope, 1 }, "Bass Slope", slopes, 3));

    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::bassListen, 1 }, "Bass Listen", false));

    // ---- Format preview ----
    // sample rate: any value 1 Hz - 192 kHz on a logarithmic slider; word length: 1 - 32 bits, continuous
    NormalisableRange<float> rateRange (
        (float) ml::PreviewRates::minHz, (float) ml::PreviewRates::maxHz,
        [] (float start, float end, float t) { return start * std::pow (end / start, t); },
        [] (float start, float end, float v) { return std::log (v / start) / std::log (end / start); });
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::srcOn, 1 }, "SRC Preview", false));
    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { ParamIDs::srcRate, 1 }, "SRC Rate", rateRange, (float) ml::PreviewRates::defaultHz,
        AudioParameterFloatAttributes()
            .withStringFromValueFunction ([] (float v, int) { return ml::PreviewRates::format (v); })
            .withValueFromStringFunction ([] (const String& t) { return (float) ml::PreviewRates::parse (t); })));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::srcMode, 1 }, "SRC Converter",
                                                        StringArray { "Clean", "Raw", "Stepped" }, 0));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::bitsOn, 1 }, "Bit Depth Preview", false));
    // word length on a logarithmic slider too: the audible changes on a master happen below ~12 bits,
    // so 1-8 bits get 60 % of the travel (1, 2, 4, 8, 16, 32 bits evenly spaced)
    NormalisableRange<float> bitsRange (
        (float) ml::PreviewBits::minBits, (float) ml::PreviewBits::maxBits,
        [] (float start, float end, float t) { return start * std::pow (end / start, t); },
        [] (float start, float end, float v) { return std::log (v / start) / std::log (end / start); });
    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { ParamIDs::bitDepth, 1 }, "Bit Depth", bitsRange, (float) ml::PreviewBits::defaultBits,
        AudioParameterFloatAttributes()
            .withStringFromValueFunction ([] (float v, int) { return ml::PreviewBits::format (v); })
            .withValueFromStringFunction ([] (const String& t) { return (float) ml::PreviewBits::parse (t); })));
    // off until asked for: a plug-in that opens with DITHER lit looks as if it adds noise to the master
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::dither, 1 }, "Dither", false));

    // ---- Utility ----
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::utilBypass, 1 }, "Utility Bypass", false));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::pitch, 1 }, "Pitch", pitchRange(), 0.0f,
                                                       AudioParameterFloatAttributes().withLabel ("st")
                                                           .withStringFromValueFunction ([] (float v, int) { return ml::semitonesToText (v); })
                                                           .withValueFromStringFunction ([] (const String& t) { return (float) ml::parseSemitones (t).value_or (0.0); })));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::pitchCents, 1 }, "Pitch Cents", centsRange(), 0.0f,
                                                       AudioParameterFloatAttributes().withLabel ("ct")
                                                           .withStringFromValueFunction ([] (float v, int) { return ml::centsToText (v); })
                                                           .withValueFromStringFunction ([] (const String& t) { return (float) ml::parseCents (t).value_or (0.0); })));
    // (switching it changes the latency, and the host stops and starts the plug-in for that: nothing to automate)
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::pitchOn, 1 }, "Pitch On", false,
                                                      AudioParameterBoolAttributes().withAutomatable (false)));
    {
        StringArray modes;
        for (int i = 0; i < ml::PitchShifter::numModes; ++i)
            modes.add (ml::PitchShifter::modeName (i));
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::pitchMode, 1 }, "Pitch Algorithm", modes, (int) ml::PitchShifter::modern));
    }
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::gain, 1 }, "Gain", gainRange(), 0.0f,
                                                       AudioParameterFloatAttributes().withLabel ("dB").withValueFromStringFunction (textToNumber (0.0f))));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::inputGain, 2 }, "Input Gain", gainRange(), 0.0f,
                                                       AudioParameterFloatAttributes().withLabel ("dB").withValueFromStringFunction (textToNumber (0.0f))));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::invertL, 1 }, "Invert Left", false));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::invertR, 1 }, "Invert Right", false));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::phaseRotate, 1 }, "Phase Rotation",
                                                       NormalisableRange<float> (0.0f, 360.0f, 1.0f), 0.0f,
                                                       AudioParameterFloatAttributes().withLabel (String (CharPointer_UTF8 ("\xc2\xb0")))
                                                           .withValueFromStringFunction ([] (const String& t)
                                                           {
                                                               // -90 = 270: the same rotation, the other way round
                                                               double v = ml::parseNumber (t).value_or (0.0);
                                                               if (v < 0.0 || v > 360.0)
                                                                   v -= 360.0 * std::floor (v / 360.0);
                                                               return (float) v;
                                                           })));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::phaseTarget, 1 }, "Phase Target",
                                                        StringArray { "Both", "Left", "Right" }, 0));
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { ParamIDs::widthBands, 1 }, "Width Bands", 1, 6, 4));
    constexpr float widthXoverDefaults[ml::BandSplitter::maxCrossovers] = { 120.0f, 600.0f, 3000.0f, 8000.0f, 14000.0f };
    for (int k = 0; k < ml::BandSplitter::maxCrossovers; ++k)
        layout.add (std::make_unique<AudioParameterFloat> (
            ParameterID { ParamIDs::widthXover (k), 1 }, "Width Crossover " + String (k + 1), logRange (20.0f, 20000.0f),
            widthXoverDefaults[k],
            AudioParameterFloatAttributes().withStringFromValueFunction (hzToText).withValueFromStringFunction (textToHz (widthXoverDefaults[k]))));
    for (int b = 0; b < ml::BandSplitter::maxBands; ++b)
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::width (b), 1 }, "Width Band " + String (b + 1),
                                                           NormalisableRange<float> (0.0f, 200.0f, 1.0f), 100.0f,
                                                           AudioParameterFloatAttributes().withLabel ("%").withValueFromStringFunction ([] (const String& t)
                                                           {
                                                               return t.containsIgnoreCase ("mono") ? 0.0f : (float) std::abs (ml::parseNumber (t).value_or (100.0));
                                                           })));
    for (int b = 0; b < ml::BandSplitter::maxBands; ++b)
    {
        layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::widthSolo (b), 1 },
                                                          "Width Band " + String (b + 1) + " Solo", false));
        layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::widthMute (b), 1 },
                                                          "Width Band " + String (b + 1) + " Mute", false));
    }

    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::gainMatch, 1 }, "Unity Gain", false));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::dcFilter, 1 }, "DC Filter", false));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::dcOffset, 1 }, "DC Offset",
                                                       NormalisableRange<float> (-25.0f, 25.0f, 0.0f, 0.3f, true), 0.0f,
                                                       AudioParameterFloatAttributes().withLabel ("%").withValueFromStringFunction (textToNumber (0.0f))));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::deltaStage, 1 }, "Delta",
                                                        AudioColorProcessor::deltaNames(), 0));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::deltaGain, 1 }, "Delta Gain",
                                                       NormalisableRange<float> (0.0f, maxDeltaGainDb, 0.5f), 0.0f,
                                                       AudioParameterFloatAttributes().withLabel ("dB").withValueFromStringFunction (textToNumber (0.0f))));
    {
        StringArray shapes;
        for (int i = 0; i < ml::BitDepthPreview::numShapes; ++i)
            shapes.add (ml::BitDepthPreview::shapeName (i));
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::ditherShape, 1 }, "Dither Shape", shapes, 0));
    }

    return layout;
}

bool AudioColorProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

void AudioColorProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    maxBlockSize = juce::jmax (32, samplesPerBlock);
    analysisRate.store (sampleRate);

    loudness.prepare (sampleRate);
    truePeak.reset();
    stereo.prepare (sampleRate);
    bands.prepare (sampleRate, maxBlockSize);
    widthMonitor.prepare (sampleRate, maxBlockSize);
    coach.prepare (sampleRate, maxBlockSize);
    keyDetector.prepare (sampleRate);
    bassImpact.prepare (sampleRate);
    refImpact.prepare (sampleRate);
    refPlayer.prepare (sampleRate);
    refBuffer.setSize (2, maxBlockSize, false, true, true);
    abMix.reset (sampleRate, 0.03);
    abMix.setCurrentAndTargetValue (0.0f);
    abGain.reset (sampleRate, 0.6);
    abGain.setCurrentAndTargetValue (1.0f);
    abLimiter = 1.0f;
    abLimiterRelease = (float) std::exp (-1.0 / (0.08 * sampleRate));
    abWasB = false;
    wetBuffer.setSize (2, maxBlockSize, false, true, true);
    dryBuffer.setSize (2, maxBlockSize, false, true, true);

    utility.prepare (sampleRate, maxBlockSize, pPitchOn->load() > 0.5f);
    updateLatency();
    bitPreview.prepare (sampleRate);
    deltaBuffer.setSize (2, maxBlockSize, false, true, true);
    srcRefBuffer.setSize (2, maxBlockSize, false, true, true);
    srcWarmup = 0;
    deltaMix.reset (sampleRate, 0.03);
    deltaMix.setCurrentAndTargetValue (0.0f);
    deltaPlaying = 0;
    activeDelta.store (0);
    deltaLimiterGain = 1.0f;
    deltaLimiterRelease = (float) std::exp (-1.0 / (0.15 * sampleRate));
    deltaRmsCoeff = 1.0 - std::exp (-1.0 / (0.3 * sampleRate));
    deltaMeanSquare = 0.0;
    srcPreview.prepare (sampleRate);
    activeSrcHz = (double) pSrcRate->load();
    activeSrcMode = (int) pSrcMode->load();
    srcPreview.configure (activeSrcHz, activeSrcMode);
    srcDelay.store (srcPreview.getDelaySamples());
    srcTransparent.store (srcPreview.isTransparent());
    srcMix.reset (sampleRate, 0.02);
    srcFade.reset (sampleRate, 0.006);
    srcMix.setCurrentAndTargetValue (pSrcOn->load() > 0.5f ? 1.0f : 0.0f);
    srcFade.setCurrentAndTargetValue (1.0f);
    srcWasRunning = false;
    previewTP.reset();

    auditionMix.reset (sampleRate, 0.02);
    for (auto& g : bandGains) g.reset (sampleRate, 0.01);
    for (auto& m : matrix) m.reset (sampleRate, 0.01);
    bassListenMix.reset (sampleRate, 0.01);

    const int mode = juce::jlimit (0, 4, (int) pListen->load());
    for (int i = 0; i < 4; ++i)
        matrix[(size_t) i].setCurrentAndTargetValue (listenMatrix[mode][i]);
    auditionMix.setCurrentAndTargetValue (0.0f);
    for (auto& g : bandGains) g.setCurrentAndTargetValue (1.0f);
    widthAuditionMix.reset (sampleRate, 0.02);
    widthAuditionMix.setCurrentAndTargetValue (0.0f);
    for (auto& g : widthAuditionGains)
    {
        g.reset (sampleRate, 0.01);
        g.setCurrentAndTargetValue (1.0f);
    }
    bassListenMix.setCurrentAndTargetValue (pBassListen->load() > 0.5f ? 1.0f : 0.0f);

    bassListenFilter.setup (sampleRate, pBassCutoff->load(), ml::BassSlope::toOrder ((int) pBassSlope->load()));
    bassListenFilter.reset();

    updateBandLayout();
    resetGeneration.fetch_add (1);
}

void AudioColorProcessor::updateLatency()
{
    const double rate = getSampleRate() > 0.0 ? getSampleRate() : analysisRate.load();
    setLatencySamples (pPitchOn->load() > 0.5f ? ml::PitchShifter::latencyFor (rate) : 0);
}

void AudioColorProcessor::updateBandLayout()
{
    float req[ml::BandSplitter::maxCrossovers];
    for (int k = 0; k < ml::BandSplitter::maxCrossovers; ++k)
        req[k] = pXover[(size_t) k]->load();
    bands.setLayout ((int) pNumBands->load(), req);
}

void AudioColorProcessor::performReset()
{
    loudness.resetAll();
    truePeak.resetMax();
    stereo.resetMax();
    coach.reset();
    keyDetector.reset();
    bassImpact.reset();
    refImpact.reset();
    previewTP.resetMax();
    resetGeneration.fetch_add (1);
}

void AudioColorProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    if (resetRequested.exchange (false))
        performReset();
    repairParameters();

    const int total = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();

    for (int ch = numIn; ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, total);

    if (total == 0 || buffer.getNumChannels() == 0)
        return;

    // a NaN / Inf / absurd sample from a plug-in upstream must not stay in our filters for good
    for (int ch = 0; ch < juce::jmin (numIn, buffer.getNumChannels()); ++ch)
        ml::sanitise (buffer.getWritePointer (ch), total);

    const bool mono = numIn < 2 || buffer.getNumChannels() < 2;
    monoInput.store (mono);

    // ---- Parameter targets (block rate) ----
    updateBandLayout();
    bassListenFilter.setup (getSampleRate() > 0 ? getSampleRate() : analysisRate.load(),
                            pBassCutoff->load(), ml::BassSlope::toOrder ((int) pBassSlope->load()));

    const int mode = juce::jlimit (0, 4, (int) pListen->load());
    for (int i = 0; i < 4; ++i)
        matrix[(size_t) i].setTargetValue (listenMatrix[mode][i]);

    const int nb = bands.getNumBands();
    bool anySolo = false, anyMute = false;
    for (int b = 0; b < nb; ++b)
    {
        anySolo = anySolo || pSolo[(size_t) b]->load() > 0.5f;
        anyMute = anyMute || pMute[(size_t) b]->load() > 0.5f;
    }

    for (int b = 0; b < ml::BandSplitter::maxBands; ++b)
    {
        const bool on = b < nb && (anySolo ? pSolo[(size_t) b]->load() > 0.5f : pMute[(size_t) b]->load() < 0.5f);
        bandGains[(size_t) b].setTargetValue (on ? 1.0f : 0.0f);
    }

    // Bit-transparent unless the user is actually auditioning bands
    auditionMix.setTargetValue ((anySolo || anyMute) ? 1.0f : 0.0f);

    // the same for the width bands
    {
        const int nw = juce::jlimit (1, ml::BandSplitter::maxBands, (int) pWidthBands->load());
        bool wSolo = false, wMute = false;
        for (int b = 0; b < nw; ++b)
        {
            wSolo = wSolo || pWidthSolo[(size_t) b]->load() > 0.5f;
            wMute = wMute || pWidthMute[(size_t) b]->load() > 0.5f;
        }
        for (int b = 0; b < ml::BandSplitter::maxBands; ++b)
        {
            const bool on = b < nw && (wSolo ? pWidthSolo[(size_t) b]->load() > 0.5f : pWidthMute[(size_t) b]->load() < 0.5f);
            widthAuditionGains[(size_t) b].setTargetValue (on ? 1.0f : 0.0f);
        }
        widthAuditionMix.setTargetValue ((wSolo || wMute) ? 1.0f : 0.0f);
    }
    bassListenMix.setTargetValue (pBassListen->load() > 0.5f ? 1.0f : 0.0f);

    // host transport for the A/B reference (FREE / CUE follow play-stop, SYNC follows the timeline)
    hostInfo = {};
    if (auto* host = getPlayHead())
        if (const auto position = host->getPosition())
        {
            hostInfo.known = true;
            hostInfo.playing = position->getIsPlaying();
            if (const auto t = position->getTimeInSamples())
                hostInfo.timeInSamples = *t;
        }

    refPlayer.pickUp(); // a newly loaded A/B reference becomes playable

    for (int start = 0; start < total; start += maxBlockSize)
        processChunk (buffer, start, juce::jmin (maxBlockSize, total - start), mono);
}

void AudioColorProcessor::processChunk (juce::AudioBuffer<float>& buffer, int start, int n, bool mono)
{
    float* L = buffer.getWritePointer (0, start);
    float* R = mono ? L : buffer.getWritePointer (1, start);

    // ================= Delta selection (crossfaded when switching between effects) =================
    // A/B: while you listen to the reference, no delta plays (the delta is about your chain)
    // and an export always holds your master, never the reference song that happened to be playing
    const bool wantB = abWantB.load() && refPlayer.hasTrack() && ! isNonRealtime();
    const int wantDelta = wantB ? 0 : juce::jlimit (0, (int) numDeltaTargets - 1, (int) pDeltaStage->load());
    if (wantDelta != deltaPlaying)
    {
        if (deltaPlaying == 0)
            deltaPlaying = wantDelta;                       // fade in from normal output
        else if (! deltaMix.isSmoothing() && deltaMix.getCurrentValue() <= 1.0e-4f)
            deltaPlaying = wantDelta;                       // faded out: switch effect
        else
            deltaMix.setTargetValue (0.0f);                 // fade out first
    }
    if (wantDelta == deltaPlaying)
        deltaMix.setTargetValue (deltaPlaying != 0 ? 1.0f : 0.0f);
    activeDelta.store (wantDelta);

    float* dL = deltaBuffer.getWritePointer (0);
    float* dR = deltaBuffer.getWritePointer (1);
    const bool deltaPath = deltaPlaying != 0;
    if (deltaPath)
    {
        juce::FloatVectorOperations::clear (dL, n);
        juce::FloatVectorOperations::clear (dR, n);
    }

    // ================= Utility (real processing: DC, polarity, phase, width, match, gain) =================
    auto settings = readUtilitySettings();
    const bool utilityDelta = deltaPath && deltaPlaying >= deltaDc && deltaPlaying <= deltaGainStage;
    settings.deltaStage = utilityDelta ? deltaPlaying : 0; // the delta enums line up with UtilityChain::Stage
    utility.process (L, mono ? nullptr : R, n, settings, utilityDelta ? dL : nullptr, utilityDelta && ! mono ? dR : nullptr);

    // ================= Analysis (of what the utility outputs) =================
    loudness.process (L, mono ? nullptr : R, n);

    float tp = truePeak.process (0, L, n);
    if (! mono)
        tp = juce::jmax (tp, truePeak.process (1, R, n));
    truePeakRecentDb.store ((float) ml::gainToDb (tp));

    stereo.process (L, R, n);
    coach.process (L, R, n, loudness.getMomentary(), loudness.getIntegrated());
    keyDetector.process (L, mono ? nullptr : R, n);
    bassImpact.process (L, mono ? nullptr : R, n);

    // ================= A/B: the reference replaces the mix from here on (statistics above stay on your mix) =====
    {
        // loudness match: the reference is turned to your mix's loudness (integrated, else short-term);
        // kept up to date on A too, so the readout shows what B will get
        float gainDb = abGainDb.load();
        const double refLufs = refPlayer.getTrackLufs();
        if (! abMatch.load() || refLufs <= -150.0)
            gainDb = 0.0f;
        else
        {
            const float integrated = loudness.getIntegrated(), shortTerm = loudness.getShortTerm();
            const float mixLufs = integrated > -69.0f ? integrated : shortTerm;
            if (mixLufs > -69.0f)
                gainDb = juce::jlimit (-30.0f, 12.0f, (float) (mixLufs - refLufs));
        }
        abGainDb.store (gainDb);
    }
    abMix.setTargetValue (wantB ? 1.0f : 0.0f);
    if (wantB || abMix.isSmoothing() || abMix.getCurrentValue() > 0.0f)
    {
        float* rl = refBuffer.getWritePointer (0);
        float* rr = refBuffer.getWritePointer (1);
        auto host = hostInfo;
        host.timeInSamples += start;
        if (pPitchOn->load() > 0.5f) // what leaves the plug-in now is that far behind the host's clock
            host.timeInSamples -= ml::PitchShifter::latencyFor (getSampleRate());
        refPlayer.render (rl, rr, n, host, wantB && ! abWasB);

        const float gainTarget = juce::Decibels::decibelsToGain (abGainDb.load());
        if (wantB && ! abWasB && abMix.getCurrentValue() < 1.0e-3f)
            abGain.setCurrentAndTargetValue (gainTarget); // B starts at the matched level, no jump
        else
            abGain.setTargetValue (gainTarget);

        for (int i = 0; i < n; ++i)
        {
            const float gv = abGain.getNextValue();
            float a = rl[i] * gv, b = rr[i] * gv;
            // safety: a boosted reference never clips
            const float pk = juce::jmax (std::abs (a), std::abs (b)) * abLimiter;
            if (pk > 0.98f)
                abLimiter = 0.98f / juce::jmax (std::abs (a), std::abs (b));
            a *= abLimiter;
            b *= abLimiter;
            abLimiter = 1.0f - abLimiterRelease * (1.0f - abLimiter);
            rl[i] = a;
            rr[i] = b;
        }
        refImpact.process (rl, mono ? nullptr : rr, n);

        for (int i = 0; i < n; ++i)
        {
            const float m = abMix.getNextValue();
            if (mono)
                L[i] += m * (0.5f * (rl[i] + rr[i]) - L[i]);
            else
            {
                L[i] += m * (rl[i] - L[i]);
                R[i] += m * (rr[i] - R[i]);
            }
        }
    }
    abWasB = wantB;

    // ================= Format preview (sample rate -> bit depth, like an export) =================
    processFormatPreview (L, mono ? nullptr : R, n, deltaPath ? deltaPlaying : 0, dL, mono ? nullptr : dR);

    // width band solo / mute: after the statistics, before the displays (they show what you hear)
    if (! mono)
        processWidthAudition (L, R, n);

    // Displays show what the preview produces; the loudness/coach statistics above stay on the input.
    ring.push (L, R, n);
    if (deltaPath)
    {
        if (mono)
            juce::FloatVectorOperations::copy (dR, dL, n);
        deltaRing.push (dL, dR, n);
        float peak = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            const float a = std::abs (dL[i]), b = std::abs (dR[i]);
            peak = juce::jmax (peak, a, b);
            deltaMeanSquare += deltaRmsCoeff * (0.5 * ((double) dL[i] * dL[i] + (double) dR[i] * dR[i]) - deltaMeanSquare);
        }
        deltaRmsDb.store ((float) ml::powerToDb (deltaMeanSquare));
        deltaPeakDb.store ((float) ml::gainToDb (peak));
    }
    bands.process (L, R, n);

    // ================= Audio path (what you hear) =================
    // 1) band solo / mute
    if (auditionMix.isSmoothing() || auditionMix.getTargetValue() > 0.0f)
    {
        float* wl = wetBuffer.getWritePointer (0);
        float* wr = wetBuffer.getWritePointer (1);
        juce::FloatVectorOperations::clear (wl, n);
        juce::FloatVectorOperations::clear (wr, n);

        for (int b = 0; b < ml::BandSplitter::maxBands; ++b)
        {
            auto& g = bandGains[(size_t) b];
            if (b >= bands.getNumBands() || (! g.isSmoothing() && g.getTargetValue() <= 0.0f))
            {
                g.skip (n);
                continue;
            }

            const float* bl = bands.getBandL (b);
            const float* br = bands.getBandR (b);
            for (int i = 0; i < n; ++i)
            {
                const float gv = g.getNextValue();
                wl[i] += gv * bl[i];
                wr[i] += gv * br[i];
            }
        }

        for (int i = 0; i < n; ++i)
        {
            const float m = auditionMix.getNextValue();
            L[i] += m * (wl[i] - L[i]);
            if (! mono)
                R[i] += m * (wr[i] - R[i]);
        }
    }
    else
    {
        for (auto& g : bandGains)
            g.skip (n);
    }

    // 2) listen matrix (Stereo / L / R / Mid / Side)
    bool matrixActive = false;
    for (auto& m : matrix)
        matrixActive = matrixActive || m.isSmoothing();
    const bool identity = matrix[0].getTargetValue() == 1.0f && matrix[1].getTargetValue() == 0.0f
                          && matrix[2].getTargetValue() == 0.0f && matrix[3].getTargetValue() == 1.0f;

    if (matrixActive || ! identity)
    {
        for (int i = 0; i < n; ++i)
        {
            const float a = matrix[0].getNextValue(), b = matrix[1].getNextValue();
            const float c = matrix[2].getNextValue(), d = matrix[3].getNextValue();
            const float l = L[i], r = R[i];
            if (mono)
            {
                L[i] = juce::jmax (a + b, c + d) * l; // one channel: L / R / Mid pass it, Side is silent
            }
            else
            {
                L[i] = a * l + b * r;
                R[i] = c * l + d * r;
            }
        }
    }

    // 3) bass compartment listen (filter always runs so switching is seamless)
    const bool bassActive = bassListenMix.isSmoothing() || bassListenMix.getTargetValue() > 0.0f;
    for (int i = 0; i < n; ++i)
    {
        const float fl = (float) bassListenFilter.processSample (0, L[i]);
        const float fr = mono ? fl : (float) bassListenFilter.processSample (1, R[i]);
        if (bassActive)
        {
            const float m = bassListenMix.getNextValue();
            L[i] += m * (fl - L[i]);
            if (! mono)
                R[i] += m * (fr - R[i]);
        }
    }

    // 4) delta listening
    processDeltaOutput (L, R, n, mono);
}

void AudioColorProcessor::processWidthAudition (float* L, float* R, int n)
{
    // the split always runs (same crossovers as the width processing), so engaging solo/mute is seamless
    float xo[ml::BandSplitter::maxCrossovers];
    for (int k = 0; k < ml::BandSplitter::maxCrossovers; ++k)
        xo[k] = pWidthXover[(size_t) k]->load();
    widthMonitor.setLayout ((int) pWidthBands->load(), xo);
    widthMonitor.process (L, R, n);

    if (! (widthAuditionMix.isSmoothing() || widthAuditionMix.getTargetValue() > 0.0f))
    {
        widthAuditionMix.skip (n);
        for (auto& g : widthAuditionGains)
            g.skip (n);
        return;
    }

    float* wl = wetBuffer.getWritePointer (0);
    float* wr = wetBuffer.getWritePointer (1);
    juce::FloatVectorOperations::clear (wl, n);
    juce::FloatVectorOperations::clear (wr, n);
    for (int b = 0; b < ml::BandSplitter::maxBands; ++b)
    {
        auto& g = widthAuditionGains[(size_t) b];
        if (b >= widthMonitor.getNumBands() || (! g.isSmoothing() && g.getTargetValue() <= 0.0f))
        {
            g.skip (n);
            continue;
        }
        const float* bl = widthMonitor.getBandL (b);
        const float* br = widthMonitor.getBandR (b);
        for (int i = 0; i < n; ++i)
        {
            const float gv = g.getNextValue();
            wl[i] += gv * bl[i];
            wr[i] += gv * br[i];
        }
    }
    for (int i = 0; i < n; ++i)
    {
        const float m = widthAuditionMix.getNextValue();
        L[i] += m * (wl[i] - L[i]);
        R[i] += m * (wr[i] - R[i]);
    }
}

void AudioColorProcessor::processDeltaOutput (float* L, float* R, int n, bool mono)
{
    // 4) delta listening replaces the output: what the selected effect changes, boosted by Delta
    //    Gain and caught by a safety limiter at -6 dBFS (a boosted delta can be far louder than the song)
    if (! (deltaMix.isSmoothing() || deltaMix.getTargetValue() > 0.0f))
    {
        deltaMix.skip (n);
        if (deltaPlaying != 0 && pDeltaStage->load() < 0.5f)
            deltaPlaying = 0; // fade-out finished
        return;
    }

    const float g = juce::Decibels::decibelsToGain (juce::jlimit (0.0f, maxDeltaGainDb, pDeltaGain->load()));
    const float* dL = deltaBuffer.getReadPointer (0);
    const float* dR = deltaBuffer.getReadPointer (1);
    constexpr float ceiling = 0.5f;
    bool limited = false;
    for (int i = 0; i < n; ++i)
    {
        const float l = dL[i] * g, r = dR[i] * g;
        const float peak = juce::jmax (std::abs (l), std::abs (r));
        deltaLimiterGain = 1.0f - deltaLimiterRelease * (1.0f - deltaLimiterGain); // release towards 1
        if (peak * deltaLimiterGain > ceiling)
        {
            deltaLimiterGain = ceiling / peak;
            limited = true;
        }
        const float m = deltaMix.getNextValue();
        L[i] += m * (l * deltaLimiterGain - L[i]);
        if (! mono)
            R[i] += m * (r * deltaLimiterGain - R[i]);
    }
    if (limited)
        deltaLimited.store (true);
    if (! deltaMix.isSmoothing() && deltaMix.getTargetValue() <= 0.0f && pDeltaStage->load() < 0.5f)
        deltaPlaying = 0;
}

void AudioColorProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    repairParameters();
    const int total = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();
    for (int ch = numIn; ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, total);
    if (total == 0 || buffer.getNumChannels() == 0)
        return;
    // (the pitch listens on, so that it is there at once when the bypass ends: a NaN must not stay in it)
    for (int ch = 0; ch < juce::jmin (numIn, buffer.getNumChannels()); ++ch)
        ml::sanitise (buffer.getWritePointer (ch), total);
    const bool mono = numIn < 2 || buffer.getNumChannels() < 2;
    utility.processBypassed (buffer.getWritePointer (0), mono ? nullptr : buffer.getWritePointer (1), total, readPitchSettings());
}

ml::PitchShifter::Settings AudioColorProcessor::readPitchSettings() const noexcept
{
    ml::PitchShifter::Settings s;
    s.on = pPitchOn->load() > 0.5f;
    s.semitones = getPitchSemitones();
    s.mode = (int) pPitchMode->load();
    return s;
}

ml::UtilityChain::Settings AudioColorProcessor::readUtilitySettings() const noexcept
{
    ml::UtilityChain::Settings s;
    s.bypass = pUtilBypass->load() > 0.5f;
    s.pitch = readPitchSettings();
    s.inputGainDb = pInputGain->load();
    // UNITY GAIN: the output is minus the input, exactly and at once (the knob follows on the message thread)
    s.gainDb = pGainMatch->load() > 0.5f ? -s.inputGainDb : pGain->load();
    s.invertL = pInvertL->load() > 0.5f;
    s.invertR = pInvertR->load() > 0.5f;
    s.rotateDeg = pPhaseRotate->load();
    s.rotateTarget = juce::jlimit (0, 2, (int) pPhaseTarget->load());
    s.numBands = juce::jlimit (1, ml::BandSplitter::maxBands, (int) pWidthBands->load());
    for (int k = 0; k < ml::BandSplitter::maxCrossovers; ++k)
        s.crossovers[(size_t) k] = pWidthXover[(size_t) k]->load();
    for (int b = 0; b < ml::BandSplitter::maxBands; ++b)
        s.widths[(size_t) b] = pWidth[(size_t) b]->load() * 0.01f;
    s.gainMatch = pGainMatch->load() > 0.5f;
    s.dcFilter = pDcFilter->load() > 0.5f;
    {
        // dead zone: the centre-weighted knob must land on exactly 0 (bit-transparent when off)
        const float dcPercent = pDcOffset->load();
        s.dcOffset = std::abs (dcPercent) < 0.0005f ? 0.0f : dcPercent * 0.01f;
    }
    return s;
}

void AudioColorProcessor::processFormatPreview (float* L, float* R, int n, int deltaSel, float* dL, float* dR)
{
    // ---- Sample-rate preview: follows the slider; click-free switching where the converter changes ----
    const double wantHz = juce::jlimit (ml::PreviewRates::minHz, ml::PreviewRates::maxHz, ml::PreviewRates::snap ((double) pSrcRate->load()));
    const int wantMode = (int) pSrcMode->load();
    bool configChange = false;
    if (wantHz != activeSrcHz || wantMode != activeSrcMode)
    {
        if (srcPreview.canRetune (wantHz, wantMode))
        {
            srcPreview.retune (wantHz); // same converter path: glide to the new rate, no reset
            activeSrcHz = wantHz;
            activeSrcMode = wantMode;
        }
        else
        {
            configChange = true;
        }
    }

    srcMix.setTargetValue (pSrcOn->load() > 0.5f ? 1.0f : 0.0f);
    const bool srcRunning = srcMix.isSmoothing() || srcMix.getTargetValue() > 0.0f;

    auto applyConfig = [this, wantHz, wantMode]
    {
        activeSrcHz = wantHz;
        activeSrcMode = wantMode;
        srcPreview.configure (wantHz, wantMode);
        srcDelay.store (srcPreview.getDelaySamples());
        srcTransparent.store (srcPreview.isTransparent());
        previewTP.resetMax();
        srcWarmup = srcPreview.getWarmupSamples(); // the new converter has no output yet: stay dry until it has
    };

    if (configChange && ! srcRunning)
        applyConfig();
    else if (configChange)
        srcFade.setTargetValue (0.0f); // dip to dry, swap converter, come back

    if (srcRunning)
    {
        if (! srcWasRunning)
        {
            srcPreview.reset(); // no stale history when switching on
            srcWarmup = srcPreview.getWarmupSamples();
        }

        juce::FloatVectorOperations::copy (dryBuffer.getWritePointer (0), L, n);
        if (R != nullptr)
            juce::FloatVectorOperations::copy (dryBuffer.getWritePointer (1), R, n);

        // the converter also gives the dry signal lined up with its output (same delay, same filter
        // phase): converted minus that is exactly what the conversion changes - the delta
        float* refL = srcRefBuffer.getWritePointer (0);
        float* refR = srcRefBuffer.getWritePointer (1);
        srcPreview.process (L, R, n, refL, R != nullptr ? refR : nullptr);

        const float* dl = dryBuffer.getReadPointer (0);
        const float* dr = dryBuffer.getReadPointer (1);
        for (int i = 0; i < n; ++i)
        {
            // until the converted signal has arrived (its delay) the crossfade waits: no dip, no gap
            float m = 0.0f;
            if (srcWarmup > 0)
                --srcWarmup;
            else
                m = srcMix.getNextValue() * srcFade.getNextValue();
            const float convL = L[i];
            L[i] = dl[i] + m * (convL - dl[i]);
            if (deltaSel == deltaSrc)
                dL[i] = m * (convL - refL[i]);
            if (R != nullptr)
            {
                const float convR = R[i];
                R[i] = dr[i] + m * (convR - dr[i]);
                if (deltaSel == deltaSrc && dR != nullptr)
                    dR[i] = m * (convR - refR[i]);
            }
        }

        if (configChange && srcFade.getTargetValue() == 0.0f && ! srcFade.isSmoothing())
        {
            applyConfig();
            srcFade.setTargetValue (1.0f);
        }
    }
    else
    {
        srcMix.skip (n);
        srcFade.setCurrentAndTargetValue (1.0f);
    }
    srcWasRunning = srcRunning;

    // ---- Bit-depth preview ----
    const bool bitsRunning = pBitsOn->load() > 0.5f;
    if (bitsRunning)
    {
        bitPreview.setBits ((double) pBitDepth->load());
        bitPreview.setDither (pDither->load() > 0.5f);
        bitPreview.setShape ((int) pDitherShape->load());
        const bool bitsDelta = deltaSel == deltaBits;
        if (bitsDelta)
        {
            juce::FloatVectorOperations::copy (dL, L, n);
            if (R != nullptr && dR != nullptr)
                juce::FloatVectorOperations::copy (dR, R, n);
        }
        bool clipped = bitPreview.process (L, n, 0);
        if (R != nullptr)
            clipped = bitPreview.process (R, n, 1) || clipped;
        if (bitsDelta)
        {
            // the requantisation error: dither + quantisation (+ noise shaping)
            for (int i = 0; i < n; ++i)
                dL[i] = L[i] - dL[i];
            if (R != nullptr && dR != nullptr)
                for (int i = 0; i < n; ++i)
                    dR[i] = R[i] - dR[i];
        }
        if (clipped)
            previewClip.store (true);
    }

    const bool active = srcRunning || bitsRunning;
    if (active && ! previewActive.load())
        previewTP.resetMax();
    previewActive.store (active);

    if (active)
    {
        previewTP.process (0, L, n);
        if (R != nullptr)
            previewTP.process (1, R, n);
    }
}

void AudioColorProcessor::repairSavedValues (juce::ValueTree& params) const
{
    for (auto child : params)
        if (child.hasProperty ("value") && ! std::isfinite ((double) child.getProperty ("value")))
            if (auto* p = apvts.getParameter (child.getProperty ("id").toString()))
                child.setProperty ("value", p->convertFrom0to1 (p->getDefaultValue()), nullptr);
}

void AudioColorProcessor::repairParameters() noexcept
{
    // NaN in, NaN out - for every block after it, and into every plug-in after this one. The
    // check is a few dozen reads per block; a repair (rare) also tells the host the new value.
    for (auto* p : getParameters())
        if (! std::isfinite (p->getValue()))
            p->setValueNotifyingHost (p->getDefaultValue());
}

void AudioColorProcessor::migrateLegacyParameters (juce::ValueTree& params, int savedFormat)
{
    auto find = [&params] (const juce::String& id)
    {
        for (auto child : params)
            if (child.getProperty ("id").toString() == id)
                return child;
        return juce::ValueTree();
    };
    auto add = [&params] (const juce::String& id, double value)
    {
        juce::ValueTree p ("PARAM");
        p.setProperty ("id", id, nullptr);
        p.setProperty ("value", value, nullptr);
        params.appendChild (p, nullptr);
    };
    // before 1.4 the preview's sample rate was a choice (an index into the standard rates) and the
    // word length an integer 8-32; both are free sliders now, under new IDs
    if (! find (ParamIDs::srcRate).isValid())
        if (const auto old = find ("srcRate"); old.isValid())
            add (ParamIDs::srcRate, ml::PreviewRates::fromLegacyIndex ((int) std::lround ((double) old.getProperty ("value"))));
    if (! find (ParamIDs::bitDepth).isValid())
        if (const auto old = find ("bitDepth"); old.isValid())
            add (ParamIDs::bitDepth, juce::jlimit (ml::PreviewBits::minBits, ml::PreviewBits::maxBits, (double) old.getProperty ("value")));

    // DITHER used to be on by default, so every session saved before format 2 has it on, asked for or
    // not. With the bit-depth preview off it does nothing: such a session opens with it off, like a new
    // instance. With the preview on it is part of the sound and stays as it was saved.
    if (savedFormat < 2)
        if (auto dither = find (ParamIDs::dither); dither.isValid() && ! ((double) find (ParamIDs::bitsOn).getProperty ("value", 0.0) > 0.5))
            dither.setProperty ("value", 0.0, nullptr);
}

juce::AudioProcessorEditor* AudioColorProcessor::createEditor()
{
    return new AudioColorEditor (*this);
}

void AudioColorProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::ValueTree root ("AudioColorState");
    root.setProperty ("format", stateFormat, nullptr);
    root.appendChild (apvts.copyState(), nullptr);
    root.appendChild (uiStateCopy.get().createCopy(), nullptr); // (any thread: see UiStateCopy)

    if (auto xml = root.createXml())
        copyXmlToBinary (*xml, destData);
}

void AudioColorProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    const auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr)
        return;

    const auto root = juce::ValueTree::fromXml (*xml);
    if (! root.isValid())
        return;

    auto params = root.getChildWithName (apvts.state.getType());
    if (params.isValid())
    {
        params = params.createCopy();
        migrateLegacyParameters (params, (int) root.getProperty ("format", 1));
        repairSavedValues (params);
        gainLink.loading.store (true);
        apvts.replaceState (params);
        gainLink.loading.store (false);
        gainLink.clearPending();
        // a session saved with UNITY GAIN on (1.5.1 undid the input gain without moving the output
        // knob): the knobs counter-move from now on, starting from output = minus input
        if (gainLink.unity->getValue() > 0.5f)
            gainLink.counterMove (*gainLink.input, *gainLink.output);
    }

    const auto uiTree = root.getChildWithName ("UI");
    if (uiTree.isValid())
    {
        // The editor binds to uiState, so copy into the existing tree (on the message thread).
        if (juce::MessageManager::getInstanceWithoutCreating() != nullptr
            && juce::MessageManager::getInstance()->isThisTheMessageThread())
        {
            uiState.copyPropertiesAndChildrenFrom (uiTree, nullptr);
            ui::migrate (uiState);
            ui::ensureDefaults (uiState);
            restoreReferenceFromState();
        }
        else
        {
            // saved from now on, even before the message thread has applied it to the window's tree
            auto loaded = uiTree.createCopy();
            ui::migrate (loaded);
            ui::ensureDefaults (loaded);
            uiStateCopy.store (loaded);

            std::weak_ptr<bool> alive = aliveToken;
            juce::MessageManager::callAsync ([this, alive, uiTree]
            {
                if (alive.lock() != nullptr)
                {
                    uiState.copyPropertiesAndChildrenFrom (uiTree, nullptr);
                    ui::migrate (uiState);
                    ui::ensureDefaults (uiState);
                    restoreReferenceFromState();
                }
            });
        }
    }

    // The latency of the loaded state, at once: a host that loads it into a running plug-in may ask before the
    // message PITCH's switch has sent arrives (now and then Ardour's export started 120 ms off). Last of all,
    // because the host may stop and start the plug-in from here.
    updateLatency();
}

double AudioColorProcessor::getTailLengthSeconds() const
{
    if (isNonRealtime())
        return 0.0;
    return isListeningToReference() ? std::numeric_limits<double>::infinity() : 3.5;
}

void AudioColorProcessor::restoreReferenceFromState()
{
    refPlayer.setMode ((int) uiState.getProperty (ui::abMode, 0));
    refPlayer.setCue ((double) uiState.getProperty (ui::abCue, 0.0));
    abMatch.store ((bool) uiState.getProperty (ui::abMatch, true));

    const auto path = uiState.getProperty (ui::abFile).toString();
    const auto file = juce::File::isAbsolutePath (path) ? juce::File (path) : juce::File(); // (or a path from another system)
    if (path.isNotEmpty() && file == refPlayer.getRequestedFile())
        return; // loaded, or on its way
    setListeningToReference (false);
    if (file.existsAsFile())
        refPlayer.load (file);
    else // the session keeps the path: the song may be there on the computer it came from
        refPlayer.unload (path.isEmpty() ? juce::String()
                                         : "Can't find " + path.replaceCharacter ('\\', '/').fromLastOccurrenceOf ("/", false, false));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new AudioColorProcessor();
}
