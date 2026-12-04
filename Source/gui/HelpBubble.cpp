#include "HelpBubble.h"

namespace help
{
juce::String text (const char* utf8)
{
    // the sources stay ASCII; the symbols are all in the interface's typeface
    auto sym = [] (int c) { return juce::String::charToString ((juce::juce_wchar) c); };
    return juce::String::fromUTF8 (utf8)
        .replace ("{delta}", sym (0x0394))
        .replace ("{x}", sym (0x00d7))
        .replace ("{2}", sym (0x00b2))
        .replace ("{sqrt}", sym (0x221a))
        .replace ("{deg}", sym (0x00b0))
        .replace ("{phi}", sym (0x00d8))
        .replace ("{~}", sym (0x2248))
        .replace (" - ", " " + sym (0x2013) + " ");
}

juce::String summaryOf (const Entry& e)
{
    auto body = text (e.body);
    // first paragraph that isn't a heading
    juce::String first;
    for (auto& para : juce::StringArray::fromTokens (body.replace ("\n\n", "\x01"), "\x01", ""))
    {
        para = para.trim();
        if (para.isNotEmpty() && ! para.startsWith ("## "))
        {
            first = para.replace ("\n", " ");
            break;
        }
    }

    constexpr int maxChars = 260;
    if (first.length() > maxChars)
    {
        const int cut = first.substring (0, maxChars).lastIndexOf (". ");
        first = cut > 60 ? first.substring (0, cut + 1) : first.substring (0, maxChars).trimEnd() + "...";
    }
    return first;
}

namespace
{
/** Three box-blur passes each way approximate a Gaussian blur. */
void blur (juce::Image& img, int radius)
{
    if (! img.isValid() || radius < 1)
        return;
    juce::Image::BitmapData bd (img, juce::Image::BitmapData::readWrite);
    const int channels = bd.pixelStride;
    std::vector<uint8_t> copy;

    auto pass = [&] (bool horizontal)
    {
        const int lines = horizontal ? bd.height : bd.width;
        const int count = horizontal ? bd.width : bd.height;
        const int step = horizontal ? bd.pixelStride : bd.lineStride;
        const int n = 2 * radius + 1;
        copy.resize ((size_t) (count * channels));

        for (int l = 0; l < lines; ++l)
        {
            uint8_t* p = horizontal ? bd.getLinePointer (l) : bd.getPixelPointer (l, 0);
            for (int i = 0; i < count; ++i)
                std::memcpy (&copy[(size_t) (i * channels)], p + i * step, (size_t) channels);

            int sum[4] = { 0, 0, 0, 0 };
            for (int k = -radius; k <= radius; ++k)
            {
                const int j = juce::jlimit (0, count - 1, k);
                for (int c = 0; c < channels; ++c)
                    sum[c] += copy[(size_t) (j * channels + c)];
            }
            for (int i = 0; i < count; ++i)
            {
                for (int c = 0; c < channels; ++c)
                    p[i * step + c] = (uint8_t) (sum[c] / n);
                const int add = juce::jmin (count - 1, i + radius + 1), sub = juce::jmax (0, i - radius);
                for (int c = 0; c < channels; ++c)
                    sum[c] += (int) copy[(size_t) (add * channels + c)] - (int) copy[(size_t) (sub * channels + c)];
            }
        }
    };

    for (int i = 0; i < 3; ++i)
    {
        pass (true);
        pass (false);
    }
}

/** "LABEL: text" lines (the lists in the explanations) get their label highlighted. */
int labelLength (const juce::String& line)
{
    const int colon = line.indexOfChar (':');
    if (colon < 2 || colon > 30)
        return 0;
    int letters = 0;
    for (int i = 0; i < colon; ++i)
    {
        const auto c = line[i];
        if (juce::CharacterFunctions::isUpperCase (c))
            ++letters;
        else if (! (juce::CharacterFunctions::isDigit (c) || c == ' ' || c == '-' || c == '/' || c == '+' || c == '.'))
            return 0;
    }
    return letters >= 2 ? colon + 1 : 0;
}

juce::Font bodyFont() { return theme::font (15.5f); }
juce::Font bubbleFont() { return theme::font (13.5f); }
} // namespace

//==============================================================================
void Window::Body::setEntry (const Entry* e)
{
    entry = e;
    laidOutWidth = -1;
    blocks.clear();
}

int Window::Body::layoutForWidth (int width)
{
    if (entry == nullptr)
        return 0;
    if (width == laidOutWidth)
        return totalHeight;
    laidOutWidth = width;
    blocks.clear();

    const auto lines = juce::StringArray::fromLines (text (entry->body));
    float y = 0.0f;
    bool afterBlank = false;
    for (const auto& raw : lines)
    {
        const auto line = raw.trimEnd();
        if (line.isEmpty())
        {
            afterBlank = true;
            continue;
        }

        Block b;
        juce::AttributedString s;
        s.setWordWrap (juce::AttributedString::byWord);
        s.setLineSpacing (2.5f);
        if (line.startsWith ("## "))
        {
            b.heading = true;
            s.append (line.substring (3).toUpperCase(), theme::label (12.5f), theme::cyan);
            y += blocks.empty() ? 0.0f : 18.0f;
        }
        else
        {
            const int lab = labelLength (line);
            if (lab > 0)
            {
                s.append (line.substring (0, lab), theme::font (15.5f, true), theme::yellow);
                s.append (line.substring (lab), bodyFont(), theme::text.withAlpha (0.92f));
            }
            else
            {
                s.append (line, bodyFont(), theme::text.withAlpha (0.92f));
            }
            const bool prevHeading = ! blocks.empty() && blocks.back().heading;
            y += blocks.empty() ? 0.0f : prevHeading ? 7.0f : afterBlank ? 13.0f : 5.0f;
        }
        afterBlank = false;

        b.layout.createLayout (s, (float) juce::jmax (60, width));
        b.y = y;
        y += b.layout.getHeight();
        blocks.push_back (std::move (b));
    }
    totalHeight = (int) std::ceil (y) + 12;
    return totalHeight;
}

void Window::Body::paint (juce::Graphics& g)
{
    const auto clip = g.getClipBounds().toFloat();
    for (const auto& b : blocks)
    {
        const auto area = juce::Rectangle<float> (0.0f, b.y, (float) getWidth(), b.layout.getHeight());
        if (! area.intersects (clip))
            continue;
        if (b.heading)
        {
            g.setColour (theme::cyan.withAlpha (0.25f));
            g.fillRect (0.0f, b.y + b.layout.getHeight() + 2.0f, 38.0f, 1.0f);
        }
        b.layout.draw (g, area);
    }
}

//==============================================================================
Window::Window()
{
    setOpaque (true); // covers the whole interface: nothing underneath has to repaint while it's open
    setWantsKeyboardFocus (true);
    closeButton.getProperties().set ("noLed", true);
    closeButton.onClick = [this] { close(); };
    addAndMakeVisible (closeButton);

    viewport.setViewedComponent (&body, false);
    viewport.setScrollBarsShown (true, false);
    viewport.setScrollBarThickness (10);
    addAndMakeVisible (viewport);
    setVisible (false);
}

Window::~Window() = default;

void Window::open (const Entry& e, juce::Component& host)
{
    entry = &e;
    setVisible (false);

    // a frosted copy of the interface behind the card (taken while this window is hidden)
    backdrop = host.createComponentSnapshot (host.getLocalBounds(), true, 0.25f).convertedToFormat (juce::Image::ARGB);
    blur (backdrop, 2);

    body.setEntry (&e);
    viewport.setViewPosition (0, 0);
    setBounds (host.getLocalBounds());
    layoutCard();
    setVisible (true);
    toFront (true);
    if (isShowing())
        grabKeyboardFocus();
}

void Window::close()
{
    setVisible (false);
    backdrop = {};
    entry = nullptr;
}

void Window::resized()
{
    layoutCard();
}

void Window::layoutCard()
{
    if (entry == nullptr || getWidth() <= 0)
        return;

    const auto area = getLocalBounds().toFloat();
    const float w = juce::jmin (860.0f, area.getWidth() - 160.0f);
    const int textW = (int) w - 2 * 30 - 12;
    const int textH = body.layoutForWidth (textW);
    constexpr float headerH = 92.0f, footerH = 22.0f;
    const float h = juce::jlimit (300.0f, area.getHeight() - 80.0f, headerH + (float) textH + footerH);
    card = juce::Rectangle<float> (w, h).withCentre (area.getCentre());

    titleArea = card.reduced (30.0f, 0.0f).withY (card.getY() + 30.0f).withHeight (36.0f);
    closeButton.setBounds (juce::Rectangle<int> ((int) card.getRight() - 30 - 96, (int) card.getY() + 30, 96, 30));
    viewport.setBounds (juce::Rectangle<float> (card.getX() + 30.0f, card.getY() + headerH,
                                                card.getWidth() - 48.0f, card.getHeight() - headerH - footerH)
                            .toNearestInt());
    body.setSize (textW, textH);
}

void Window::paint (juce::Graphics& g)
{
    const auto area = getLocalBounds().toFloat();
    g.fillAll (theme::bg);
    if (backdrop.isValid())
    {
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImage (backdrop, area, juce::RectanglePlacement::stretchToFit);
    }
    g.fillAll (juce::Colour (0xff05070c).withAlpha (0.5f));
    g.setGradientFill (juce::ColourGradient (juce::Colours::transparentBlack, area.getCentreX(), area.getCentreY(),
                                             juce::Colours::black.withAlpha (0.5f), area.getX(), area.getY(), true));
    g.fillRect (area);

    if (entry == nullptr)
        return;

    // the card: a raised panel with a soft shadow
    for (int i = 10; i >= 1; --i)
    {
        const float grow = (float) i * 3.0f;
        g.setColour (juce::Colours::black.withAlpha (0.07f));
        g.fillRoundedRectangle (card.translated (0.0f, 8.0f).expanded (grow), 10.0f + grow);
    }
    {
        juce::Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (theme::chamfer (card, 12.0f));
        theme::drawPanel (g, card, "HOW IT WORKS", theme::cyan);
    }

    g.setFont (theme::font (27.0f, true));
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawText (text (entry->title), titleArea.withTrimmedRight (110.0f).translated (0.0f, 1.0f), juce::Justification::centredLeft, true);
    g.setColour (theme::text);
    g.drawText (text (entry->title), titleArea.withTrimmedRight (110.0f), juce::Justification::centredLeft, true);

    // rainbow hairline under the title (the plug-in's signature)
    const auto line = juce::Rectangle<float> (card.getX() + 30.0f, titleArea.getBottom() + 10.0f, card.getWidth() - 60.0f, 2.0f);
    juce::ColourGradient rainbow (theme::gradient (0.0f), line.getX(), 0.0f, theme::gradient (1.0f), line.getRight(), 0.0f, false);
    for (int i = 1; i < 6; ++i)
        rainbow.addColour (i / 6.0, theme::gradient ((float) i / 6.0f));
    g.setGradientFill (rainbow);
    g.fillRect (line.withWidth (line.getWidth() * 0.35f));
    g.setColour (juce::Colours::white.withAlpha (0.08f));
    g.fillRect (line.withTrimmedLeft (line.getWidth() * 0.35f).withHeight (1.0f));

    g.setFont (theme::label (9.5f));
    g.setColour (theme::faint);
    g.drawText ("ESC OR CLICK OUTSIDE TO CLOSE", card.reduced (30.0f, 0.0f).withTop (card.getBottom() - 20.0f).withHeight (14.0f),
                juce::Justification::centredRight, false);
}

void Window::mouseDown (const juce::MouseEvent& e)
{
    if (! card.contains (e.position))
        close();
}

bool Window::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey)
    {
        close();
        return true;
    }
    return false;
}

//==============================================================================
Bubble::Bubble (juce::Component& h, Window& w) : host (h), window (w)
{
    setInterceptsMouseClicks (true, false);
    setVisible (false);
    host.addMouseListener (&pressWatcher, true);
    lastTime = juce::Time::getMillisecondCounterHiRes() * 0.001;
    startTimerHz (60);
}

Bubble::~Bubble()
{
    stopTimer();
    host.removeMouseListener (&pressWatcher);
}

void Bubble::controlUsed (const juce::MouseEvent& e)
{
    auto* c = e.eventComponent;
    if (pinned || c == nullptr || c == this || isParentOf (c))
        return;
    // the bubble steps aside until the mouse moves on to another control
    const auto h = resolve (c, c->localPointToGlobal (e.position));
    suppressedKey = h.key.isNotEmpty() ? h.key : juce::String ("-");
    candidateKey = {};
    if (isVisible())
        alphaTarget = 0.0f;
}

bool Bubble::hitTest (int x, int y)
{
    // only the body takes the mouse (the shadow margin lets clicks through to the controls)
    return getLocalBounds().toFloat().reduced (margin).contains ((float) x, (float) y);
}

Bubble::Hover Bubble::resolve (juce::Component* under, juce::Point<float> screenPos) const
{
    Hover h;
    for (auto* p = under; p != nullptr && p != &host; p = p->getParentComponent())
    {
        if (p == this || p == &window)
            return {};

        juce::String id;
        const bool isSource = dynamic_cast<Source*> (p) != nullptr;
        if (auto* src = dynamic_cast<Source*> (p))
            id = src->getHelpId (p->getLocalPoint (nullptr, screenPos).roundToInt());
        if (id.isEmpty())
            id = p->getProperties()["help"].toString();

        if (h.target == nullptr)
        {
            juce::String tipText;
            if (auto* client = dynamic_cast<juce::TooltipClient*> (p))
                tipText = client->getTooltip();
            if (tipText.isEmpty() && id.isEmpty())
                continue;
            h.target = p;
            h.tip = tipText;
            h.id = id;
            h.followMouse = isSource || p->getWidth() > 300 || p->getHeight() > 150;
            if (id.isNotEmpty())
                break;
        }
        else if (id.isNotEmpty())
        {
            h.id = id; // a control without an entry of its own: its panel's
            break;
        }
    }

    if (h.target == nullptr)
        return {};
    if (h.tip.isEmpty())
        if (auto* e = find (h.id))
            h.tip = summaryOf (*e);
    if (h.tip.isEmpty())
        return {};
    h.key = juce::String::toHexString ((juce::int64) (juce::pointer_sized_int) h.target) + "|" + h.id;
    return h;
}

void Bubble::setContent (const Hover& h)
{
    target = h.target;
    key = h.key;
    tip = h.tip;
    entry = find (h.id);
    followMouse = h.followMouse;

    juce::AttributedString s;
    s.setWordWrap (juce::AttributedString::byWord);
    s.setLineSpacing (1.5f);
    s.append (tip, bubbleFont(), theme::text.withAlpha (0.93f));
    layout.createLayout (s, 300.0f);
    textWidth = juce::jmax (layout.getWidth(), entry != nullptr ? 168.0f : 40.0f);
    if (entry != nullptr)
        textWidth = juce::jmax (textWidth, juce::jmin (300.0f, theme::textWidth (theme::label (11.0f), text (entry->title).toUpperCase()) + 16.0f));
    textHeight = layout.getHeight();
    setMouseCursor (entry != nullptr ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

void Bubble::place (juce::Point<float> mouse)
{
    const float titleH = entry != nullptr ? 21.0f : 0.0f;
    const float linkH = entry != nullptr ? 30.0f : 0.0f;
    const float w = textWidth + 2.0f * pad;
    const float h = titleH + textHeight + linkH + 2.0f * 10.0f;
    const auto bounds = host.getLocalBounds().toFloat().reduced (6.0f);

    juce::Rectangle<float> anchor (mouse.x - 1.0f, mouse.y - 1.0f, 2.0f, 2.0f);
    if (! followMouse && target != nullptr)
        anchor = host.getLocalArea (target.getComponent(), target->getLocalBounds()).toFloat();

    float x = followMouse ? mouse.x + 4.0f : anchor.getCentreX() - w * 0.5f;
    float y = anchor.getBottom() + (followMouse ? 22.0f : 7.0f);
    if (y + h > bounds.getBottom())
        y = anchor.getY() - (followMouse ? 10.0f : 7.0f) - h;
    x = juce::jlimit (bounds.getX(), juce::jmax (bounds.getX(), bounds.getRight() - w), x);
    y = juce::jlimit (bounds.getY(), juce::jmax (bounds.getY(), bounds.getBottom() - h), y);

    setBounds (juce::Rectangle<float> (x, y, w, h).expanded (margin).getSmallestIntegerContainer());
    const auto body = getLocalBounds().toFloat().reduced (margin);
    linkArea = entry != nullptr ? juce::Rectangle<float> (body.getX() + pad - 4.0f, body.getBottom() - 10.0f - 24.0f, 150.0f, 24.0f)
                                : juce::Rectangle<float>();
}

void Bubble::present (const Hover& h, juce::Point<float> mouseInHost)
{
    setContent (h);
    place (mouseInHost);
    linkHover = false;
    alphaTarget = 1.0f;
    if (! isVisible())
    {
        alpha = 0.0f;
        setAlpha (0.0f);
        setVisible (true);
    }
    toFront (false);
    repaint();
}

void Bubble::showFor (juce::Component& c, juce::Point<float> mouseInHost)
{
    const auto screen = host.localPointToGlobal (mouseInHost);
    auto h = resolve (&c, screen);
    if (h.target == nullptr)
        return;
    present (h, mouseInHost);
    alpha = 1.0f;
    setAlpha (1.0f);
    pinned = true;
}

void Bubble::dismiss()
{
    pinned = false;
    alpha = alphaTarget = 0.0f;
    setAlpha (0.0f);
    setVisible (false);
    target = nullptr;
    key = {};
    candidateKey = {};
}

void Bubble::stepFade (double dt)
{
    if (std::abs (alpha - alphaTarget) < 1.0e-6f)
        return;
    const float rate = alphaTarget > alpha ? 7.0f : 9.0f; // full fade in ~140 ms, out ~110 ms
    alpha = alphaTarget > alpha ? juce::jmin (alphaTarget, alpha + rate * (float) dt)
                                : juce::jmax (alphaTarget, alpha - rate * (float) dt);
    setAlpha (alpha);
    if (alpha <= 0.0f)
    {
        setVisible (false);
        hiddenAt = juce::Time::getMillisecondCounterHiRes() * 0.001;
        target = nullptr;
        key = {};
    }
}

void Bubble::timerCallback()
{
    const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
    const double dt = juce::jlimit (0.0, 0.1, now - lastTime);
    lastTime = now;
    if (pinned)
        return;

    if (window.isOpen() || ! host.isShowing())
    {
        if (isVisible())
            dismiss();
        candidateKey = {};
        return;
    }

    auto mouse = juce::Desktop::getInstance().getMainMouseSource();
    const auto screen = mouse.getScreenPosition();
    auto* under = mouse.getComponentUnderMouse();
    const bool showing = isVisible() && alphaTarget > 0.0f;

    // on the bubble: it stays (that's how HOW IT WORKS is reached)
    if (under != nullptr && (under == this || isParentOf (under)))
    {
        leftSince = 0.0;
        candidateKey = {};
        stepFade (dt);
        return;
    }

    const auto h = (under != nullptr && host.isParentOf (under)) ? resolve (under, screen) : Hover {};

    // clicking or dragging a control hides the bubble until the mouse moves to another one
    if (mouse.getCurrentModifiers().isAnyMouseButtonDown())
    {
        if (showing)
            alphaTarget = 0.0f;
        suppressedKey = h.key.isNotEmpty() ? h.key : juce::String ("-");
        candidateKey = {};
        stepFade (dt);
        return;
    }
    if (suppressedKey.isNotEmpty())
    {
        if (h.key == suppressedKey || (suppressedKey == "-" && h.key.isEmpty()))
        {
            stepFade (dt);
            return;
        }
        suppressedKey = {};
    }

    if (showing && h.key == key)
    {
        leftSince = 0.0;
        candidateKey = {};
        if (h.tip != tip) // live tooltips (readouts that follow the mouse)
        {
            setContent (h);
            place (host.getLocalPoint (nullptr, screen));
            repaint();
        }
        stepFade (dt);
        return;
    }

    if (h.target == nullptr)
    {
        candidateKey = {};
        if (showing)
        {
            if (leftSince <= 0.0)
                leftSince = now;
            if (now - leftSince > 0.45) // a moment to travel from the control to the bubble
                alphaTarget = 0.0f;
        }
        stepFade (dt);
        return;
    }

    // a control (or another one) under the mouse: show after a short rest
    if (h.key != candidateKey)
    {
        candidateKey = h.key;
        candidateSince = now;
    }
    if (showing && leftSince <= 0.0)
        leftSince = now;
    const double delay = showing ? 0.35 : (now - hiddenAt < 0.9 ? 0.12 : 0.55);
    if (now - candidateSince >= delay)
    {
        present (h, host.getLocalPoint (nullptr, screen));
        candidateKey = {};
        leftSince = 0.0;
    }
    stepFade (dt);
}

void Bubble::openDetails()
{
    if (entry == nullptr)
        return;
    const auto* e = entry;
    dismiss();
    window.open (*e, host);
}

void Bubble::mouseMove (const juce::MouseEvent& e)
{
    const bool over = linkArea.contains (e.position);
    if (over != linkHover)
    {
        linkHover = over;
        repaint();
    }
}

void Bubble::mouseExit (const juce::MouseEvent&)
{
    if (linkHover)
    {
        linkHover = false;
        repaint();
    }
}

void Bubble::mouseUp (const juce::MouseEvent& e)
{
    if (e.mouseWasClicked() && entry != nullptr)
        openDetails();
}

void Bubble::paint (juce::Graphics& g)
{
    const auto body = getLocalBounds().toFloat().reduced (margin);
    constexpr float corner = 8.0f;

    // soft shadow
    for (int i = 5; i >= 1; --i)
    {
        const float grow = (float) i * 2.0f;
        g.setColour (juce::Colours::black.withAlpha (0.09f));
        g.fillRoundedRectangle (body.translated (0.0f, 3.0f).expanded (grow), corner + grow);
    }

    // smoked glass: the interface shows through a little
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1a2131).withAlpha (0.86f), 0.0f, body.getY(),
                                             juce::Colour (0xff0b0e16).withAlpha (0.90f), 0.0f, body.getBottom(), false));
    g.fillRoundedRectangle (body, corner);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.07f), 0.0f, body.getY(),
                                             juce::Colours::transparentWhite, 0.0f, body.getY() + 18.0f, false));
    g.fillRoundedRectangle (body.withHeight (18.0f), corner);
    g.setColour (juce::Colours::white.withAlpha (0.14f));
    g.drawRoundedRectangle (body.reduced (0.5f), corner, 1.0f);
    g.setColour (juce::Colours::black.withAlpha (0.7f));
    g.drawRoundedRectangle (body.expanded (0.5f), corner + 0.5f, 1.0f);

    auto r = body.reduced (pad, 10.0f);
    if (entry != nullptr)
    {
        auto t = r.removeFromTop (21.0f).withTrimmedBottom (5.0f);
        g.setColour (theme::cyan);
        g.fillEllipse (t.getX(), t.getCentreY() - 3.0f, 6.0f, 6.0f);
        g.setFont (theme::label (11.0f));
        g.drawText (text (entry->title).toUpperCase(), t.withTrimmedLeft (12.0f), juce::Justification::centredLeft, true);
    }

    layout.draw (g, r.removeFromTop (textHeight));

    if (entry != nullptr)
    {
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        g.fillRect (body.getX() + pad, linkArea.getY() - 4.0f, body.getWidth() - 2.0f * pad, 1.0f);

        const auto link = linkArea;
        if (linkHover)
        {
            g.setColour (theme::yellow.withAlpha (0.12f));
            g.fillRoundedRectangle (link, 5.0f);
        }
        const auto f = theme::label (10.5f);
        const juce::String caption ("HOW IT WORKS");
        g.setFont (f);
        g.setColour (linkHover ? theme::yellow : theme::yellow.withAlpha (0.82f));
        g.drawText (caption, link.withTrimmedLeft (4.0f), juce::Justification::centredLeft, false);
        // the arrow is drawn (the typeface has no triangle glyphs)
        const float ax = link.getX() + 4.0f + theme::textWidth (f, caption) + 7.0f + (linkHover ? 2.0f : 0.0f);
        const float ay = link.getCentreY();
        juce::Path arrow;
        arrow.addTriangle (ax, ay - 3.5f, ax, ay + 3.5f, ax + 5.0f, ay);
        g.fillPath (arrow);
    }
}
} // namespace help
