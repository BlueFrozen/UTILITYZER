#pragma once

#include "../PluginProcessor.h"
#include "DeltaButton.h"
#include "FftEngine.h"
#include "FineSlider.h"
#include "Theme.h"

/** Delta monitor. Pick an effect and hear only what it changes (its output minus its input),
    boosted by DELTA GAIN behind a safety limiter, and see that difference as a spectrum and an
    oscilloscope. Built for comparing dither algorithms: the theoretical noise shape of the
    selected dither is drawn over the measurement, the scope is scaled in LSBs, and HOLD keeps a
    curve as a ghost so you can switch algorithm and compare. */
class DeltaPanel : public juce::Component
{
public:
    explicit DeltaPanel (AudioColorProcessor& p);

    void refresh (double dtSeconds);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    /** Keep the current curve as a ghost for comparison (HOLD button). */
    void holdCurrent();
    void clearHeld();

    /** Short names of the delta stages, e.g. "BITS". */
    static juce::String shortName (int stage);

private:
    struct Config
    {
        int stage = 0, shape = 0;
        double bits = 16.0, srcHz = 44100.0;
        bool dither = false, bitsOn = false, srcOn = false;
        int srcMode = 0; // 0 clean, 1 raw, 2 stepped
        bool operator== (const Config& o) const noexcept
        {
            return stage == o.stage && shape == o.shape && bits == o.bits && srcHz == o.srcHz && dither == o.dither
                   && bitsOn == o.bitsOn && srcOn == o.srcOn && srcMode == o.srcMode;
        }
        bool operator!= (const Config& o) const noexcept { return ! (*this == o); }
    };

    Config readConfig() const;
    juce::String describeLive (const Config&) const;
    juce::String neutralHint (const Config&) const;
    double sampleRate() const;
    void setGain (float db);

    float xForFreq (double f) const;
    float yForDb (double db) const;
    void columnsFromBins (const std::vector<double>& bins, std::vector<float>& cols) const;
    void theoryColumns (std::vector<float>& cols);
    juce::Path curve (const std::vector<float>& cols, bool closed) const;
    void paintSpectrum (juce::Graphics&);
    void paintScope (juce::Graphics&);

    AudioColorProcessor& proc;
    std::vector<std::unique_ptr<DeltaButton>> chips;
    FineSlider gainSlider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> gainAtt;
    std::array<juce::TextButton, 5> quickGain;
    juce::TextButton fitButton { "FIT" }, holdButton { "HOLD" };

    FftEngine fft;
    std::vector<float> frameL, frameR, powL, powR, scopeL, scopeR;
    std::vector<double> avgPow, heldPow;
    std::vector<float> liveCols, heldCols, theoryCols;
    ml::DitherTheory theory;
    bool hasAvg = false;
    int framesAveraged = 0;
    uint64_t analyzeFrom = 0, lastWrite = 0;
    int scopeLen = 1024, scopeCount = 0;
    Config shown;
    juce::String heldLabel;

    float topDb = -60.0f;       // spectrum top (auto, with hysteresis)
    float scopeZoomDb = 0.0f;   // oscilloscope zoom (auto, 6 dB steps)
    float rmsDb = -200.0f, peakDb = -200.0f;
    double limitedUntil = 0.0;

    juce::Rectangle<int> chipsRow, gainRow;
    juce::Rectangle<float> chipCaption, gainCaption, gainValueArea, specArea, scopeArea;
    theme::CachedBackground background;
};
