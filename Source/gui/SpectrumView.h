#pragma once

#include "AnalysisHub.h"
#include "CrossoverAnimator.h"
#include "FftEngine.h"
#include "Theme.h"
#include "UIState.h"

/** Gradient spectrum analyzer (red = bass ... green = treble) with draggable band
    crossovers, solo/mute shading, peak hold, tilt and a hover readout.

    Drawn in three layers so the crossovers can move at the display's own frame rate: a cached
    background (panel + grid), the spectrum curves (an image redrawn when new analysis data
    arrives, 60 times a second) and live overlays (band shading, crossover lines, readouts)
    redrawn on every vertical blank while something moves. */
class SpectrumView : public juce::Component
{
public:
    SpectrumView (AnalysisHub& hub, AudioColorProcessor& proc);

    void refresh (double dtSeconds);

    void paint (juce::Graphics&) override;
    void resized() override { computeColumns(); overlayDirty = true; }
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

    /** Tests: where crossover line k is drawn (mid-height of the plot), local coordinates. */
    juce::Point<float> crossoverPointForTesting (int k) const;
    int getDraggingForTesting() const noexcept { return dragging; }
    void mouseDoubleClick (const juce::MouseEvent&) override;

    static juce::String bandName (double lo, double hi);

private:
    juce::Rectangle<float> plotArea() const;
    float xForFreq (double f) const;
    double freqForX (float x) const;
    float yForDb (float db) const;
    float topDb() const { return 6.0f; }
    float bottomDb() const;

    void computeColumns();
    void buildCurve (const std::vector<float>& cols, juce::Path& p, bool closed) const;
    int numBands() const;
    int crossoverNear (float x) const;
    float crossoverHz (int k) const; // where line k is drawn (animated)
    void setCrossover (int k, double hz);
    bool stepCrossovers();
    void onVBlank();
    void paintStatic (juce::Graphics&);
    void paintCurves (juce::Graphics&);
    float dbAtFreq (const std::vector<float>& bins, double f) const;

    AnalysisHub& hub;
    AudioColorProcessor& proc;
    FftEngine fft;

    std::vector<float> input, powA, powB, smoothA, smoothB, peak;
    std::vector<float> colA, colB, colPeak;
    bool hasSecondary = false;
    double fLo = 20.0, fHi = 20000.0, binHz = 1.0;

    int dragging = -1;
    bool mouseInside = false, overlayDirty = false;
    juce::Point<float> mousePos;
    theme::CachedBackground background;
    theme::LayerCache curveLayer;
    int staticRange = -1;
    double staticHi = 0.0;

    CrossoverAnimator xo;
    double lastStep = 0.0, lastVBlank = 0.0;
    juce::VBlankAttachment vblank;
};
