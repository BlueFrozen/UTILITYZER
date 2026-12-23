#pragma once

#include "../PluginProcessor.h"
#include "Theme.h"
#include "UIState.h"
#include "CorrelationMeter.h"
#include "HelpTexts.h"

/** LUFS momentary / short-term / integrated, LRA, true peak, PLR, correlation, history. */
class LoudnessPanel : public juce::Component,
                      public help::Source
{
public:
    explicit LoudnessPanel (AudioColorProcessor& p);

    /** covered: another page hides the panel - keep the history going, draw nothing. */
    void refresh (double dtSeconds, bool covered = false);
    /** Every frame: moves the correlation meter (spring motion, colour, alarm). */
    void animate (double dtSeconds);
    void paint (juce::Graphics&) override;
    void resized() override;
    juce::String getHelpId (juce::Point<int> p) override { return helpRegions.find (p, "lufs"); }

private:
    void drawBar (juce::Graphics& g, juce::Rectangle<float> r, float value, float maxValue, const juce::String& label, float target) const;
    void drawRow (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& name, const juce::String& value, juce::Colour c) const;

    AudioColorProcessor& proc;
    juce::ComboBox target;

    float momentary = -200.0f, shortTerm = -200.0f, integrated = -200.0f, lra = 0.0f;
    float momMax = -200.0f, stMax = -200.0f, tpMax = -200.0f, tpNow = -200.0f, spMax = -200.0f;
    float corr = 1.0f, sideDb = -200.0f;
    CorrelationMeter corrMeter;
    juce::Rectangle<float> corrArea;

    static constexpr int historyLen = 600; // 60 s @ 10 Hz
    std::array<float, historyLen> histMom {}, histSt {};
    int histPos = 0;
    double histClock = 0.0;
    theme::CachedBackground background;
    help::RegionMap helpRegions; // which explanation each readout opens
};
