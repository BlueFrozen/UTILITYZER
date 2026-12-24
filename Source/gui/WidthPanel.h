#pragma once

#include "AnalysisHub.h"
#include "CrossoverAnimator.h"
#include "DeltaButton.h"
#include "FftEngine.h"
#include "FineSlider.h"
#include "Theme.h"
#include "UIState.h"

/** Multiband stereo width on a spectrum analyzer: Mid (gradient) and Side (cyan-blue) spectra of the
    output, draggable crossovers, the measured correlation of every band, and a width knob
    under each band (0 % = mono, 100 % = unchanged, 200 % = twice the side signal) with SOLO and
    MUTE to hear each band on its own.

    The knobs sit in fixed slots set by the number of bands - dragging a crossover never moves
    them. The crossover lines are animated per display frame over a cached curve layer. */
class WidthPanel : public juce::Component
{
public:
    WidthPanel (AnalysisHub& hub, AudioColorProcessor& proc);

    void refresh (double dtSeconds);

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

    /** Tests: where crossover line k is drawn (mid-height of the plot), local coordinates. */
    juce::Point<float> crossoverPointForTesting (int k) const;
    int getDraggingForTesting() const noexcept { return dragging; }

private:
    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;
    static constexpr int maxBands = ml::BandSplitter::maxBands;
    static constexpr int maxXo = ml::BandSplitter::maxCrossovers;

    int getNumBands() const;
    double bandLo (int b) const;    // drawn band edges (animated)
    double bandHi (int b) const;
    double targetLo (int b) const;  // the edges the audio uses
    double targetHi (int b) const;
    bool stepCrossovers();
    void onVBlank();
    void repaintDynamic();
    void paintCurves (juce::Graphics&);
    void paintLeaders (juce::Graphics&);
    void updateKnobColours();
    float xForFreq (double f) const;
    double freqForX (float x) const;
    float yForDb (float db) const;
    float topDb() const { return 6.0f; }
    float bottomDb() const;

    void updateLayout();
    void paintStatic (juce::Graphics&);
    int crossoverNear (float x) const;
    int bandAt (float x) const;
    void setCrossover (int k, double hz);
    void computeColumns();
    void buildCurve (const std::vector<float>& cols, juce::Path& p, bool closed) const;
    float dbAtFreq (const std::vector<float>& bins, double f) const;

    AnalysisHub& hub;
    AudioColorProcessor& proc;
    FftEngine fft;

    std::array<FineSlider, maxBands> knobs;
    std::array<std::unique_ptr<SliderAtt>, maxBands> knobAtts;
    std::array<juce::TextButton, maxBands> soloButtons, muteButtons;
    std::array<std::unique_ptr<ButtonAtt>, maxBands> soloAtts, muteAtts;
    std::array<juce::TextButton, maxBands> countButtons;
    std::unique_ptr<juce::ParameterAttachment> countAtt;
    juce::TextButton resetButton { "RESET" };
    DeltaButton deltaButton;

    juce::Rectangle<float> plot;
    juce::Rectangle<int> strip, countCaption;
    int knobSize = 64;
    std::array<float, maxBands> knobCentreX {};
    std::array<juce::uint32, maxBands> knobColours {};
    int shownBands = -1, shownRange = -1;
    double shownHi = 0.0;

    CrossoverAnimator xo;
    double lastStep = 0.0, lastVBlank = 0.0, lastColourUpdate = 0.0;
    bool overlayDirty = false;
    theme::LayerCache curveLayer;
    juce::VBlankAttachment vblank;

    std::vector<float> input, powM, powS, smoothM, smoothS, colM, colS;
    std::array<double, maxBands> bandMid {}, bandSide {};
    double fLo = 20.0, fHi = 20000.0, binHz = 1.0;

    int dragging = -1;
    bool mouseInside = false;
    juce::Point<float> mousePos;
    theme::CachedBackground background;
};
