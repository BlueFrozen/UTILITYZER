#pragma once

#include "References.h"
#include "../dsp/LoudnessMeter.h"
#include "../dsp/TruePeakMeter.h"
#include "../dsp/BassCoachAnalyzer.h"
#include "../dsp/BassImpactMeter.h"

namespace coach
{
/** Measures a reference song outside the DAW (an audio file, or the computer's audio output)
    with the very same meters the plugin uses on your mix, so the numbers compare 1:1.
    Only statistics are kept - no audio is stored. One thread feeds it; any thread may read. */
class ReferenceAnalyzer
{
public:
    static constexpr int chunk = 512; // same granularity as a typical DAW block

    void prepare (double fs)
    {
        sampleRate.store (fs);
        loudness.prepare (fs);
        truePeak.reset();
        coachAnalyzer.prepare (fs, chunk);
        coachAnalyzer.reset();
        bassImpact.prepare (fs);
        bassImpact.reset();
        samples.store (0);
    }

    /** right may be nullptr for mono material. */
    void process (const float* left, const float* right, int n) noexcept
    {
        for (int pos = 0; pos < n; pos += chunk)
        {
            const int m = juce::jmin (chunk, n - pos);
            const float* l = left + pos;
            const float* r = right != nullptr ? right + pos : nullptr;
            loudness.process (l, r, m);
            truePeak.process (0, l, m);
            if (r != nullptr)
                truePeak.process (1, r, m);
            coachAnalyzer.process (l, r != nullptr ? r : l, m, loudness.getMomentary(), loudness.getIntegrated());
            bassImpact.process (l, r, m);
        }
        samples.fetch_add (n);
    }

    /** After the last block: make sure every statistic is published. */
    void flush() noexcept
    {
        coachAnalyzer.flush();
        bassImpact.flush();
    }

    double getSampleRate() const noexcept { return sampleRate.load(); }
    double getSeconds() const noexcept
    {
        const double fs = sampleRate.load();
        return fs > 0.0 ? (double) samples.load() / fs : 0.0;
    }
    float getMomentary() const noexcept   { return loudness.getMomentary(); }
    float getShortTerm() const noexcept   { return loudness.getShortTerm(); }
    float getIntegrated() const noexcept  { return loudness.getIntegrated(); }
    float getTruePeakDb() const noexcept  { return truePeak.getMaxDb(); }
    ml::BassImpactSnapshot getBassImpact() const noexcept { return bassImpact.getSnapshot(); }

    /** Final numbers in reference-library units; false (with the reason) when there was not
        enough music to judge. */
    bool result (ReferenceMetrics& out, juce::String& problem) const
    {
        const auto snap = coachAnalyzer.getSnapshot();
        const auto impact = bassImpact.getSnapshot();
        const auto band = computeMetrics (snap, false);
        if (! band.valid || ! impact.integrated.valid (8.0))
        {
            problem = "Only " + fmt (impact.integrated.seconds, 1)
                      + " s of music measured - play at least 10 s, ideally the whole song.";
            return false;
        }
        out = measure (band, impact.integrated, truePeak.getMaxDb());
        return true;
    }

private:
    std::atomic<double> sampleRate { 0.0 };
    std::atomic<juce::int64> samples { 0 };
    ml::LoudnessMeter loudness;
    ml::TruePeakMeter truePeak;
    ml::BassCoachAnalyzer coachAnalyzer;
    ml::BassImpactMeter bassImpact;
};
} // namespace coach
