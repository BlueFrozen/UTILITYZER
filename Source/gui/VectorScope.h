#pragma once

#include "AnalysisHub.h"
#include "Theme.h"
#include "CorrelationMeter.h"
#include "HelpTexts.h"

/** Stereo image of the output: a phosphor-style vectorscope (mid up, side across) whose dots
    carry the bass-to-treble gradient, plus correlation, side/mid ratio and balance. */
class VectorScope : public juce::Component,
                    public help::Source
{
public:
    VectorScope (AnalysisHub& hub, AudioColorProcessor& proc);

    void refresh (double dtSeconds);
    void paint (juce::Graphics&) override;
    void resized() override;
    juce::String getHelpId (juce::Point<int> p) override
    {
        return meterArea.expanded (0.0f, 6.0f).contains (p.toFloat()) ? "correlation" : "vectorscope";
    }

private:
    void paintStatic (juce::Graphics&);
    void ensurePhosphor (float pixelScale);

    AnalysisHub& hub;
    AudioColorProcessor& proc;

    juce::Image phosphor;
    float phosphorScale = 1.0f;
    juce::Rectangle<float> scopeArea, meterArea;
    juce::int64 lastTotal = -1;
    std::vector<float> bufL, bufR;
    std::vector<uint8_t> bufC;

    double ll = 0.0, rr = 0.0, lr = 0.0, coeff = 0.0;
    float corr = 1.0f, sideDb = -200.0f, balanceDb = 0.0f, levelDb = -200.0f;
    CorrelationMeter corrMeter;
    float autoGain = 1.0f, envPeak = 0.0f;
    theme::CachedBackground background;
};
