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
        juce::SystemClipboard::copyTextToClipboard (sys::reportText (build, productLine()));
        flashText = "Copied to the clipboard";
        repaint();
    };
    closeButton.getProperties().set ("accent", (juce::int64) theme::cyan.getARGB());
    closeButton.onClick = [this] { close(); };
    for (auto* b : { &copyButton, &closeButton })
        addAndMakeVisible (b);
}

juce::String SystemPanel::productLine()
{
    return juce::String ("UTILITYZER ") + AUDIOCOLOR_VERSION + " by AudioColor" + dot + "VST3" + dot + juce::SystemStats::getJUCEVersion()
           + dot + (sizeof (void*) == 8 ? "64-bit" : "32-bit");
}

void SystemPanel::open()
{
    openWith (sys::thisBuild());
}

void SystemPanel::openWith (const sys::BuildInfo& b)
{
    build = b;
    flashText = {};
    if (auto* parent = getParentComponent())
        setBounds (parent->getLocalBounds()); // covers the whole (scaled) view
    setVisible (true);
    toFront (true);
    resized();
    repaint();
}

void SystemPanel::close()
{
    theme::releaseKeyboard (*this);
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
    content += cardHeight (cardW, rowsFor (sys::supportFacts (build)), windowsNote()) + 8.0f;
    content += cardHeight (cardW, rowsFor (sys::buildFacts (build)), buildNote()) + 8.0f;
    const int h = juce::jmin ((int) std::ceil (content), getHeight() - 40);
    box = getLocalBounds().withSizeKeepingCentre (w, h);
    auto buttons = box.reduced (22, 16).removeFromBottom (26);
    closeButton.setBounds (buttons.removeFromRight (88));
    buttons.removeFromRight (8);
    copyButton.setBounds (buttons.removeFromRight (112));
}

//==============================================================================
std::vector<SystemPanel::Row> SystemPanel::rowsFor (const std::vector<sys::Fact>& facts)
{
    std::vector<Row> rows;
    for (auto& f : facts)
        rows.push_back ({ f.name, f.value, f.good ? theme::good : theme::warn });
    return rows;
}

juce::String SystemPanel::windowsNote() const
{
    if (! build.windows)
        return "TPM 2.0 and Memory integrity are Windows features. On " + build.os
               + ", UTILITYZER is an ordinary user-space plug-in: there is nothing to configure.";
    return "Leave everything in Windows Security > Device security turned on. If Windows says Memory integrity can't be turned "
           "on, an old hardware driver is the cause: Core isolation details lists it. To see your TPM, run tpm.msc.";
}

juce::String SystemPanel::buildNote() const
{
    if (! build.windows)
        return {};
    if (! build.hardened)
        return "This build comes from the MinGW toolchain, which doesn't add Control Flow Guard or the CET flag; the released "
               "builds (Visual Studio) have both. Neither is needed for Memory integrity or TPM 2.0.";
    return "These are the Windows exploit mitigations the plug-in is built with. UTILITYZER only states facts about itself: it "
           "doesn't inspect your PC or your DAW.";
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
    g.drawText (productLine() + dot + build.os, r.removeFromTop (16.0f), juce::Justification::centredLeft, true);
    r.removeFromTop (10.0f);

    struct Card { juce::String title; std::vector<Row> rows; juce::String note; };
    const Card cards[] = { { build.windows ? "WORKS WITH WINDOWS SECURITY FULLY ON" : "TPM 2.0 & MEMORY INTEGRITY",
                             rowsFor (sys::supportFacts (build)), windowsNote() },
                           { "THIS BUILD OF UTILITYZER", rowsFor (sys::buildFacts (build)), buildNote() } };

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
