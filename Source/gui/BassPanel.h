#pragma once

#include "AnalysisHub.h"
#include "CoachPanel.h"
#include "FftEngine.h"
#include "FineSlider.h"
#include "Theme.h"
#include "UIState.h"
#include "HelpTexts.h"
#include "../coach/BassHardness.h"
#include "../coach/RoomTips.h"

/** The bass compartment ("Bass Room"). Three views share the area under the header:
      SPECTRUM - zoomed bass spectrum (filter curve, note grid, the range your monitoring can't
                 reproduce) above a triggered bass scope
      GENRES   - how hard the bass is, in ENERGY and in LOUDNESS, against every genre of the library,
                 with the Feedback target's range and the A/B reference on the same scales
      TIPS     - compensating for monitoring you can't trust: pick your gear, get tips driven by
                 the measurements, plus the general techniques
    Cutoff, slope, LISTEN and the live readouts stay in every view. While the A/B reference
    plays, the readouts show the reference. */
class BassPanel : public juce::Component,
                  public juce::TooltipClient,
                  public help::Source
{
public:
    BassPanel (AnalysisHub& hub, AudioColorProcessor& proc);
    ~BassPanel() override;

    enum View { spectrumView = 0, genresView, tipsView, numViews };

    /** The Feedback panel's target (genre preset, tag average or one song). */
    std::function<coach::Target()> getTarget;

    void refresh (double dtSeconds);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    juce::String getTooltip() override;
    juce::String getHelpId (juce::Point<int> p) override;

    /** Scale range of the GENRES view (dB / LU relative to the whole mix). */
    static constexpr double scaleLo = -16.0, scaleHi = 0.0;

private:
    int stateView() const;
    void applyView (int v);
    void updateSlow();
    void paintSpectrum (juce::Graphics& g, juce::Rectangle<float> r);
    void paintGearShade (juce::Graphics& g, juce::Rectangle<float> plot);
    void paintScope (juce::Graphics& g, juce::Rectangle<float> r);
    void paintGenres (juce::Graphics& g, juce::Rectangle<float> r);
    void paintScale (juce::Graphics& g, juce::Rectangle<float> area, bool energy);
    void paintReadouts (juce::Graphics& g, juce::Rectangle<float> r);
    float xFor (double f, juce::Rectangle<float> r) const;
    static float scaleX (double db, juce::Rectangle<float> track);
    double cutoffHz() const;
    const coach::Gear& gear() const;
    bool hearingReference() const;

    AnalysisHub& hub;
    AudioColorProcessor& proc;

    std::array<juce::TextButton, numViews> viewTabs;
    juce::TextButton listen { "LISTEN" };
    FineSlider cutoff;
    juce::ComboBox slope, gearBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> listenAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> cutoffAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> slopeAtt;
    juce::Viewport tipViewport;
    CoachPanel::FindingsList tipList;

    FftEngine fft;
    std::vector<float> input, powA, powB, smA, smB;
    bool hasB = false;
    std::vector<float> scope, scopeWork, monoM, monoS;
    double dominantHz = 0.0, fLo = 15.0, fHi = 300.0;
    ml::CoachSnapshot snap;
    ml::BassImpactSnapshot impact, refImpact;
    double monoCorr = 1.0;
    bool refAudible = false;

    // GENRES view state (updated a few times a second)
    coach::Target target;
    bool haveTarget = false;
    coach::GenreHardness targetHardness;
    coach::Hardness mine, ref;
    bool mineIsSong = true;
    coach::HardnessRank mineRank;
    juce::String refName;
    std::array<std::vector<float>, 2> histogram; // [energy, loudness] genre density per 0.5 dB, 0..1
    std::vector<coach::Finding> shownTips;
    double slowClock = 1.0e9;
    int view = -1, shownGear = -1;

    juce::Rectangle<float> spectrumArea, scopeArea, bodyArea, readoutArea, energyTrack, loudnessTrack;
    // spectrum resolution and release (SPECTRUM view)
    juce::ComboBox fftBox;
    FineSlider responseSlider;
    juce::Rectangle<int> specControls;
    void setFftOrder (int order);
    juce::Point<float> hover { -1.0f, -1.0f };
    theme::CachedBackground background;
};
