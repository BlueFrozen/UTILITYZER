#pragma once

#include <juce_audio_formats/juce_audio_formats.h>
#include <cmath>

namespace coach
{
/** What the reference analysis and the A/B player accept from an audio file or a downloaded
    preview. A damaged or hand-made header can claim anything: WAV and Ogg store the sample rate as
    a 32-bit number, and 2 GHz would ask the meters (sized in seconds of audio) for gigabytes of
    memory; a rate below 8 kHz puts the K-weighting and crossover filters above Nyquist (NaN
    results). Such files are refused with a reason instead. */
struct AudioLimits
{
    static constexpr double minRate = 8000.0, maxRate = 768000.0;
    static constexpr double maxHours = 6.0;

    /** Empty when the reader can be used, otherwise why not (it completes "Can't use <file>: ").
        Call it before reading any audio. */
    static juce::String problemWith (const juce::AudioFormatReader& r)
    {
        // JUCE's WAV and AIFF readers size a frame from these two header fields and read in
        // 5760-byte pieces: a frame under one byte divides by zero (a crash), a frame bigger than a
        // piece never advances (an endless loop). Real files have 1 - 128 channels of 8 - 64 bits.
        if (r.numChannels < 1 || r.numChannels > 256 || r.bitsPerSample < 8 || r.bitsPerSample > 64)
            return "its header is damaged (" + juce::String ((int) r.numChannels) + " channels of "
                   + juce::String ((int) r.bitsPerSample) + "-bit samples)";

        const double fs = r.sampleRate;
        if (! std::isfinite (fs) || fs < minRate || fs > maxRate)
        {
            const auto rate = std::isfinite (fs) && std::abs (fs) < 1.0e15 ? juce::String ((juce::int64) std::llround (fs)) + " Hz"
                                                                          : juce::String ("not a number");
            return "its sample rate (" + rate + ") isn't supported - files from 8 to 768 kHz work";
        }
        if (r.lengthInSamples <= 0)
            return "it has no audio";
        if ((double) r.lengthInSamples / fs > maxHours * 3600.0)
            return "it's longer than " + juce::String ((int) maxHours) + " hours";
        return {};
    }
};
} // namespace coach
