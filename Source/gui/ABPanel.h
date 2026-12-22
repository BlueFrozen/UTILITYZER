#pragma once

#include "../PluginProcessor.h"
#include "Theme.h"
#include "UIState.h"

/** A/B strip: switch between A (your master, through the whole chain) and B (a reference song played
    inside UTILITYZER), loudness-matched so you compare tone and punch, not level.

      FREE  the reference plays on its own and continues where you left it
      CUE   like FREE, but every press of B restarts the reference at its cue point
      SYNC  B follows the DAW's playhead (project 0:00 = the reference's cue point)

    Click / drag the waveform to seek, right-click (or Alt-click) to set the cue point.
    Drop an audio file on the strip, or LOAD one (also: songs you saved as references). */
class ABPanel : public juce::Component,
                public juce::FileDragAndDropTarget,
                public juce::TooltipClient
{
public:
    explicit ABPanel (AudioColorProcessor& proc);
    ~ABPanel() override;

    void refresh();
    void paint (juce::Graphics&) override;
    void resized() override;

    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    juce::String getTooltip() override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray&, int, int) override;
    void fileDragExit (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray& files, int, int) override;

    void loadFile (const juce::File& f);
    static bool isAudioFile (const juce::String& path);

    /** Preferred height in the layout. */
    static constexpr int preferredHeight = 78;

private:
    void setB (bool b);
    void showLoadMenu();
    void chooseFile();
    void eject();
    void setMode (int m);
    void updateButtons();
    double secondsAt (float x) const;
    float xAt (double seconds) const;

    AudioColorProcessor& proc;
    juce::TextButton aButton { "A  MIX" }, bButton { "B  REF" }, loadButton { "LOAD" }, ejectButton { "EJECT" },
        matchButton { "MATCH" };
    std::array<juce::TextButton, coach::ReferencePlayer::numModes> modeButtons;
    std::unique_ptr<juce::FileChooser> chooser;

    std::shared_ptr<const coach::ReferencePlayer::Track> track;
    juce::Rectangle<float> waveArea, infoArea;
    juce::Point<float> hover { -1.0f, -1.0f };
    juce::String failure; // why the last file was refused, while the song before it stays
    double failedAt = 0.0;
    juce::String shownStatus;
    bool dragOver = false, shownB = false, shownMatch = true;
    int shownMode = -1;
    double shownPos = -1.0, shownCue = -1.0;
    float shownGainDb = 0.0f;
    theme::CachedBackground background;
};
