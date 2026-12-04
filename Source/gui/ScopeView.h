#pragma once

#include <array>

#include "AnalysisHub.h"
#include "Theme.h"
#include "UIState.h"

/** Oscilloscope whose colour follows the spectral content of the wave at each moment
    (red = bass ... green = treble), with an optional rising-edge trigger so periodic (bass) waves
    stand still.

    Speed: the scope runs its own timer and looks for new audio up to 240 times a second (REFRESH).
    It takes a snapshot only when new audio has arrived or a setting changed (an identical picture is
    never taken or drawn twice), and repaints only itself. Windows shows a repaint at the monitor's
    next refresh, so the frames you see are capped by the display (60, 144, 165, 240 Hz...) and by
    the host's block rate; the status line shows the setting and the frames shown.

    Drawing is anti-aliased without touching the samples: with more samples than pixels it draws the
    min/max envelope of each column as one smooth band (so dense audio never aliases into false
    patterns); with fewer, it draws the band-limited curve through the samples (windowed-sinc
    interpolation, display only) and marks the real sample points once they are far apart. */
class ScopeView : public juce::Component,
                  private juce::Timer
{
public:
    ScopeView (AnalysisHub& hub, AudioColorProcessor& proc);
    ~ScopeView() override;

    static constexpr double maxRefreshHz = 240.0;

    /** Takes a new snapshot when 1/refreshHz has elapsed (also driven by the scope's own timer). */
    void refresh (double nowSeconds);
    /** Starts / stops the scope's timer (the editor stops it while the page isn't shown). */
    void setRunning (bool shouldRun);
    void paint (juce::Graphics&) override;

    double getMeasuredRefreshHz() const noexcept { return measuredHz; }
    double getMeasuredFps() const noexcept       { return measuredFps; }
    /** For tests: how many pictures were drawn and how many snapshots taken so far. */
    int getPaintsSoFar() const noexcept          { return paintsSoFar; }
    int getSnapshotsSoFar() const noexcept       { return snapshotsSoFar; }

private:
    struct Lane
    {
        juce::String name;
        std::vector<float> samples;   // the window plus 'pad' samples on both sides
        std::vector<uint8_t> colours;
        int pad = 0;
    };

    void timerCallback() override;
    void takeSnapshot();
    void paintLane (juce::Graphics& g, const Lane& lane, juce::Rectangle<float> area, bool showTimeLabels) const;
    static float interpolate (const Lane& lane, double pos) noexcept;

    AnalysisHub& hub;
    AudioColorProcessor& proc;
    std::vector<Lane> lanes;
    std::vector<float> work, trig;
    std::vector<uint8_t> workColour;
    double lastSnap = -1.0, windowMs = 2000.0, measuredHz = 0.0, measuredFps = 0.0;
    std::array<double, 4> shownSettings {};     // zoom, frozen, refresh rate, trigger: what the last picture showed
    std::array<double, 5> snapshotSource {};    // audio position, rate, window, view, trigger: what the last snapshot read
    int snapCount = 0, paintCount = 0, timerMs = 0, paintsSoFar = 0, snapshotsSoFar = 0;
    double rateWindowStart = 0.0, fpsWindowStart = 0.0;
    bool triggered = false, running = false;
    theme::CachedBackground background;
};
