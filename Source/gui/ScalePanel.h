#pragma once

#include "../PluginProcessor.h"
#include "HelpTexts.h"
#include "Theme.h"

/** The key and scale of the music, measured by the processor's KeyDetector: the key with how
    well it matches, the scale that fits best around its tonic and that scale's notes, the 12
    pitch classes as bars (scale notes lit, the tonic in yellow) and the tuning relative to
    A = 440 Hz. SONG = everything since RESET, LIVE = the last few seconds. */
class ScalePanel : public juce::Component,
                   public help::Source
{
public:
    explicit ScalePanel (AudioColorProcessor& p);

    /** Message thread, a few times a second. */
    void refresh();

    void paint (juce::Graphics&) override;
    void resized() override;
    juce::String getHelpId (juce::Point<int>) override { return "scale"; }

private:
    AudioColorProcessor& proc;
    juce::TextButton songButton { "SONG" }, liveButton { "LIVE" };
    ml::KeyDetector::Snapshot snap;
    ml::KeyFinder::Result result;
    std::array<float, 12> shown {}; // the bars, eased
    bool live = false;
    juce::Rectangle<float> keyArea, scaleArea, notesArea, barsArea, tuningArea;
    theme::CachedBackground background;
};
