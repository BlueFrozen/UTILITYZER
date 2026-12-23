#pragma once

#include "AnalysisHub.h"
#include "ConfirmBox.h"
#include "GenreBrowser.h"
#include "Theme.h"
#include "UIState.h"
#include "../coach/References.h"
#include "../coach/ReferenceLinks.h"

/** Right-hand judging panel:
      FEEDBACK - plain-language low-end feedback (band balance, mono, punch, consistency, notes)
      COMPARE - bass LUFS / RMS / peak / crest / impact on the song vs the selected target
    Both judge against one target: a genre preset, the average of your captured songs for a
    genre tag, or a single captured song. */
class CoachPanel : public juce::Component
{
public:
    CoachPanel (AnalysisHub& hub, AudioColorProcessor& proc);
    ~CoachPanel() override;

    void refresh();
    void paint (juce::Graphics&) override;

    /** "+ REFERENCE" pressed: suggested genre tag + the tags to offer. */
    std::function<void (const juce::String& tag, const juce::StringArray& tags)> onAddReference;

    /** The target selector was clicked: show the genre browser with this. */
    std::function<void (GenreBrowser::Request)> onBrowse;

    /** Something can't be undone: ask first. */
    std::function<void (ConfirmBox::Request)> onConfirm;

    /** A reference was saved elsewhere (the Add Reference dialog): reload and select it. */
    void referenceSaved (const juce::String& key, const juce::String& message);
    /** Deletes one song ("ref:<id>") or all of a genre tag ("avg:<tag>") and selects what is nearest. */
    void deleteReferences (const juce::String& key);
    /** The same, after asking. */
    void askToDelete (const juce::String& key);
    void resized() override;

    /** The target everything is judged against (genre preset, tag average or one song). */
    coach::Target currentTarget() const;

    //==========================================================================
    /** Scrollable list of finding cards (also used by the Bass Room's TIPS view). */
    class FindingsList : public juce::Component
    {
    public:
        void setFindings (std::vector<coach::Finding> f, int width);
        void paint (juce::Graphics&) override;
        static float cardHeight (const coach::Finding& f, float width);
        static void paintCard (juce::Graphics& g, const coach::Finding& f, juce::Rectangle<float> card);

    private:
        std::vector<coach::Finding> findings;
        std::vector<float> heights;
    };

private:
    //==========================================================================
    class CompareView : public juce::Component, public juce::TooltipClient
    {
    public:
        void setData (std::vector<coach::CompareRow> rows, std::vector<coach::Finding> findings,
                      const juce::String& header, int width);
        void paint (juce::Graphics&) override;
        juce::String getTooltip() override;

    private:
        static constexpr float headerH = 34.0f, rowH = 21.0f;
        std::vector<coach::CompareRow> rows;
        std::vector<coach::Finding> findings;
        std::vector<float> findingHeights;
        juce::String header;
    };

    //==========================================================================
    void rebuildTargets();
    void browseTargets();
    juce::String averageText (const juce::String& tag) const;
    void syncTargetCombo();
    juce::String currentKey() const;
    void setKey (const juce::String& key);
    void openCapture();
    void showMenu();
    void flash (const juce::String& msg, double seconds = 4.0);
    void updateTabs();

    AnalysisHub& hub;
    AudioColorProcessor& proc;
    coach::ReferenceLibrary library;

    juce::TextButton coachTab { "FEEDBACK" }, compareTab { "COMPARE" }, captureButton { "CAPTURE" }, menuButton { "..." };
    PickerBox target;
    juce::ComboBox mode;
    juce::StringArray targetKeys;
    juce::Viewport coachViewport, compareViewport;
    FindingsList list;
    CompareView compare;

    juce::String status, flashMessage;
    juce::Colour statusColour;
    double flashUntil = 0.0;
};
