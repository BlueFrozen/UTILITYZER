#include "SystemPanel.h"

#ifndef AUDIOCOLOR_VERSION
 #define AUDIOCOLOR_VERSION "dev"
#endif

namespace
{
const juce::String dot (juce::CharPointer_UTF8 ("  \xc2\xb7  "));
}

SystemPanel::SystemPanel()
{
    setWantsKeyboardFocus (true);

    copyButton.setTooltip ("Copy this report as text (for support or your own notes)");
    copyButton.onClick = [this]
    {
        juce::SystemClipboard::copyTextToClipboard (sys::reportText (report, productLine()));
        flashText = "Copied to the clipboard";
        repaint();
    };
    coreButton.setTooltip ("Open Windows Security > Device security > Core isolation (memory integrity)");
    coreButton.onClick = [] { juce::Process::openDocument ("windowsdefender://coreisolation", {}); };
    closeButton.getProperties().set ("accent", (juce::int64) theme::cyan.getARGB());
    closeButton.onClick = [this] { close(); };
    for (auto* b : { &copyButton, &coreButton, &closeButton })
        addAndMakeVisible (b);
}

juce::String SystemPanel::productLine()
{
    return juce::String ("UTILITYZER ") + AUDIOCOLOR_VERSION + " by AudioColor" + dot + "VST3" + dot + juce::SystemStats::getJUCEVersion()
           + dot + (sizeof (void*) == 8 ? "64-bit" : "32-bit");
}

void SystemPanel::open()
{
    openWith (sys::querySecurity());
}

void SystemPanel::openWith (const sys::SecurityReport& r)
{
    report = r;
    flashText = {};
    coreButton.setVisible (report.windows);
    if (auto* parent = getParentComponent())
        setBounds (parent->getLocalBounds()); // covers the whole (scaled) view
    setVisible (true);
    toFront (true);
    resized();
    repaint();
}

void SystemPanel::close()
{
    setVisible (false);
}

bool SystemPanel::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::escapeKey)
    {
        close();
        return true;
    }
    return false;
}

void SystemPanel::mouseDown (const juce::MouseEvent& e)
{
    if (! box.contains (e.getPosition()))
        close();
}

void SystemPanel::resized()
{
    const int w = juce::jmin (660, getWidth() - 40);
    // fit the content: title + subtitle, the cards, the buttons
    const float cardW = (float) (w - 44);
    float content = 16.0f + 22.0f + 16.0f + 10.0f + 10.0f + 26.0f + 16.0f;
    content += cardHeight (cardW, computerRows(), computerNote()) + 8.0f;
    content += cardHeight (cardW, binaryRows(), binaryNote()) + 8.0f;
    if (report.windows)
        content += cardHeight (cardW, hostRows(), hostNote()) + 8.0f;
    const int h = juce::jmin ((int) std::ceil (content), getHeight() - 40);
    box = getLocalBounds().withSizeKeepingCentre (w, h);
    auto buttons = box.reduced (22, 16).removeFromBottom (26);
    closeButton.setBounds (buttons.removeFromRight (88));
    buttons.removeFromRight (8);
    if (coreButton.isVisible())
    {
        coreButton.setBounds (buttons.removeFromRight (132));
        buttons.removeFromRight (8);
    }
    copyButton.setBounds (buttons.removeFromRight (112));
}

//==============================================================================
std::vector<SystemPanel::Row> SystemPanel::computerRows() const
{
    using sys::Tri;
    std::vector<Row> rows;
    if (! report.windows)
        return rows;

    const auto& r = report;
    if (r.tpm == Tri::yes)
        rows.push_back ({ "TPM", r.tpmVersion == 2 ? "TPM 2.0 present" : "TPM " + juce::String (r.tpmVersion == 1 ? "1.2" : "?") + " present",
                          r.tpmVersion == 2 ? theme::good : theme::info });
    else
        rows.push_back ({ "TPM", r.tpm == Tri::no ? "no TPM found" : "couldn't be read", r.tpm == Tri::no ? theme::info : theme::faint });

    rows.push_back ({ "Memory integrity (HVCI)",
                      r.memoryIntegrity == Tri::yes ? juce::String ("on") + (r.memoryIntegrityAudit ? " (audit mode)" : "")
                      : r.memoryIntegrity == Tri::no ? juce::String ("off") : juce::String ("couldn't be read"),
                      r.memoryIntegrity == Tri::yes ? theme::good : r.memoryIntegrity == Tri::no ? theme::info : theme::faint });
    return rows;
}

juce::String SystemPanel::computerNote() const
{
    if (! report.windows)
        return "TPM 2.0 and Memory integrity are Windows features. On " + report.os
               + ", UTILITYZER is an ordinary user-space plug-in: there is nothing to configure.";
    return "UTILITYZER needs neither and works with both turned on: it is a user-mode plug-in without kernel drivers, "
           "and it keeps nothing in the TPM. If Windows says memory integrity can't be turned on, an incompatible driver "
           "is the cause - Core isolation details in Windows Security lists it (older hardware drivers are the usual culprits).";
}

std::vector<SystemPanel::Row> SystemPanel::binaryRows() const
{
    using sys::Tri;
    const auto& r = report;
    auto yesNo = [] (Tri t, const juce::String& yes, const juce::String& no)
    {
        return Row { {}, t == Tri::yes ? yes : t == Tri::no ? no : juce::String ("couldn't be read"),
                     t == Tri::yes ? theme::good : t == Tri::no ? theme::warn : theme::faint };
    };

    std::vector<Row> rows;
    rows.push_back ({ "Kernel drivers", "none - user-mode VST3 plug-in", theme::good });
    if (! r.windows)
        return rows;

    auto add = [&rows] (const juce::String& name, Row row)
    {
        row.name = name;
        rows.push_back (row);
    };
    add ("ASLR", yesNo (r.aslr, r.highEntropy == Tri::yes ? "yes, high-entropy" : "yes", "no"));
    add ("DEP / NX", yesNo (r.dep, "yes", "no"));
    add ("Control Flow Guard", yesNo (r.cfg, "yes", "not in this build"));
    add ("CET shadow stack", yesNo (r.cet, "compatible", "not marked compatible"));
    return rows;
}

juce::String SystemPanel::binaryNote() const
{
    using sys::Tri;
    if (! report.windows)
        return report.binary;
    if (report.cfg == Tri::no || report.cet == Tri::no)
        return "This build comes from the MinGW toolchain, which doesn't add Control Flow Guard or the CET flag; builds made "
               "with Visual Studio (the included GitHub workflow) have both. Neither is needed for memory integrity or TPM 2.0.";
    return "Built with the Windows exploit mitigations: memory bugs are much harder to exploit, and the plug-in loads in hosts "
           "that enforce them.";
}

juce::String SystemPanel::hostNote() const
{
    return "What the host process runs with - set by the DAW, shown for reference.";
}

std::vector<SystemPanel::Row> SystemPanel::hostRows() const
{
    using sys::Tri;
    const auto& r = report;
    auto onOff = [] (const juce::String& name, Tri t, const juce::String& extra = {})
    {
        return Row { name, t == Tri::yes ? "on" + extra : t == Tri::no ? juce::String ("off") : juce::String ("unknown"),
                     t == Tri::yes ? theme::good : t == Tri::no ? theme::info : theme::faint };
    };
    std::vector<Row> rows;
    if (! report.windows)
        return rows;
    rows.push_back (onOff ("DEP", r.hostDep));
    rows.push_back (onOff ("ASLR", r.hostAslr));
    rows.push_back (onOff ("Control Flow Guard", r.hostCfg));
    rows.push_back (onOff ("Hardware stack protection", r.hostShadowStack, r.hostShadowStackStrict ? " (strict)" : ""));
    return rows;
}

float SystemPanel::cardHeight (float width, const std::vector<Row>& rows, const juce::String& note)
{
    constexpr float rowH = 19.0f, pad = 10.0f;
    float h = pad + 16.0f + rowH * (float) rows.size();
    if (note.isNotEmpty())
    {
        juce::AttributedString s;
        s.append (note, theme::font (12.0f), theme::dim);
        juce::TextLayout layout;
        layout.createLayout (s, width - 2.0f * pad - 6.0f);
        h += 5.0f + layout.getHeight();
    }
    return h + pad;
}

float SystemPanel::paintCard (juce::Graphics& g, juce::Rectangle<float> area, const juce::String& title,
                              const std::vector<Row>& rows, const juce::String& note) const
{
    constexpr float rowH = 19.0f, pad = 10.0f;
    const float h = cardHeight (area.getWidth(), rows, note);
    juce::TextLayout layout;
    if (note.isNotEmpty())
    {
        juce::AttributedString s;
        s.append (note, theme::font (12.0f), theme::dim);
        layout.createLayout (s, area.getWidth() - 2.0f * pad - 6.0f);
    }

    const auto card = area.withHeight (h);
    const auto shape = theme::chamfer (card, 8.0f);
    g.setColour (theme::panelHi);
    g.fillPath (shape);
    g.setColour (theme::edge);
    g.strokePath (shape, juce::PathStrokeType (1.0f));
    g.setColour (theme::cyan);
    g.fillRect (card.getX() + 10.0f, card.getY() - 0.5f, 26.0f, 2.0f);

    auto a = card.reduced (pad + 3.0f, pad);
    g.setFont (theme::label (10.5f));
    g.setColour (theme::cyan);
    g.drawText (title, a.removeFromTop (16.0f), juce::Justification::centredLeft, true);

    const float nameW = juce::jmin (220.0f, a.getWidth() * 0.45f);
    for (auto& row : rows)
    {
        auto line = a.removeFromTop (rowH);
        g.setFont (theme::font (12.5f));
        g.setColour (theme::dim);
        g.drawText (row.name, line.removeFromLeft (nameW), juce::Justification::centredLeft, true);
        g.setColour (row.colour);
        theme::diamond (g, { line.getX() + 5.0f, line.getCentreY() }, 3.5f);
        g.setFont (theme::font (12.5f, true));
        g.drawText (row.value, line.withTrimmedLeft (16.0f), juce::Justification::centredLeft, true);
    }
    if (note.isNotEmpty())
    {
        a.removeFromTop (5.0f);
        layout.draw (g, a.withHeight (layout.getHeight()));
    }
    return h;
}

void SystemPanel::paint (juce::Graphics& g)
{
    g.fillAll (theme::bg.withAlpha (0.84f));

    const auto bx = box.toFloat();
    const auto shape = theme::chamfer (bx, 14.0f);
    g.setColour (theme::panel);
    g.fillPath (shape);
    theme::textureFill (g, shape);
    g.setColour (theme::cyan.withAlpha (0.6f));
    g.strokePath (shape, juce::PathStrokeType (1.0f));
    g.fillRect (bx.getX() + 20.0f, bx.getY(), 60.0f, 2.0f);

    auto r = box.reduced (22, 16).toFloat();
    auto buttonsRow = r.removeFromBottom (26.0f);
    r.removeFromBottom (10.0f);

    g.setFont (theme::label (14.0f));
    g.setColour (theme::cyan);
    g.drawText ("SYSTEM & SECURITY", r.removeFromTop (22.0f), juce::Justification::centredLeft);
    g.setFont (theme::font (12.0f));
    g.setColour (theme::dim);
    g.drawText (productLine() + dot + report.os, r.removeFromTop (16.0f), juce::Justification::centredLeft, true);
    r.removeFromTop (10.0f);

    const auto host = report.host.isNotEmpty() ? report.host.upToLastOccurrenceOf (".", false, false).toUpperCase()
                                               : juce::String ("HOST");
    struct Card { juce::String title; std::vector<Row> rows; juce::String note; };
    std::vector<Card> cards;
    cards.push_back ({ "THIS COMPUTER: TPM 2.0 & MEMORY INTEGRITY", computerRows(), computerNote() });
    cards.push_back ({ "UTILITYZER (THIS BINARY)", binaryRows(), binaryNote() });
    if (report.windows)
        cards.push_back ({ "YOUR DAW: " + host, hostRows(), hostNote() });

    for (auto& c : cards)
    {
        if (r.getHeight() < 30.0f)
            break;
        const float h = paintCard (g, r, c.title, c.rows, c.note);
        r.removeFromTop (h + 8.0f);
    }

    if (flashText.isNotEmpty())
    {
        g.setFont (theme::font (12.0f));
        g.setColour (theme::good);
        g.drawText (flashText, buttonsRow, juce::Justification::centredLeft, true);
    }
}
