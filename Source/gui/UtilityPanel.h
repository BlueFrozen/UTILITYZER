#pragma once

#include "../PluginProcessor.h"
#include "DeltaButton.h"
#include "Theme.h"

/** Utility controls: input and output gain with unity gain (loudness match: the output stays as
    loud as what came in, the input gain included), polarity per channel, phase offset 0-360 deg
    (both channels, left only or right only), DC offset + DC filter with input and output DC
    meters, bypass, and a delta (Δ) button on every effect. */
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

    juce::Slider inputGain, gain, phase, dcOffset;
    juce::TextButton bypass { "BYPASS" }, invertL, invertR, inputUnity { "0 dB" }, unity { "0 dB" }, match { "UNITY GAIN" },
        dcFilter { "DC FILTER" };
    std::array<juce::TextButton, 3> targetButtons;
    std::array<juce::TextButton, 4> quickPhase;
    DeltaButton deltaGain, deltaPolarity, deltaPhase, deltaDc;
    std::unique_ptr<SliderAtt> inputGainAtt, gainAtt, phaseAtt, dcOffsetAtt;
    std::unique_ptr<ButtonAtt> bypassAtt, invertLAtt, invertRAtt, matchAtt, dcFilterAtt;
    std::unique_ptr<juce::ParameterAttachment> targetAtt;

    juce::Rectangle<float> gainCaption, polarityCaption, phaseCaption, dcCaption, targetCaption, phaseKnobArea, matchArea, dcInfoArea;
    juce::Rectangle<float> inputLabel, outputLabel;
    juce::String matchText, dcReadout, dcOutReadout;
    int dcLevel = 0, dcOutLevel = 0; // 0 fine, 1 noticeable (>= 0.2 %), 2 large (>= 1 %)
    bool bypassed = false;
    theme::CachedBackground background;
};
