#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

/** The size of the pictures (1360 x 840), or what fits this computer's screen: a test machine's can be
    small, and the mouse can't reach what is off the screen (macOS asks its window server what is under it). */
inline juce::Rectangle<int> onScreenBounds()
{
    const auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay();
    const auto area = display != nullptr ? display->userArea : juce::Rectangle<int> (1360, 840);
    const double fit = juce::jlimit (0.6, 1.0, juce::jmin (area.getWidth() / 1360.0, area.getHeight() / 840.0));
    return { area.getX(), area.getY(), juce::roundToInt (1360 * fit), juce::roundToInt (840 * fit) };
}

/** Shows a plug-in window there, for tests with the mouse. */
inline void openOnScreen (juce::AudioProcessorEditor& editor)
{
    const auto b = onScreenBounds();
    editor.setSize (b.getWidth(), b.getHeight());
    editor.addToDesktop (juce::ComponentPeer::windowAppearsOnTaskbar);
    editor.setTopLeftPosition (b.getPosition());
    editor.setVisible (true);
}
