#pragma once

#include "../PluginProcessor.h"
#include "DeltaButton.h"
#include "FineSlider.h"
#include "Theme.h"
#include "HelpTexts.h"

/** Real-time format preview: hear the track at another sample rate (any value from 1 Hz to
    192 kHz, clean or raw converter) and/or another word length (any value from 1 to 32 bits) with
    a choice of dither / noise-shaping algorithms. Both stages have a delta (Δ) button. The values
    can be dragged, typed (click the number) or picked from the standard ones (the ▾ buttons). */
class PreviewPanel : public juce::Component,
                     public help::Source
{
public:
    explicit PreviewPanel (AudioColorProcessor& p);

    void refresh();
    void paint (juce::Graphics&) override;
    void resized() override;
    juce::String getHelpId (juce::Point<int> p) override;

    /** One-line character of a dither algorithm, with its measured-by-design numbers. */
    static juce::String describeShape (const ml::BitDepthPreview& bp, int shape, bool dither);

private:
    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using ComboAtt = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    AudioColorProcessor& proc;

    juce::TextButton srcOn { "SAMPLE RATE" }, bitsOn { "BIT DEPTH" }, dither { "DITHER" };
    juce::ComboBox srcMode, shape;
    FineSlider srcRate, bitDepth;
    juce::TextButton srcStd { juce::CharPointer_UTF8 ("\xe2\x96\xbe") }, bitsStd { juce::CharPointer_UTF8 ("\xe2\x96\xbe") };
    DeltaButton srcDelta, bitsDelta;
    std::unique_ptr<ButtonAtt> srcOnAtt, bitsOnAtt, ditherAtt;
    std::unique_ptr<SliderAtt> srcRateAtt, bitDepthAtt;
    std::unique_ptr<ComboAtt> shapeAtt;
    std::unique_ptr<juce::ParameterAttachment> srcModeAtt; // menu order Clean / Stepped / Raw (parameter order differs)

    juce::Rectangle<float> srcStatusArea, bitStatusArea, shapeCaption, peakArea;
    juce::String srcStatus, bitStatus;
    void showStandardValues (bool rates);
    ml::DitherTheory theory;
    float previewPeak = -200.0f;
    double clipUntil = 0.0;
    theme::CachedBackground background;
};
