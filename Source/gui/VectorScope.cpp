#include "VectorScope.h"

namespace
{
/** Premultiplied gradient colours for the dots, indexed by the hub's spectral colour byte. */
const std::array<juce::PixelARGB, 256>& dotColours()
{
    static const auto table = []
    {
        std::array<juce::PixelARGB, 256> t {};
        for (int i = 0; i < 256; ++i)
            t[(size_t) i] = theme::gradient ((float) i / 255.0f, 0.5f).getPixelARGB();
        return t;
    }();
    return table;
}
} // namespace

VectorScope::VectorScope (AnalysisHub& h, AudioColorProcessor& p) : hub (h), proc (p)
{
    setOpaque (true);
}

void VectorScope::resized()
{
    auto r = getLocalBounds().toFloat().reduced (14.0f, 10.0f);
    r.removeFromTop (26.0f);
    meterArea = r.removeFromBottom (juce::jlimit (60.0f, 84.0f, r.getHeight() * 0.3f));
    r.removeFromBottom (8.0f);
    const float side = juce::jmax (8.0f, juce::jmin (r.getWidth(), r.getHeight()));
    scopeArea = r.withSizeKeepingCentre (side, side);
    ensurePhosphor (phosphorScale);
    background.invalidate();
}

void VectorScope::ensurePhosphor (float pixelScale)
{
    const int px = juce::jmax (8, juce::roundToInt (scopeArea.getWidth() * pixelScale));
    if (phosphor.isNull() || phosphor.getWidth() != px)
    {
        phosphor = juce::Image (juce::Image::ARGB, px, px, true);
        phosphorScale = pixelScale;
    }
}

void VectorScope::refresh (double dt)
{
    const double fs = hub.getSampleRate();
    if (fs <= 0.0 || phosphor.isNull())
        return;

    coeff = 1.0 - std::exp (-1.0 / (0.3 * fs));
    const juce::int64 total = hub.getTotal();
    const int n = lastTotal < 0 ? 2048 : (int) std::max<juce::int64> (0, std::min<juce::int64> (16384, total - lastTotal));
    lastTotal = total;

    phosphor.multiplyAllAlphas ((float) std::exp (-dt / 0.085));

    if (n > 0)
    {
        bufL.resize ((size_t) n);
        bufR.resize ((size_t) n);
        bufC.resize ((size_t) n);
        hub.copyLatest (AnalysisHub::sigL, bufL.data(), n);
        hub.copyLatest (AnalysisHub::sigR, bufR.data(), n);
        hub.copyLatestColour (AnalysisHub::sigM, bufC.data(), n);

        float pk = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            const double a = bufL[(size_t) i], b = bufR[(size_t) i];
            ll += coeff * (a * a - ll);
            rr += coeff * (b * b - rr);
            lr += coeff * (a * b - lr);
            pk = juce::jmax (pk, std::abs (bufL[(size_t) i]), std::abs (bufR[(size_t) i]));
        }

        const double denom = std::sqrt (ll * rr);
        corr = denom > 1.0e-12 ? (float) juce::jlimit (-1.0, 1.0, lr / denom) : 1.0f;
        const double mid = 0.25 * (ll + rr + 2.0 * lr), side = 0.25 * (ll + rr - 2.0 * lr);
        sideDb = mid > 1.0e-14 ? (float) (10.0 * std::log10 (juce::jmax (side, 1.0e-20) / mid)) : -200.0f;
        balanceDb = (ll > 1.0e-14 && rr > 1.0e-14) ? (float) (10.0 * std::log10 (ll / rr)) : 0.0f;
        levelDb = (float) (10.0 * std::log10 (0.5 * (ll + rr) + 1.0e-20));

        // gentle auto-gain so quiet passages still fill the scope (shown as a readout)
        envPeak = juce::jmax (pk, envPeak * (float) std::exp (-dt / 0.8));
        const float want = juce::jlimit (1.0f, 16.0f, 0.75f / juce::jmax (envPeak, 1.0e-4f));
        autoGain += (want - autoGain) * (float) (1.0 - std::exp (-dt / 0.3));

        juce::Image::BitmapData bd (phosphor, juce::Image::BitmapData::readWrite);
        const float half = (float) bd.width * 0.5f;
        const float scale = half * 0.9f * autoGain;
        const int dot = bd.width >= 240 ? 2 : 1;
        const auto& table = dotColours();
        for (int i = 0; i < n; ++i)
        {
            const float l = bufL[(size_t) i], r = bufR[(size_t) i];
            const int x = (int) (half + 0.5f * (l - r) * scale);
            const int y = (int) (half - 0.5f * (l + r) * scale);
            if (x < 0 || y < 0 || x + dot > bd.width || y + dot > bd.height)
                continue;
            const auto c = table[bufC[(size_t) i]];
            for (int dy = 0; dy < dot; ++dy)
                for (int dx = 0; dx < dot; ++dx)
                    reinterpret_cast<juce::PixelARGB*> (bd.getPixelPointer (x + dx, y + dy))->blend (c);
        }
    }

    corrMeter.update (corr, dt, levelDb > -90.0f);
    repaint (scopeArea.getUnion (meterArea).toNearestInt().expanded (12));
}

void VectorScope::paintStatic (juce::Graphics& g)
{
    theme::drawPanel (g, getLocalBounds().toFloat(), "STEREO IMAGE", theme::cyan);

    const auto s = scopeArea;
    const auto shape = theme::chamfer (s, 8.0f, true, false, true, false);
    g.setColour (theme::bg.withAlpha (0.8f));
    g.fillPath (shape);
    g.setColour (theme::edge);
    g.strokePath (shape, juce::PathStrokeType (1.0f));

    const auto c = s.getCentre();
    const float R = s.getWidth() * 0.5f * 0.9f;
    auto diamondPath = [c] (float rad)
    {
        juce::Path p;
        p.addQuadrilateral (c.x, c.y - rad, c.x + rad, c.y, c.x, c.y + rad, c.x - rad, c.y);
        return p;
    };
    g.setColour (theme::cyan.withAlpha (0.16f));
    g.strokePath (diamondPath (R), juce::PathStrokeType (1.0f));
    g.setColour (theme::cyan.withAlpha (0.07f));
    g.strokePath (diamondPath (R * 0.5f), juce::PathStrokeType (1.0f));

    const float dashes[] = { 2.0f, 4.0f };
    g.setColour (theme::cyan.withAlpha (0.12f));
    g.drawDashedLine ({ c.x, c.y - R, c.x, c.y + R }, dashes, 2, 1.0f);           // mid axis
    g.drawDashedLine ({ c.x - R, c.y, c.x + R, c.y }, dashes, 2, 1.0f);           // side axis
    g.drawDashedLine ({ c.x - R * 0.5f, c.y - R * 0.5f, c.x + R * 0.5f, c.y + R * 0.5f }, dashes, 2, 1.0f); // L
    g.drawDashedLine ({ c.x + R * 0.5f, c.y - R * 0.5f, c.x - R * 0.5f, c.y + R * 0.5f }, dashes, 2, 1.0f); // R

    g.setFont (theme::label (10.0f));
    g.setColour (theme::dim);
    g.drawText ("M", juce::Rectangle<float> (c.x - 10.0f, s.getY() + 1.0f, 20.0f, 12.0f), juce::Justification::centred);
    g.drawText ("L", juce::Rectangle<float> (c.x - R * 0.5f - 18.0f, c.y - R * 0.5f - 16.0f, 14.0f, 12.0f), juce::Justification::centred);
    g.drawText ("R", juce::Rectangle<float> (c.x + R * 0.5f + 4.0f, c.y - R * 0.5f - 16.0f, 14.0f, 12.0f), juce::Justification::centred);
    g.setColour (theme::faint);
    g.drawText ("+S", juce::Rectangle<float> (s.getX() + 3.0f, c.y - 14.0f, 20.0f, 12.0f), juce::Justification::centredLeft);
    g.drawText ("-S", juce::Rectangle<float> (s.getRight() - 23.0f, c.y - 14.0f, 20.0f, 12.0f), juce::Justification::centredRight);

    g.setFont (theme::label (10.0f));
    g.setColour (theme::dim);
    g.drawText ("CORRELATION", meterArea.withHeight (14.0f), juce::Justification::centredLeft);
}

void VectorScope::paint (juce::Graphics& g)
{
    background.draw (g, getLocalBounds(), [this] (juce::Graphics& bg) { paintStatic (bg); });

    // phosphor layer at the screen's pixel density
    ensurePhosphor (juce::jmax (1.0f, g.getInternalContext().getPhysicalPixelScaleFactor()));
    g.drawImage (phosphor, scopeArea, juce::RectanglePlacement::stretchToFit);

    if (autoGain > 1.05f)
    {
        g.setFont (theme::mono (10.5f));
        g.setColour (theme::faint);
        g.drawText ("AUTO +" + theme::num (20.0 * std::log10 (autoGain), 0) + " dB",
                    scopeArea.reduced (6.0f, 4.0f).removeFromBottom (12.0f), juce::Justification::centredRight);
    }

    // ---- correlation: two-sided LED bar ----
    auto m = meterArea;
    auto head = m.removeFromTop (14.0f);
    const bool live = levelDb > -90.0f;
    g.setFont (theme::mono (13.0f));
    const float shown = corrMeter.getValue();
    g.setColour (! live ? theme::faint : CorrelationMeter::colourFor (shown));
    g.drawText (live ? (shown >= 0.0f ? "+" : "") + juce::String (shown, 2) : juce::String ("-"), head, juce::Justification::centredRight);
    if (corrMeter.isOutOfPhase())
    {
        g.setFont (theme::label (10.0f));
        g.setColour (theme::bad);
        g.drawText ("OUT OF PHASE", head.withTrimmedLeft (98.0f), juce::Justification::centredLeft, true);
    }

    auto bar = m.removeFromTop (18.0f).reduced (2.0f, 3.0f);
    corrMeter.paint (g, bar);

    m.removeFromTop (6.0f);
    auto row = [&g] (juce::Rectangle<float> r, const juce::String& name, const juce::String& value, juce::Colour c)
    {
        g.setFont (theme::font (12.0f));
        g.setColour (theme::dim);
        g.drawText (name, r, juce::Justification::centredLeft);
        g.setFont (theme::mono (13.5f));
        g.setColour (c);
        g.drawText (value, r, juce::Justification::centredRight);
    };

    const float rowH = juce::jmin (18.0f, m.getHeight() / 2.0f);
    auto r1 = m.removeFromTop (rowH);
    auto r2 = m.removeFromTop (rowH);
    juce::String widthWord = "-";
    juce::Colour widthColour = theme::faint;
    if (live)
    {
        widthWord = corr < 0.0f ? "OUT OF PHASE" : sideDb < -40.0f ? "MONO" : sideDb < -18.0f ? "NARROW"
                  : sideDb < -6.0f ? "NORMAL" : sideDb < 0.0f ? "WIDE" : "VERY WIDE";
        widthColour = corr < 0.0f ? theme::bad : sideDb >= 0.0f ? theme::yellow : theme::text;
    }
    row (r1, "Side / mid", live ? theme::formatDb (sideDb, 1, "dB") + "  " + widthWord : juce::String ("-"), widthColour);
    const juce::String bal = ! live ? juce::String ("-")
                           : std::abs (balanceDb) < 0.1f ? juce::String ("CENTRE")
                           : (balanceDb > 0.0f ? "L +" : "R +") + juce::String (std::abs (balanceDb), 1) + " dB";
    row (r2, "Balance", bal, live && std::abs (balanceDb) > 1.0f ? theme::yellow : theme::text);
}
