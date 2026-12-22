#pragma once

#include "../PluginProcessor.h"
#include "GenreBrowser.h"
#include "Theme.h"

/** "Add reference song" overlay. Three ways to measure a reference:
      STREAMING LINK - paste a Spotify / Apple Music / TIDAL / YouTube Music / YouTube / SoundCloud
                       link: the title and artist are looked up. Then either
                         ANALYSE PREVIEW: the official 30-second preview (Spotify's own, or the same
                           song on Deezer) is fetched and analysed in memory in a second or two, or
                         MEASURE: the whole song is measured while the player plays it into any
                           Windows output - one nobody listens to makes it silent - in the background.
                       Only statistics are kept - the song itself is never saved.
      AUDIO FILE     - a file you own, analysed faster than real time (or drop it on the dialog).
      THIS TRACK     - whatever plays through UTILITYZER in the DAW since the last RESET.
    The measurement runs in the processor, so it carries on if the plugin window is closed. */
class ReferenceDialog : public juce::Component,
                        public juce::FileDragAndDropTarget,
                        private juce::Timer
{
public:
    explicit ReferenceDialog (AudioColorProcessor& p);
    ~ReferenceDialog() override;

    /** tag: suggested genre tag; tags: genre tags to offer. */
    void open (const juce::String& tag, const juce::StringArray& tags);
    void close();

    /** The genre tag was clicked: show the genre browser with this. */
    std::function<void (GenreBrowser::Request)> onBrowse;

    /** Called after a reference was saved: the target key to select, and a message to show. */
    std::function<void (const juce::String& key, const juce::String& message)> onSaved;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dragOver = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { dragOver = false; repaint(); }
    void filesDropped (const juce::StringArray& files, int, int) override;

    /** Snapshot tool helpers. */
    void showSource (int s) { setSource (s); }
    void applyMetadataForTesting (const coach::links::Metadata& md)
    {
        lookupPending = false;
        session.draft.lookedUp = linkInfo.url;
        applyMetadata (md);
    }
    void pollForTesting() { timerCallback(); }
    void setLinkText (const juce::String& t) { linkEditor.setText (t, false); linkEdited(); }

private:
    void timerCallback() override;
    void setSource (int s);
    void layoutSource();
    void linkEdited();
    void applyMetadata (const coach::links::Metadata& md);
    void chooseFile();
    void browseTags();
    void startFile (const juce::File& f);
    void toggleMeasure();
    void togglePreview();
    void refreshDevices();
    juce::String chosenDeviceId() const;
    bool previewPossible() const;
    void save();
    bool currentMeasurement (coach::ReferenceMetrics& m, juce::String& why) const;
    bool dawMeasurement (coach::ReferenceMetrics& m, juce::String& why) const;
    void storeDraft();
    void setAutoField (juce::TextEditor& ed, juce::String& lastAuto, const juce::String& value);
    void paintLinkSource (juce::Graphics&, juce::Rectangle<float>);
    void paintFileSource (juce::Graphics&, juce::Rectangle<float>);
    void paintDawSource (juce::Graphics&, juce::Rectangle<float>);
    void paintResults (juce::Graphics&, juce::Rectangle<float>, const ml::BassImpactSnapshot::Values* v, float truePeakDb);
    static juce::String clock (double seconds);

    AudioColorProcessor& proc;
    coach::ReferenceSession& session;

    std::array<juce::TextButton, 3> sourceTabs;
    juce::TextButton closeButton { "CLOSE" };

    juce::TextEditor linkEditor;
    juce::TextButton pasteButton { "PASTE" }, openButton { "OPEN SONG" }, measureButton { "MEASURE" }, autoStopButton { "AUTO-STOP" };
    juce::TextButton previewButton { "ANALYSE PREVIEW" };
    juce::ComboBox deviceBox;
    std::vector<coach::ReferenceSession::OutputDevice> devices;
    juce::TextButton chooseButton { "CHOOSE FILE..." };
    juce::TextButton resetButton { "RESET METERS" };

    juce::TextEditor nameEditor, artistEditor;
    PickerBox tagBox;
    juce::StringArray ownTags;
    juce::TextButton saveButton { "SAVE REFERENCE" }, cancelButton { "CANCEL" };

    std::unique_ptr<juce::FileChooser> chooser;

    juce::Rectangle<int> box, sourceArea, fieldsArea, footerArea;
    juce::Rectangle<int> linkInfoArea, stepsArea, liveArea, fileInfoArea, resultsArea;
    juce::Rectangle<int> instantHeader, previewLiveArea, previewNoteArea, wholeHeader;
    int source = 0;
    double lastEdit = 0.0;
    bool lookupPending = false, dragOver = false;
    coach::links::LinkInfo linkInfo;
    coach::links::Metadata linkMeta;
    juce::String autoName, autoArtist, footerMessage;
    juce::Colour footerColour;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ReferenceDialog)
};
