#include "ChainPanel.h"
#include "UtilityPanel.h"

ChainPanel::ChainPanel (AudioColorProcessor& p) : proc (p)
{
    setOpaque (true);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setTooltip ("Everything that changes the audio before the meters. Click to open the Utility page");
    refresh();
}

void ChainPanel::refresh()
{
    auto raw = [this] (const juce::String& id) { return proc.apvts.getRawParameterValue (id)->load(); };
    const juce::String degree (juce::CharPointer_UTF8 ("\xc2\xb0"));
    const juce::String phi (juce::CharPointer_UTF8 ("\xc3\x98"));

    juce::StringArray parts;
    const bool bypass = raw (ParamIDs::utilBypass) > 0.5f;
    if (! bypass)
    {
        const float semitones = raw (ParamIDs::pitch);
        if (raw (ParamIDs::pitchOn) > 0.5f && std::abs (semitones) > 0.005f)
            parts.add ("PITCH " + ml::semitonesToText (semitones));
        const float inDb = raw (ParamIDs::inputGain);
        if (std::abs (inDb) > 0.05f)
            parts.add ("IN " + juce::String ((inDb > 0.0f ? "+" : "")) + juce::String (inDb, 1));
        if (raw (ParamIDs::dcFilter) > 0.5f || std::abs (raw (ParamIDs::dcOffset)) > 0.0005f)
            parts.add ("DC");
        const float gainDb = raw (ParamIDs::gain);
        if (std::abs (gainDb) > 0.05f)
            parts.add ((gainDb > 0.0f ? "+" : "") + juce::String (gainDb, 1) + " dB");
        if (raw (ParamIDs::gainMatch) > 0.5f)
            parts.add ("UNITY");
        const bool il = raw (ParamIDs::invertL) > 0.5f, ir = raw (ParamIDs::invertR) > 0.5f;
        if (il || ir)
            parts.add (phi + (il && ir ? " L+R" : il ? " L" : " R"));
        const float deg = raw (ParamIDs::phaseRotate);
        if (deg > 0.05f && deg < 359.95f)
        {
            const int target = (int) raw (ParamIDs::phaseTarget);
            parts.add (juce::String (juce::roundToInt (deg)) + degree + (target == 1 ? " L" : target == 2 ? " R" : ""));
        }
        const int nb = juce::jlimit (1, ml::BandSplitter::maxBands, (int) raw (ParamIDs::widthBands));
        int changed = 0;
        for (int b = 0; b < nb; ++b)
            changed += std::abs (raw (ParamIDs::width (b)) - 100.0f) > 0.01f ? 1 : 0;
        if (changed > 0)
            parts.add ("WIDTH x" + juce::String (changed));
    }
    utilOn = ! parts.isEmpty();
    utilText = bypass ? juce::String ("BYPASSED") : utilOn ? parts.joinIntoString ("  ") : juce::String ("NEUTRAL");

    juce::StringArray pv;
    if (raw (ParamIDs::srcOn) > 0.5f)
    {
        const int mode = juce::roundToInt (raw (ParamIDs::srcMode)); // 0 clean, 1 raw, 2 stepped
        pv.add (ml::PreviewRates::format (raw (ParamIDs::srcRate)).toUpperCase() + (mode == 1 ? " RAW" : mode == 2 ? " STEP" : ""));
    }
    if (raw (ParamIDs::bitsOn) > 0.5f)
    {
        static const char* shortShape[ml::BitDepthPreview::numShapes] = { "TPDF", "RPDF", "HP-TPDF", "BASIC", "OPTIM", "WEIGHT", "W9" };
        const int shape = juce::jlimit (0, ml::BitDepthPreview::numShapes - 1, (int) raw (ParamIDs::ditherShape));
        pv.add (ml::PreviewBits::format (raw (ParamIDs::bitDepth)).toUpperCase() + " "
                + (raw (ParamIDs::dither) > 0.5f ? juce::String (shortShape[shape]) : juce::String ("NO DITHER")));
    }
    previewOn = ! pv.isEmpty();
    previewText = previewOn ? pv.joinIntoString ("  ") : juce::String ("OFF");

    repaint();
}

void ChainPanel::paint (juce::Graphics& g)
{
    background.draw (g, getLocalBounds(), [this] (juce::Graphics& bgG) { theme::drawPanel (bgG, getLocalBounds().toFloat(), "SIGNAL CHAIN", theme::violet); });
    auto r = getLocalBounds().toFloat().reduced (14.0f, 10.0f);
    r.removeFromTop (24.0f);

    auto row = [&g] (juce::Rectangle<float> line, const juce::String& name, const juce::String& value, juce::Colour c)
    {
        g.setFont (theme::label (10.0f));
        g.setColour (theme::dim);
        g.drawText (name, line, juce::Justification::centredLeft);
        g.setFont (theme::mono (13.0f));
        g.setColour (c);
        g.drawFittedText (value, line.withTrimmedLeft (70.0f).toNearestInt(), juce::Justification::centredRight, 1, 0.75f);
    };
    row (r.removeFromTop (18.0f), "UTILITY", utilText, utilOn ? theme::violet.brighter (0.3f) : theme::faint);
    row (r.removeFromTop (18.0f), "PREVIEW", previewText, previewOn ? theme::yellow : theme::faint);

    g.setFont (theme::label (9.0f));
    g.setColour (hover ? theme::cyan : theme::faint);
    const auto foot = r.removeFromBottom (13.0f);
    g.drawText ("METERS READ THIS OUTPUT", foot, juce::Justification::centredLeft, true);
    g.drawText ("OPEN >", foot, juce::Justification::centredRight, true);
}
