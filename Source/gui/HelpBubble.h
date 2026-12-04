#pragma once

#include "HelpTexts.h"
#include "Theme.h"

namespace help
{
/** Entry text as a juce::String (UTF-8, with the {delta} placeholder turned into the delta sign). */
juce::String text (const char* utf8);

/** First paragraph of an entry: the short explanation for controls without a tooltip. */
juce::String summaryOf (const Entry& e);

//==============================================================================
/** The big window: the detailed explanation behind a control - how the algorithm works and what
    it affects - over a frosted copy of the interface. CLOSE, Esc or a click outside closes it. */
class Window : public juce::Component
{
public:
    Window();
    ~Window() override;

    /** Opens over `host` and fills it (a blurred copy of the host becomes the background). */
    void open (const Entry& entry, juce::Component& host);
    void close();
    bool isOpen() const noexcept { return isVisible(); }
    const Entry* getEntry() const noexcept { return entry; }

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    /** The scrolling text: paragraphs, section headings and labelled list lines. */
    class Body : public juce::Component
    {
    public:
        void setEntry (const Entry* e);
        /** Lays the text out for a width; returns the height it needs. */
        int layoutForWidth (int width);
        void paint (juce::Graphics&) override;

    private:
        struct Block
        {
            juce::TextLayout layout;
            float y = 0.0f;
            bool heading = false;
        };
        const Entry* entry = nullptr;
        std::vector<Block> blocks;
        int laidOutWidth = -1, totalHeight = 0;
    };

    void layoutCard();

    const Entry* entry = nullptr;
    juce::Image backdrop;
    juce::Rectangle<float> card, titleArea;
    juce::TextButton closeButton { "CLOSE" };
    juce::Viewport viewport;
    Body body;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Window)
};

//==============================================================================
/** Hover help, in place of plain tooltips: rest the mouse on a control and a small translucent
    bubble explains it; HOW IT WORKS (or a click on the bubble) opens the detailed window.

    The text is the control's tooltip; the entry comes from its "help" property, from a
    help::Source parent (panels that explain their areas), or from the nearest tagged parent.
    The bubble stays while the mouse is on the control or on the bubble, so it can be reached. */
class Bubble : public juce::Component,
               private juce::Timer
{
public:
    Bubble (juce::Component& host, Window& window);
    ~Bubble() override;

    /** Shows the bubble for a control at once and keeps it until dismiss() (snapshots, tests). */
    void showFor (juce::Component& target, juce::Point<float> mouseInHost);
    void dismiss();

    const Entry* getEntry() const noexcept { return entry; }
    juce::String getText() const { return tip; }

    void paint (juce::Graphics&) override;
    bool hitTest (int x, int y) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    struct Hover
    {
        juce::Component* target = nullptr;
        juce::String tip, id, key;
        bool followMouse = false;
    };

    /** Sees every press and wheel move inside the host: using a control hides its bubble. */
    struct PressWatcher : juce::MouseListener
    {
        explicit PressWatcher (Bubble& b) : bubble (b) {}
        void mouseDown (const juce::MouseEvent& e) override { bubble.controlUsed (e); }
        void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails&) override { bubble.controlUsed (e); }
        Bubble& bubble;
    };

    void timerCallback() override;
    void controlUsed (const juce::MouseEvent& e);
    Hover resolve (juce::Component* under, juce::Point<float> screenPos) const;
    void present (const Hover& h, juce::Point<float> mouseInHost);
    void setContent (const Hover& h);
    void place (juce::Point<float> mouseInHost);
    void stepFade (double dt);
    void openDetails();

    juce::Component& host;
    Window& window;
    PressWatcher pressWatcher { *this };
    juce::Component::SafePointer<juce::Component> target;
    juce::String key, tip;
    const Entry* entry = nullptr;
    bool followMouse = false, pinned = false;

    juce::TextLayout layout;
    float textWidth = 0.0f, textHeight = 0.0f;
    juce::Rectangle<float> linkArea; // local
    bool linkHover = false;

    juce::String candidateKey, suppressedKey;
    double candidateSince = 0.0, leftSince = 0.0, hiddenAt = -10.0, lastTime = 0.0;
    float alpha = 0.0f, alphaTarget = 0.0f;

    static constexpr float margin = 12.0f;  // room for the drop shadow around the body
    static constexpr float pad = 12.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Bubble)
};
} // namespace help
