#pragma once

#include "../PluginProcessor.h"
#include "DeltaButton.h"
#include "FineSlider.h"
#include "Theme.h"

/** The pitch knob: dragging and the mouse wheel go in whole semitones, with Shift (or Ctrl / Cmd) held in
    cents. Typed values are taken as they are. */
class PitchKnob : public FineSlider
{
public:
    double snapValue (double attempted, DragMode mode) override
    {
        return mode == notDragging || isFine (juce::ModifierKeys::currentModifiers) ? attempted : std::round (attempted);
    }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    float wheel = 0.0f; // travel that hasn't made a step yet (trackpads send many tiny ones)
    juce::Time lastWheel;
};

/** Utility controls: input and output gain with unity gain (loudness match: the output stays as
    loud as what came in, the input gain included), pitch with six algorithms, polarity per channel,
    phase offset 0-360 deg (both channels, left only or right only), DC offset + DC filter with input
    and output DC meters, bypass, and a delta (Δ) button on every effect but the pitch. */
class UtilityPanel : public juce::Component
{
public:
    explicit UtilityPanel (AudioColorProcessor& p);

    void refresh();
    void paint (juce::Graphics&) override;
    void resized() override;

    /** True when any utility stage changes the audio. */
    static bool isEngaged (AudioColorProcessor& p);

private:
    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;

    void setParam (const juce::String& id, float value);

    AudioColorProcessor& proc;

    void updatePitchButtons (int mode);

    FineSlider inputGain, gain, phase, dcOffset;
    PitchKnob pitch;
    juce::TextButton pitchOn { "PITCH" };
    std::array<juce::TextButton, (size_t) ml::PitchShifter::numModes> pitchModes; // in the order of pitchOrder
    bool pitchHeld = false; // the user (not the host) is moving the knob
    juce::TextButton bypass { "BYPASS" }, invertL, invertR, inputUnity { "0 dB" }, unity { "0 dB" }, match { "UNITY GAIN" },
        dcFilter { "DC FILTER" };
    std::array<juce::TextButton, 3> targetButtons;
    std::array<juce::TextButton, 4> quickPhase;
    DeltaButton deltaGain, deltaPolarity, deltaPhase, deltaDc;
    std::unique_ptr<SliderAtt> inputGainAtt, gainAtt, phaseAtt, dcOffsetAtt, pitchAtt;
    std::unique_ptr<ButtonAtt> bypassAtt, invertLAtt, invertRAtt, matchAtt, dcFilterAtt, pitchOnAtt;
    std::unique_ptr<juce::ParameterAttachment> targetAtt, pitchModeAtt;

    juce::Rectangle<float> gainCaption, polarityCaption, phaseCaption, dcCaption, targetCaption, phaseKnobArea, matchArea, dcInfoArea;
    juce::Rectangle<float> pitchLine, pitchKnobArea, pitchNote;
    juce::String pitchText;
    bool pitchLit = false;
    juce::Rectangle<float> inputLabel, outputLabel;
    juce::String matchText, dcReadout, dcOutReadout;
    int dcLevel = 0, dcOutLevel = 0; // 0 fine, 1 noticeable (>= 0.2 %), 2 large (>= 1 %)
    bool bypassed = false;
    theme::CachedBackground background;
};
