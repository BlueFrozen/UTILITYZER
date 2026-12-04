#pragma once

#include "../PluginProcessor.h"
#include "Theme.h"

/** Up to 6 bands: name, range, level and correlation meters, Solo / Mute. */
class BandStrip : public juce::Component
{
public:
    explicit BandStrip (AudioColorProcessor& p);

    void refresh();
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    juce::Rectangle<float> cellBounds (int b) const;
    int labelWidth() const { return getWidth() >= 700 ? 96 : 82; }
    static juce::String shortName (const juce::String& longName);

    AudioColorProcessor& proc;
    juce::ComboBox numBands;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> numBandsAttachment;
    std::array<juce::TextButton, ml::BandSplitter::maxBands> solo, mute;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>, ml::BandSplitter::maxBands> soloAtt, muteAtt;
    std::array<float, ml::BandSplitter::maxBands> level {}, corr {};
    int shownBands = -1;
    theme::CachedBackground background;
};
