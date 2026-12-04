#include "ScalePanel.h"

ScalePanel::ScalePanel (AudioColorProcessor& p) : proc (p)
{
    setOpaque (true);
    for (auto* b : { &songButton, &liveButton })
    {
        b->setClickingTogglesState (true);
        b->setRadioGroupId (4101);
        b->getProperties().set ("noLed", true);
        b->setColour (juce::TextButton::buttonOnColourId, theme::violet);
        addAndMakeVisible (b);
    }
    songButton.setToggleState (true, juce::dontSendNotification);
    songButton.setTooltip ("Key of everything played since RESET");
    liveButton.setTooltip ("Key of the last few seconds (follows key changes)");
    songButton.onClick = [this] { live = false; refresh(); };
    liveButton.onClick = [this] { live = true; refresh(); };
}

void ScalePanel::resized()
{
    background.invalidate();
    auto r = getLocalBounds().toFloat().reduced (14.0f, 10.0f);
    auto title = r.removeFromTop (22.0f);
    liveButton.setBounds (title.removeFromRight (48.0f).toNearestInt());
    title.removeFromRight (4.0f);
    songButton.setBounds (title.removeFromRight (54.0f).toNearestInt());
    r.removeFromTop (6.0f);

    keyArea = r.removeFromTop (32.0f);
    scaleArea = r.removeFromTop (20.0f);
    r.removeFromTop (2.0f);
    notesArea = r.removeFromTop (22.0f);
    r.removeFromTop (6.0f);
    tuningArea = r.removeFromBottom (18.0f);
    r.removeFromBottom (4.0f);
    barsArea = r;
}

void ScalePanel::refresh()
{
    snap = proc.getKeyDetector().getSnapshot();
    result = ml::KeyFinder::analyse (live ? snap.recent : snap.wholeSong, live ? snap.bassRecent : snap.bassWhole);

    const auto& chroma = live ? snap.recent : snap.wholeSong;
    float cmax = 0.0f;
    for (float v : chroma)
        cmax = juce::jmax (cmax, v);
    for (int k = 0; k < 12; ++k)
    {
        const float target = cmax > 0.0f ? chroma[(size_t) k] / cmax : 0.0f;
        shown[(size_t) k] += 0.35f * (target - shown[(size_t) k]);
    }
    repaint();
}

void ScalePanel::paint (juce::Graphics& g)
{
    background.draw (g, getLocalBounds(), [this] (juce::Graphics& bg)
    {
        theme::drawPanel (bg, getLocalBounds().toFloat(), "SCALE", theme::violet);
        theme::drawInset (bg, barsArea);
    });

    const bool enough = result.valid && snap.seconds >= 4.0;
    if (! enough)
    {
        g.setFont (theme::font (13.0f));
        g.setColour (theme::dim);
        const auto msg = snap.frames > 0 ? "Listening... " + juce::String (snap.seconds, 0) + " s of music so far"
                                         : juce::String ("Play some music: the key appears after a few seconds");
        g.drawFittedText (msg, keyArea.withBottom (notesArea.getBottom()).toNearestInt(), juce::Justification::centredLeft, 2, 0.9f);
    }
    else
    {
        // ---- key + how well it matches ----
        const auto keyText = ml::KeyFinder::keyName (result.tonic, result.minor).toUpperCase();
        g.setFont (theme::font (24.0f, true));
        g.setColour (theme::text);
        g.drawText (keyText, keyArea.withTrimmedRight (70.0f), juce::Justification::centredLeft, true);
        const float match = juce::jlimit (0.0f, 1.0f, result.score);
        g.setFont (theme::label (9.5f));
        g.setColour (theme::dim);
        g.drawText ("MATCH", keyArea.withLeft (keyArea.getRight() - 70.0f).withHeight (14.0f), juce::Justification::centredRight);
        g.setFont (theme::mono (15.0f));
        g.setColour (match > 0.8f ? theme::good : match > 0.6f ? theme::yellow : theme::warn);
        g.drawText (juce::String (juce::roundToInt (match * 100.0f)) + " %",
                    juce::Rectangle<float> (keyArea.getRight() - 70.0f, keyArea.getY() + 12.0f, 70.0f, 20.0f),
                    juce::Justification::centredRight);

        // ---- scale (and the runner-up when close) ----
        const auto& scales = ml::KeyFinder::scales();
        g.setFont (theme::label (11.0f));
        g.setColour (theme::violet.brighter (0.4f));
        const auto scaleName = juce::String (scales[(size_t) result.scale].name).toUpperCase();
        g.drawText (scaleName, scaleArea, juce::Justification::centredLeft, true);
        if (result.altScale >= 0 && result.scaleFit - result.altScaleFit < 1.0f)
        {
            g.setFont (theme::font (11.5f));
            g.setColour (theme::dim);
            const float used = theme::textWidth (theme::label (11.0f), scaleName) + 10.0f;
            g.drawText ("or " + juce::String (scales[(size_t) result.altScale].name).toLowerCase(), scaleArea.withTrimmedLeft (used),
                        juce::Justification::centredLeft, true);
        }

        // ---- the scale's notes ----
        const auto notes = ml::KeyFinder::scaleNotes (result.tonic, result.scale, result.useFlats);
        auto n = notesArea;
        const float cell = juce::jmin (32.0f, n.getWidth() / (float) juce::jmax (1, notes.size()));
        for (int i = 0; i < notes.size(); ++i)
        {
            const auto c = n.removeFromLeft (cell);
            g.setFont (theme::mono (i == 0 ? 15.5f : 14.0f));
            g.setColour (i == 0 ? theme::yellow : theme::text.withAlpha (0.85f));
            g.drawText (notes[i], c, juce::Justification::centredLeft, false);
        }
    }

    // ---- the 12 pitch classes ----
    {
        auto r = barsArea.reduced (6.0f, 4.0f);
        auto labels = r.removeFromBottom (14.0f);
        r.removeFromBottom (2.0f);
        const float w = r.getWidth() / 12.0f;
        const auto& sc = ml::KeyFinder::scales()[(size_t) result.scale];
        const auto names = ml::KeyFinder::spelling (result.tonic, result.scale, result.valid && result.useFlats);
        for (int k = 0; k < 12; ++k)
        {
            const int rel = ((k - result.tonic) % 12 + 12) % 12;
            const bool inScale = enough && sc.notes[(size_t) rel];
            const bool tonic = enough && rel == 0;
            const auto col = tonic ? theme::yellow : inScale ? theme::violet.brighter (0.35f) : theme::faint;
            auto cell = juce::Rectangle<float> (r.getX() + w * (float) k, r.getY(), w, r.getHeight()).reduced (juce::jmax (1.0f, w * 0.14f), 0.0f);
            const float h = juce::jlimit (0.0f, 1.0f, shown[(size_t) k]) * cell.getHeight();
            const auto bar = cell.withTrimmedTop (cell.getHeight() - h);
            g.setGradientFill (juce::ColourGradient (col, 0.0f, bar.getY(), col.withAlpha (0.35f), 0.0f, cell.getBottom(), false));
            g.fillRect (bar);
            if (inScale || tonic)
            {
                g.setColour (col.withAlpha (0.9f));
                g.fillRect (bar.withHeight (juce::jmin (2.0f, bar.getHeight())));
            }

            g.setFont (theme::label (8.5f));
            g.setColour (tonic ? theme::yellow : inScale ? theme::text : theme::faint);
            g.drawText (enough ? names[(size_t) k] : ml::KeyFinder::noteName (k, false), labels.withX (r.getX() + w * (float) k).withWidth (w),
                        juce::Justification::centred, false);
        }
    }

    // ---- tuning ----
    {
        auto t = tuningArea;
        g.setFont (theme::label (9.5f));
        g.setColour (theme::dim);
        g.drawText ("TUNING", t, juce::Justification::centredLeft);
        g.setFont (theme::mono (13.0f));
        if (snap.frames > 0)
        {
            const float cents = snap.tuningCents;
            const double a4 = 440.0 * std::pow (2.0, cents / 1200.0);
            g.setColour (std::abs (cents) < 10.0f ? theme::text : theme::yellow);
            g.drawText ((cents >= 0.0f ? "+" : "") + juce::String (juce::roundToInt (cents)) + " c   A4 = " + juce::String (a4, 1) + " Hz",
                        t, juce::Justification::centredRight);
        }
        else
        {
            g.setColour (theme::faint);
            g.drawText ("-", t, juce::Justification::centredRight);
        }
    }
}
