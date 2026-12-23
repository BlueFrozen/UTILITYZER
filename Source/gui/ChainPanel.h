#pragma once

#include "../PluginProcessor.h"
#include "Theme.h"

/** Compact status of everything that changes the audio (utility + format preview), shown on the
    analyzer page so it is always clear what the meters are measuring. Click to open the Utility page. */
class ChainPanel : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit ChainPanel (AudioColorProcessor& p);

    std::function<void()> onOpen;

    void refresh();
    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override { hover = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { hover = false; repaint(); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (onOpen && theme::wasClicked (*this, e))
            onOpen();
    }

private:
    AudioColorProcessor& proc;
    juce::String utilText, previewText;
    bool utilOn = false, previewOn = false, hover = false;
    theme::CachedBackground background;
};
