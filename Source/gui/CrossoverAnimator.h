#pragma once

#include "../dsp/BandSplitter.h"
#include <array>
#include <cmath>

/** Where the draggable crossover lines are drawn, frame by frame.

    - The targets are the crossover parameters, ordered exactly like the BandSplitter orders them,
      so a line sits where the audio really splits - and it moves even while the host is stopped
      (nothing waits for the audio thread).
    - A line you drag follows the pointer with no smoothing at all: what you see is where it is.
    - Every other change (automation, a preset, double-click reset, a neighbour pushing it) glides
      there with a critically damped spring in log-frequency: fast, smooth, never overshooting.
    - It is stepped once per display refresh with the real frame time (VBlankAttachment), so the
      motion is evenly paced at whatever rate the monitor runs. */
class CrossoverAnimator
{
public:
    static constexpr int maxXo = ml::BandSplitter::maxCrossovers;

    /** Spring time: about the time to cover most of a jump. */
    static constexpr double glideSeconds = 0.055;

    void setTargets (const std::array<float, maxXo>& hz, int numCrossovers) noexcept
    {
        count = juce::jlimit (0, maxXo, numCrossovers);
        for (int k = 0; k < maxXo; ++k)
        {
            target[(size_t) k] = std::log2 ((double) juce::jmax (1.0f, hz[(size_t) k]));
            if (! started || k >= shownCount) // a new line appears where it belongs
            {
                pos[(size_t) k] = target[(size_t) k];
                vel[(size_t) k] = 0.0;
            }
        }
        shownCount = count;
        started = true;
    }

    /** The line being dragged: drawn exactly here from now on (no glide). */
    void place (int k, double hz) noexcept
    {
        if (k < 0 || k >= maxXo)
            return;
        pos[(size_t) k] = target[(size_t) k] = std::log2 (juce::jmax (1.0, hz));
        vel[(size_t) k] = 0.0;
    }

    void setHeld (int k) noexcept { held = k; }

    /** Advances the glide by dt seconds; true when a line moved enough to redraw. */
    bool step (double dt) noexcept
    {
        if (! started)
            return false;
        dt = juce::jlimit (0.0, 0.1, dt);
        bool moved = false;
        const double omega = 2.0 / glideSeconds;
        const double x = omega * dt;
        const double decay = 1.0 / (1.0 + x + 0.48 * x * x + 0.235 * x * x * x);
        for (int k = 0; k < count; ++k)
        {
            auto& p = pos[(size_t) k];
            auto& v = vel[(size_t) k];
            const double t = target[(size_t) k];
            if (k == held || (std::abs (p - t) < 1.0e-5 && std::abs (v) < 1.0e-4))
            {
                moved = moved || std::abs (p - t) > 1.0e-12;
                p = t;
                v = 0.0;
                continue;
            }
            // critically damped spring (Game Programming Gems 4, "Critically damped ease-in/out")
            const double change = p - t;
            const double temp = (v + omega * change) * dt;
            v = (v - omega * temp) * decay;
            p = t + (change + temp) * decay;
            moved = true;
        }
        return moved;
    }

    bool isGliding() const noexcept
    {
        for (int k = 0; k < count; ++k)
            if (k != held && std::abs (pos[(size_t) k] - target[(size_t) k]) >= 1.0e-5)
                return true;
        return false;
    }

    bool hasStarted() const noexcept { return started; }
    int getCount() const noexcept { return count; }
    /** Drawn position of line k, Hz. */
    double shownHz (int k) const noexcept { return std::exp2 (pos[(size_t) juce::jlimit (0, maxXo - 1, k)]); }
    /** Where line k is going (the parameter, ordered), Hz. */
    double targetHz (int k) const noexcept { return std::exp2 (target[(size_t) juce::jlimit (0, maxXo - 1, k)]); }

private:
    std::array<double, maxXo> pos {}, vel {}, target {};
    int count = 0, shownCount = 0, held = -1;
    bool started = false;
};
