#pragma once

#include "Theme.h"

/** Animated phase-correlation meter (-1 .. +1).

    The indicator is spring-loaded (it glides and settles with a little overshoot instead of
    jumping), leaves a fading trail, and its colour flows continuously with the value: green at
    +1, teal and yellow towards 0, orange to red once the channels go out of phase. The lit part
    carries a light travelling outwards from the centre. While the correlation is below zero the
    negative half pulses red and the meter is ringed with a red alarm glow. */
class CorrelationMeter
{
public:
    /** Advances the animation by dt seconds towards the measured correlation. */
    void update (float measured, double dt, bool isLive)
    {
        dt = juce::jlimit (0.0, 0.1, dt);
        live = isLive;
        const float target = live ? juce::jlimit (-1.0f, 1.0f, measured) : 0.0f;
        time += dt;

        // critically-damped-ish spring, sub-stepped so it stays smooth at any frame rate
        const int steps = juce::jmax (1, (int) std::ceil (dt / 0.004));
        const float h = (float) (dt / steps);
        constexpr float k = 140.0f, damping = 17.0f;
        for (int i = 0; i < steps; ++i)
        {
            const float acc = k * (target - pos) - damping * vel;
            vel += acc * h;
            pos = juce::jlimit (-1.0f, 1.0f, pos + vel * h);
        }

        trailClock += dt;
        if (trailClock >= 1.0 / 40.0)
        {
            trailClock = 0.0;
            for (size_t i = trail.size() - 1; i > 0; --i)
                trail[i] = trail[i - 1];
            trail[0] = pos;
        }

        // out of phase below zero, with a little hysteresis so the alarm doesn't flicker around 0
        if (! live || pos > 0.03f)
            outOfPhase = false;
        else if (pos < -0.03f)
            outOfPhase = true;
        const float wantAlarm = outOfPhase ? juce::jlimit (0.35f, 1.0f, 0.35f - pos) : 0.0f;
        alarm += (wantAlarm - alarm) * (float) (1.0 - std::exp (-dt / 0.12));
    }

    float getValue() const noexcept { return pos; }
    bool isOutOfPhase() const noexcept { return outOfPhase; }

    /** Colour of a correlation value: green (+1) .. yellow (0) .. red (-1). */
    static juce::Colour colourFor (float v, float alpha = 1.0f)
    {
        v = juce::jlimit (-1.0f, 1.0f, v);
        float hue;
        if (v >= 0.5f)       hue = 0.30f + (v - 0.5f) * 2.0f * 0.12f; // green -> spring green / teal
        else if (v >= 0.0f) hue = 0.14f + v * 2.0f * 0.16f;          // yellow -> green
        else                 hue = 0.10f + v * 0.13f;                 // orange -> red (wraps below 0)
        if (hue < 0.0f)
            hue += 1.0f;
        return juce::Colour::fromHSV (hue, 0.95f, 1.0f, alpha);
    }

    /** Draws the meter in 'bar' (a horizontal strip, about 10-18 px high). */
    void paint (juce::Graphics& g, juce::Rectangle<float> bar) const
    {
        const float cx = bar.getCentreX();
        auto xFor = [&bar] (float v) { return bar.getX() + (v + 1.0f) * 0.5f * bar.getWidth(); };
        const float pulse = 0.5f + 0.5f * (float) std::sin (time * juce::MathConstants<double>::twoPi * 2.6);

        // alarm ring
        if (alarm > 0.01f)
        {
            const auto red = theme::bad;
            for (int i = 3; i >= 1; --i)
            {
                g.setColour (red.withAlpha (alarm * (0.10f + 0.10f * pulse) / (float) i));
                g.fillRoundedRectangle (bar.expanded ((float) i * 2.5f, (float) i * 2.0f), 4.0f + (float) i * 2.0f);
            }
        }

        // recessed track
        g.setColour (juce::Colour (0xff020306));
        g.fillRoundedRectangle (bar, 3.0f);
        {
            juce::Graphics::ScopedSaveState s (g);
            g.reduceClipRegion (bar.toNearestInt());
            g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.7f), 0.0f, bar.getY(),
                                                     juce::Colours::transparentBlack, 0.0f, bar.getY() + bar.getHeight() * 0.5f, false));
            g.fillRect (bar);
        }

        // the negative half glows red while out of phase
        if (alarm > 0.01f)
        {
            const auto neg = bar.withRight (cx);
            g.setGradientFill (juce::ColourGradient (theme::bad.withAlpha (alarm * (0.18f + 0.22f * pulse)), bar.getX(), 0.0f,
                                                     theme::bad.withAlpha (alarm * 0.05f), cx, 0.0f, false));
            g.fillRoundedRectangle (neg, 3.0f);
        }

        // scale: faint colour hint along the whole track + ticks
        {
            juce::ColourGradient hint (colourFor (-1.0f, 0.10f), bar.getX(), 0.0f, colourFor (1.0f, 0.10f), bar.getRight(), 0.0f, false);
            for (float v : { -0.5f, 0.0f, 0.5f })
                hint.addColour ((v + 1.0f) * 0.5f, colourFor (v, 0.10f));
            g.setGradientFill (hint);
            g.fillRoundedRectangle (bar.reduced (1.0f), 2.5f);
            g.setColour (juce::Colours::white.withAlpha (0.18f));
            for (float v : { -0.5f, 0.5f })
                g.fillRect (xFor (v) - 0.5f, bar.getBottom() - 3.0f, 1.0f, 3.0f);
        }

        if (live)
        {
            // lit part, from the centre to the indicator, coloured along its length
            const float x = xFor (pos);
            const auto litArea = juce::Rectangle<float>::leftTopRightBottom (juce::jmin (cx, x), bar.getY() + 1.5f,
                                                                             juce::jmax (cx, x), bar.getBottom() - 1.5f);
            if (litArea.getWidth() > 0.5f)
            {
                juce::ColourGradient fill (colourFor (0.0f), cx, 0.0f, colourFor (pos), x, 0.0f, false);
                for (int i = 1; i < 6; ++i)
                    fill.addColour (i / 6.0, colourFor (pos * (float) i / 6.0f));
                g.setGradientFill (theme::withAlpha (fill, 0.28f));
                g.fillRoundedRectangle (litArea.expanded (0.0f, 2.5f), 3.0f);
                g.setGradientFill (fill);
                g.fillRoundedRectangle (litArea, 2.0f);

                // a light travelling outwards along the lit part (faster when moving)
                const float speed = 0.9f + juce::jmin (3.0f, std::abs (vel));
                const float phase = (float) std::fmod (time * speed, 1.0);
                const float sx = cx + (x - cx) * phase;
                juce::ColourGradient shine (juce::Colours::white.withAlpha (0.55f * (1.0f - phase)), sx, 0.0f,
                                            juce::Colours::transparentWhite, sx + 14.0f, 0.0f, true);
                juce::Graphics::ScopedSaveState s (g);
                g.reduceClipRegion (litArea.toNearestInt());
                g.setGradientFill (shine);
                g.fillRect (litArea);
            }

            // fading trail of the indicator
            for (size_t i = trail.size() - 1; i > 0; --i)
            {
                const float a = 0.22f * (1.0f - (float) i / (float) trail.size());
                g.setColour (colourFor (trail[i], a));
                g.fillRect (xFor (trail[i]) - 1.0f, bar.getY(), 2.0f, bar.getHeight());
            }

            // the indicator: glowing needle
            const auto c = colourFor (pos);
            g.setColour (c.withAlpha (0.25f));
            g.fillRoundedRectangle (juce::Rectangle<float> (x - 5.0f, bar.getY() - 4.0f, 10.0f, bar.getHeight() + 8.0f), 4.0f);
            g.setColour (c);
            g.fillRoundedRectangle (juce::Rectangle<float> (x - 1.8f, bar.getY() - 3.0f, 3.6f, bar.getHeight() + 6.0f), 1.5f);
            g.setColour (juce::Colours::white.withAlpha (0.85f));
            g.fillRect (x - 0.5f, bar.getY() - 2.0f, 1.0f, bar.getHeight() + 4.0f);
        }

        // centre line
        g.setColour (theme::text.withAlpha (0.5f));
        g.fillRect (cx - 0.5f, bar.getY() - 3.0f, 1.0f, bar.getHeight() + 6.0f);
        g.setColour (juce::Colours::black.withAlpha (0.9f));
        g.drawRoundedRectangle (bar, 3.0f, 1.0f);
    }

private:
    float pos = 1.0f, vel = 0.0f, alarm = 0.0f;
    double time = 0.0, trailClock = 0.0;
    bool live = true, outOfPhase = false;
    std::array<float, 10> trail { 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f };
};
