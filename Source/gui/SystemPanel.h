#pragma once

#include "Theme.h"
#include "../system/SystemSecurity.h"

/** "i" overlay: version, the Windows security features UTILITYZER works with (TPM 2.0, Memory
    integrity), and how this build is protected. Click outside, CLOSE or Esc to dismiss. */
class SystemPanel : public juce::Component
{
public:
    SystemPanel();

    void open();
    void close();
    /** Shows another build's facts (previews / snapshots). */
    void openWith (const sys::BuildInfo& b);

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    void mouseDown (const juce::MouseEvent&) override;

    static juce::String productLine();

private:
    struct Row { juce::String name, value; juce::Colour colour; };
    static float cardHeight (float width, const std::vector<Row>& rows, const juce::String& note);
    float paintCard (juce::Graphics& g, juce::Rectangle<float> area, const juce::String& title,
                     const std::vector<Row>& rows, const juce::String& note) const;
    static std::vector<Row> rowsFor (const std::vector<sys::Fact>& facts);
    juce::String windowsNote() const;
    juce::String buildNote() const;

    sys::BuildInfo build;
    juce::Rectangle<int> box;
    juce::TextButton copyButton { "COPY REPORT" }, closeButton { "CLOSE" };
    juce::String flashText;
};
