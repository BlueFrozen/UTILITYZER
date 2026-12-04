#pragma once

#include "../PluginProcessor.h"
#include "Theme.h"
#include "HelpTexts.h"

/** "Δ" button of one effect: hear (and see, in the DELTA panel) only what that effect changes.
    All delta buttons share the Delta parameter, so they behave like a radio group; clicking the
    lit one switches delta listening off. */
class DeltaButton : public juce::TextButton
{
public:
    DeltaButton (AudioColorProcessor& p, int deltaStage, const juce::String& whatChanges,
                 const juce::String& label = juce::String (juce::CharPointer_UTF8 ("\xce\x94")))
        : juce::TextButton (label), stage (deltaStage)
    {
        setColour (juce::TextButton::buttonOnColourId, theme::magenta);
        help::tag (*this, "delta");
        setTooltip ("Delta: hear only what " + whatChanges + " changes (its output minus its input). "
                    "Raise DELTA GAIN to hear very quiet differences such as dither. Click again to switch off.");
        attachment = std::make_unique<juce::ParameterAttachment> (
            *p.apvts.getParameter (ParamIDs::deltaStage),
            [this] (float v) { setToggleState (juce::roundToInt (v) == stage, juce::dontSendNotification); },
            nullptr);
        attachment->sendInitialUpdate();
        onClick = [this] { attachment->setValueAsCompleteGesture (getToggleState() ? 0.0f : (float) stage); };
    }

    int getStage() const noexcept { return stage; }

private:
    int stage;
    std::unique_ptr<juce::ParameterAttachment> attachment;
};
