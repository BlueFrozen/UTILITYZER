#pragma once

#include "Theme.h"
#include <functional>

/** A question inside the plug-in's window: the action it asks about, or CANCEL. (A message box is a
    window of its own: once the DAW's window covers it, the plug-in seems frozen until it's found.)
    Enter does it; Esc, CANCEL and a click outside leave everything as it was. */
class ConfirmBox : public juce::Component
{
public:
    struct Request
    {
        juce::String title, message, action; // "DELETE REFERENCE SONG", "Delete ...?", "DELETE"
        std::function<void()> onConfirm;
    };

    ConfirmBox();

    /** Shows the question over the whole parent. */
    void ask (Request r);
    void close();
    bool isOpen() const noexcept { return isVisible(); }

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    void confirm();
    juce::TextLayout layOutMessage (float width) const;

    Request request;
    juce::Rectangle<int> box;
    juce::TextButton confirmButton, cancelButton { "CANCEL" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ConfirmBox)
};
