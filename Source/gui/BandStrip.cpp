#include "BandStrip.h"
#include "SpectrumView.h"

BandStrip::BandStrip (AudioColorProcessor& p) : proc (p)
{
    setOpaque (true);
    for (int i = 1; i <= ml::BandSplitter::maxBands; ++i)
        numBands.addItem (juce::String (i) + (i == 1 ? " band" : " bands"), i);
    numBandsAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, ParamIDs::numBands, numBands);
    numBands.setTooltip ("Number of bands (drag the dashed lines on the spectrum to move the crossovers)");
    addAndMakeVisible (numBands);

    for (int b = 0; b < ml::BandSplitter::maxBands; ++b)
    {
        auto& s = solo[(size_t) b];
        auto& m = mute[(size_t) b];
        s.setButtonText ("S");
        m.setButtonText ("M");
        s.setClickingTogglesState (true);
        m.setClickingTogglesState (true);
        s.setColour (juce::TextButton::buttonOnColourId, theme::yellow);
        m.setColour (juce::TextButton::buttonOnColourId, theme::magenta);
        s.setTooltip ("Solo this band (audition only - the plugin is transparent when nothing is soloed or muted)");
        m.setTooltip ("Mute this band");
        soloAtt[(size_t) b] = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, ParamIDs::solo (b), s);
        muteAtt[(size_t) b] = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, ParamIDs::mute (b), m);
        // every band soloed sounds like none, every band muted is silence: then they all cancel
        auto bands = [this] { return (int) proc.apvts.getRawParameterValue (ParamIDs::numBands)->load(); };
        s.onClick = [this, bands] { proc.cancelWhenAllOn (ParamIDs::solo, bands()); };
        m.onClick = [this, bands] { proc.cancelWhenAllOn (ParamIDs::mute, bands()); };
        addAndMakeVisible (s);
        addAndMakeVisible (m);
    }
}

juce::String BandStrip::shortName (const juce::String& n)
{
    if (n == "LOW MID")  return "L-MID";
    if (n == "PRESENCE") return "PRES";
    return n;
}

juce::Rectangle<float> BandStrip::cellBounds (int b) const
{
    auto r = getLocalBounds().toFloat().withTrimmedLeft ((float) labelWidth());
    const int nb = juce::jmax (1, proc.getBands().getNumBands());
    const float w = r.getWidth() / (float) nb;
    return { r.getX() + w * (float) b, r.getY(), w, r.getHeight() };
}

void BandStrip::resized()
{
    numBands.setBounds (8, 8, labelWidth() - 14, 22);
    const int nb = proc.getBands().getNumBands();
    for (int b = 0; b < ml::BandSplitter::maxBands; ++b)
    {
        const bool visible = b < nb;
        solo[(size_t) b].setVisible (visible);
        mute[(size_t) b].setVisible (visible);
        if (! visible)
            continue;
        auto c = cellBounds (b).reduced (5.0f, 6.0f).toNearestInt().withTrimmedLeft (8);
        auto bottom = c.removeFromBottom (20);
        mute[(size_t) b].setBounds (bottom.removeFromRight (20));
        bottom.removeFromRight (2);
        solo[(size_t) b].setBounds (bottom.removeFromRight (20));
    }
    shownBands = nb;
}

void BandStrip::refresh()
{
    const auto& bands = proc.getBands();
    if (bands.getNumBands() != shownBands)
        resized();
    for (int b = 0; b < bands.getNumBands(); ++b)
    {
        level[(size_t) b] = bands.getLevelDb (b);
        corr[(size_t) b] = bands.getCorrelation (b);
    }
    repaint();
}

void BandStrip::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    background.draw (g, getLocalBounds(), [&] (juce::Graphics& bgG) { theme::drawPanel (bgG, bounds); });

    if (labelWidth() >= 96)
    {
        g.setFont (theme::label (9.0f));
        g.setColour (theme::faint);
        g.drawFittedText ("SOLO / MUTE\nTO AUDITION", juce::Rectangle<int> (10, 36, 84, 28), juce::Justification::topLeft, 2);
    }

    const auto& bands = proc.getBands();
    const int nb = bands.getNumBands();
    for (int b = 0; b < nb; ++b)
    {
        auto c = cellBounds (b).reduced (4.0f, 7.0f);
        const double lo = b == 0 ? 20.0 : bands.getEffectiveCrossover (b - 1);
        const double hi = b == nb - 1 ? 20000.0 : bands.getEffectiveCrossover (b);
        const auto colour = theme::gradient (theme::freqToT (std::sqrt (lo * hi)));

        const auto shape = theme::chamfer (c, 6.0f);
        g.setColour (theme::panelHi);
        g.fillPath (shape);
        g.setColour (theme::edge);
        g.strokePath (shape, juce::PathStrokeType (1.0f));
        g.setColour (colour);
        g.fillRect (c.getX() + 6.0f, c.getY() - 0.5f, 24.0f, 2.0f);
        g.setColour (colour.withAlpha (0.8f));
        g.fillRect (c.getX(), c.getY() + 8.0f, 2.0f, c.getHeight() - 8.0f);

        c = c.reduced (8.0f, 3.0f).withTrimmedTop (1.0f);
        const bool roomy = c.getWidth() >= 80.0f;
        const float cr = corr[(size_t) b];
        const auto name = SpectrumView::bandName (lo, hi);

        auto top = c.removeFromTop (14.0f);
        if (roomy)
        {
            g.setFont (theme::mono (11.5f));
            g.setColour (cr < 0.0f ? theme::bad : cr < 0.5f ? theme::yellow : theme::dim);
            g.drawText ((cr >= 0 ? "+" : "") + juce::String (cr, 2), top.removeFromRight (38.0f), juce::Justification::centredRight);
        }
        else
        {
            g.setFont (theme::mono (11.5f));
            g.setColour (theme::text);
            g.drawText (theme::formatDb (level[(size_t) b], 0), top.removeFromRight (28.0f), juce::Justification::centredRight);
        }
        const bool shortLabel = top.getWidth() < 58.0f;
        g.setFont (theme::label (shortLabel ? 9.0f : 10.0f));
        g.setColour (colour);
        g.drawText (shortLabel ? shortName (name) : name, top, juce::Justification::centredLeft, true);

        g.setFont (theme::mono (10.5f));
        g.setColour (theme::dim);
        auto rangeText = (lo < 1000 ? juce::String ((int) lo) : juce::String (lo / 1000.0, 1) + "k") + "-"
                         + (hi < 1000 ? juce::String ((int) hi) : juce::String (hi / 1000.0, 1) + "k") + " Hz";
        g.drawText (rangeText, c.removeFromTop (12.0f), juce::Justification::centredLeft, true);

        auto meter = c.removeFromTop (8.0f).withTrimmedTop (2.0f);
        const float norm = juce::jlimit (0.0f, 1.0f, (level[(size_t) b] + 60.0f) / 60.0f);
        theme::segmentBar (g, meter, norm, false, [colour] (float) { return colour; }, 3.0f, 1.0f);

        if (roomy)
        {
            auto values = c.removeFromTop (20.0f).withTrimmedRight (44.0f);
            g.setFont (theme::mono (13.0f));
            g.setColour (theme::text);
            g.drawText (theme::formatDb (level[(size_t) b], 1), values, juce::Justification::centredLeft, false);
        }
    }
}
