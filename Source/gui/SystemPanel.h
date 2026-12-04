#pragma once

#include "Theme.h"
#include "../system/SystemSecurity.h"

/** "i" overlay: version, and Windows security as it concerns the plug-in - TPM 2.0 and Memory
    integrity on this computer, the exploit mitigations of UTILITYZER's binary, and those of the
    host process. Click outside, CLOSE or Esc to dismiss. */
class SystemPanel : public juce::Component
{
public:
    SystemPanel();

    void open();
    void close();
    /** Shows a given report instead of querying this computer (previews / snapshots). */
    void openWith (const sys::SecurityReport& r);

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
    std::vector<Row> computerRows() const;
    std::vector<Row> binaryRows() const;
    std::vector<Row> hostRows() const;
    juce::String computerNote() const;
    juce::String binaryNote() const;
    juce::String hostNote() const;

    sys::SecurityReport report;
    juce::Rectangle<int> box;
    juce::TextButton copyButton { "COPY REPORT" }, coreButton { "CORE ISOLATION" }, closeButton { "CLOSE" };
    juce::String flashText;
};
