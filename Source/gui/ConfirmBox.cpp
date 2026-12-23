#include "ConfirmBox.h"

namespace
{
constexpr int marginX = 22, marginY = 16, titleH = 24, gap = 8, buttonH = 28;
}

ConfirmBox::ConfirmBox()
{
    setWantsKeyboardFocus (true);
    confirmButton.getProperties().set ("accent", (juce::int64) theme::bad.getARGB());
    confirmButton.onClick = [this] { confirm(); };
    cancelButton.onClick = [this] { close(); };
    for (auto* b : { &confirmButton, &cancelButton })
    {
        b->setWantsKeyboardFocus (false); // Enter and Esc belong to the question
        addAndMakeVisible (b);
    }
    setVisible (false);
}

void ConfirmBox::ask (Request r)
{
    request = std::move (r);
    confirmButton.setButtonText (request.action);
    if (auto* parent = getParentComponent())
        setBounds (parent->getLocalBounds()); // covers the whole (scaled) view
    resized();
    setVisible (true);
    toFront (true);
    repaint();
}

void ConfirmBox::close()
{
    theme::releaseKeyboard (*this);
    setVisible (false);
    request = {};
}

void ConfirmBox::confirm()
{
    const auto action = request.onConfirm;
    close();
    if (action)
        action();
}

bool ConfirmBox::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::escapeKey)
        close();
    else if (k == juce::KeyPress::returnKey)
        confirm();
    else
        return false;
    return true;
}

void ConfirmBox::mouseDown (const juce::MouseEvent& e)
{
    if (! box.contains (e.getPosition()))
        close();
}

juce::TextLayout ConfirmBox::layOutMessage (float width) const
{
    juce::AttributedString s;
    s.setWordWrap (juce::AttributedString::byWord);
    s.setLineSpacing (3.0f);
    s.append (request.message, theme::font (15.0f), theme::text);
    juce::TextLayout layout;
    layout.createLayout (s, width);
    return layout;
}

void ConfirmBox::resized()
{
    const int w = juce::jmin (480, getWidth() - 40);
    const int textH = (int) std::ceil (layOutMessage ((float) (w - 2 * marginX)).getHeight());
    const int h = juce::jmin (2 * marginY + titleH + gap + textH + 2 * gap + buttonH, getHeight() - 40);
    box = getLocalBounds().withSizeKeepingCentre (w, h);
    auto buttons = box.reduced (marginX, marginY).removeFromBottom (buttonH);
    confirmButton.setBounds (buttons.removeFromRight (108));
    buttons.removeFromRight (8);
    cancelButton.setBounds (buttons.removeFromRight (92));
}

void ConfirmBox::paint (juce::Graphics& g)
{
    g.fillAll (theme::bg.withAlpha (0.84f));

    const auto bx = box.toFloat();
    const auto shape = theme::chamfer (bx, 14.0f);
    g.setColour (theme::panel);
    g.fillPath (shape);
    theme::textureFill (g, shape);
    g.setColour (theme::bad.withAlpha (0.7f));
    g.strokePath (shape, juce::PathStrokeType (1.0f));
    g.fillRect (bx.getX() + 20.0f, bx.getY(), 60.0f, 2.0f);

    auto r = box.reduced (marginX, marginY).toFloat();
    g.setFont (theme::label (14.0f));
    g.setColour (theme::bad);
    g.drawText (request.title, r.removeFromTop ((float) titleH), juce::Justification::centredLeft, true);
    r.removeFromTop ((float) gap);
    r.removeFromBottom ((float) (buttonH + 2 * gap));
    juce::Graphics::ScopedSaveState clip (g);
    g.reduceClipRegion (r.expanded (2.0f).toNearestInt());
    layOutMessage (r.getWidth()).draw (g, r);
}
