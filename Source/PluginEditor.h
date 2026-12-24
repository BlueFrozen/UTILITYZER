#pragma once

#include "PluginProcessor.h"
#include "gui/Theme.h"
#include "gui/UIState.h"
#include "gui/AnalysisHub.h"
#include "gui/FineSlider.h"
#include "gui/SpectrumView.h"
#include "gui/ScopeView.h"
#include "gui/LoudnessPanel.h"
#include "gui/BandStrip.h"
#include "gui/BassPanel.h"
#include "gui/CoachPanel.h"
#include "gui/PreviewPanel.h"
#include "gui/UtilityPanel.h"
#include "gui/WidthPanel.h"
#include "gui/VectorScope.h"
#include "gui/ChainPanel.h"
#include "gui/DeltaPanel.h"
#include "gui/ReferenceDialog.h"
#include "gui/GenreBrowser.h"
#include "gui/ABPanel.h"
#include "gui/SystemPanel.h"
#include "gui/HelpBubble.h"
#include "gui/ScalePanel.h"

/** Everything you see, laid out at the design size (1360 x 840 logical pixels). The editor
    scales it to the window, so dragging the corner zooms the whole interface. */
class AudioColorView : public juce::Component,
                       private juce::Timer,
                       private juce::Value::Listener
{
public:
    explicit AudioColorView (AudioColorProcessor&);
    ~AudioColorView() override;

    static constexpr int designWidth = 1360, designHeight = 840;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;

    /** Advances all views by one frame (used by the timer, and by the snapshot tool). */
    void tick (double nowSeconds);

    enum Page { analyzerPage = 0, utilityPage = 1 };

    ReferenceDialog& getReferenceDialog() noexcept { return referenceDialog; }
    DeltaPanel& getDeltaPanel() noexcept { return deltaPanel; }
    ABPanel& getABPanel() noexcept { return abPanel; }
    SystemPanel& getSystemPanel() noexcept { return systemPanel; }
    void openSystemPanel();
    CoachPanel& getCoachPanel() noexcept { return coachPanel; }
    GenreBrowser& getGenreBrowser() noexcept { return genreBrowser; }
    ConfirmBox& getConfirmBox() noexcept { return confirmBox; }
    juce::LookAndFeel& getLookAndFeelInstance() noexcept { return lnf; }

    help::Bubble& getHelpBubble() noexcept { return helpBubble; }
    help::Window& getHelpWindow() noexcept { return helpWindow; }
    /** Opens the detailed explanation of an entry (false if there is none). */
    bool openHelp (const juce::String& id);

private:
    void timerCallback() override;
    void valueChanged (juce::Value&) override;
    void updateViewButtons();
    void updateListenButtons (int index);
    void updatePage();
    void updateDeltaBadge();
    void updateRefBadge();
    void openGenreBrowser (GenreBrowser::Request r);
    void layoutAnalyzer (juce::Rectangle<int> r);
    void layoutUtility (juce::Rectangle<int> r);
    bool isUtilityLit() const;
    void setupSlider (juce::Slider& s, double lo, double hi, double interval, double centre,
                      const juce::Identifier& id, std::function<juce::String (double)> text);

    AudioColorProcessor& proc;
    juce::SharedResourcePointer<theme::Fonts> fonts; // embedded typefaces + texture, alive while a window is open
    theme::LookAndFeel lnf;
    AnalysisHub hub;

    // header
    std::array<juce::TextButton, 2> pageTabs;
    std::array<juce::TextButton, ui::numViewModes> viewButtons;
    std::array<juce::TextButton, 5> listenButtons;
    juce::TextButton resetButton { "RESET" }, deltaBadge, refBadge, infoButton { "i" };
    std::unique_ptr<juce::ParameterAttachment> listenAttachment;
    juce::Value viewValue, refreshValue, pageValue;

    // spectrum controls
    juce::ComboBox fftSize, tilt, range;
    FineSlider response;
    juce::TextButton peakHold { "PEAK HOLD" };

    // scope controls
    FineSlider scopeWindow, scopeRefresh, scopeZoom;
    juce::TextButton trigger { "TRIGGER" }, freeze { "FREEZE" };

    // analyzer page
    SpectrumView spectrum;
    BandStrip bands;
    ScopeView scope;
    LoudnessPanel loudness;
    ScalePanel scalePanel;
    ChainPanel chainPanel;
    BassPanel bass;
    CoachPanel coachPanel;

    // utility page
    UtilityPanel utilityPanel;
    WidthPanel widthPanel;
    VectorScope vectorScope;
    PreviewPanel preview;
    DeltaPanel deltaPanel;

    // both pages
    ABPanel abPanel;

    ReferenceDialog referenceDialog; // overlays, on top of everything
    SystemPanel systemPanel;
    GenreBrowser genreBrowser;       // (also opens from the reference dialog)
    ConfirmBox confirmBox;

    // hover help: a translucent bubble on every control, and the detailed window behind it
    help::Window helpWindow;
    help::Bubble helpBubble { *this, helpWindow };

    void paintChassis (juce::Graphics& g);
    static juce::ColourGradient rainbow (float x0, float x1);

    struct Caption { juce::Rectangle<int> area; juce::String text; };
    theme::CachedBackground chassis;
    std::vector<Caption> captions;
    juce::Rectangle<int> headerArea, logoArea;
    float logoFontSize = 22.0f;

    double lastTick = 0.0, lastSlow = 0.0, lastCoach = 0.0;
    int timerHz = 0, shownViewMode = -1, currentPage = analyzerPage, shownDelta = -1;
    bool utilityLit = false, shownRef = false, covered = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AudioColorView)
};

//==============================================================================
/** The plug-in window: holds the view and scales it. Drag the corner to zoom the whole interface
    (fixed proportions, 60 % - 600 %); a size the user chose is saved with the session, otherwise the
    window opens as large as the screen it appears on allows. */
class AudioColorEditor : public juce::AudioProcessorEditor
{
public:
    explicit AudioColorEditor (AudioColorProcessor&);
    ~AudioColorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr float minScale = (float) ui::minUiScale, maxScale = (float) ui::maxUiScale; // (6x: an 8K screen)
    /** Zoom of a window the user hasn't sized: the largest that fits the screen it opens on - the
        same share of any screen, whatever its resolution or aspect ratio. */
    static float defaultScale();
    /** The largest zoom whose window fits (92 % of) the screen it opens on. */
    static float largestFittingScale();
    float getScale() const noexcept { return scale; }

    AudioColorView& getView() noexcept { return view; }
    ReferenceDialog& getReferenceDialog() noexcept { return view.getReferenceDialog(); }
    DeltaPanel& getDeltaPanel() noexcept { return view.getDeltaPanel(); }
    ABPanel& getABPanel() noexcept { return view.getABPanel(); }
    SystemPanel& getSystemPanel() noexcept { return view.getSystemPanel(); }
    void openSystemPanel() { view.openSystemPanel(); }
    CoachPanel& getCoachPanel() noexcept { return view.getCoachPanel(); }
    GenreBrowser& getGenreBrowser() noexcept { return view.getGenreBrowser(); }
    void tick (double nowSeconds) { view.tick (nowSeconds); }

private:
    bool sizing = false; // the constructor is setting the size: not the user's choice
    AudioColorProcessor& proc;
    AudioColorView view;
    float scale = 1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AudioColorEditor)
};
