#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

/** Every knob and slider of the plug-in. With Shift (or Ctrl / Cmd) held the mouse and its wheel move it ten
    times finer; the key can come and go in the middle of a drag. (JUCE's own way for this, its velocity mode,
    all but stands still at the speed of a careful hand.) */
class FineSlider : public juce::Slider
{
public:
    FineSlider() { setVelocityModeParameters (1.0, 1, 0.0, false); } // JUCE's way: off, whatever key is held

    static bool isFine (const juce::ModifierKeys& m) { return m.isShiftDown() || m.isCtrlDown() || m.isCommandDown(); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        real = moved = e.position;
        juce::Slider::mouseDown (e);
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        moved += (e.position - real) * (isFine (e.mods) ? 0.1f : 1.0f);
        real = e.position;
        juce::Slider::mouseDrag (e.withNewPosition (moved));
    }

    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& details) override
    {
        auto wheel = details;
        if (isFine (e.mods))
        {
            wheel.deltaX *= 0.1f;
            wheel.deltaY *= 0.1f;
        }
        juce::Slider::mouseWheelMove (e, wheel);
    }

private:
    juce::Point<float> real, moved; // where the mouse is, and where the slider thinks it is
};
