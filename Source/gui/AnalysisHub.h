#pragma once

#include <juce_dsp/juce_dsp.h>
#include "../PluginProcessor.h"

/** Pulls audio from the processor's lock-free ring on the message thread and keeps the
    display-side history every view needs:
      - full-rate L / R / Mid / Side history with a per-sample colour (spectral position)
      - a decimated (~3 kHz) bass history for the bass compartment, raw and filtered with
        the user's cutoff/slope
      - a long-term bass note map (energy per semitone, 31-147 Hz) for the coach */
class AnalysisHub
{
public:
    enum Signal { sigL = 0, sigR, sigM, sigS, numSignals };

    static constexpr int histBits = 20; // 2^20: a 2 s scope window even at 192 kHz
    static constexpr int histSize = 1 << histBits;
    static constexpr int histMask = histSize - 1;
    static constexpr int bassSize = 1 << 15;
    static constexpr int bassMask = bassSize - 1;

    struct NoteMap
    {
        static constexpr int firstMidi = 23; // B0, 30.9 Hz
        static constexpr int numNotes = 28;  // .. D3, 146.8 Hz
        std::array<double, numNotes> energy {};
        int frames = 0;
    };

    explicit AnalysisHub (AudioColorProcessor& p);

    /** Call once per frame on the message thread. */
    void update();

    double getSampleRate() const noexcept    { return sampleRate; }
    juce::int64 getTotal() const noexcept    { return total; }

    /** Newest n samples (ending 'offset' samples before the newest). Missing history reads as silence. */
    void copyLatest (int sig, float* dest, int n, int offset = 0) const noexcept;
    void copyLatestColour (int sig, uint8_t* dest, int n, int offset = 0) const noexcept;

    double getBassRate() const noexcept      { return bassRate; }
    juce::int64 getBassTotal() const noexcept { return bassTotal; }
    void copyLatestBass (int sig, bool filtered, float* dest, int n) const noexcept;
    void setBassFilter (double cutoffHz, int order);
    double bassFilterMagnitude (double hz) const noexcept { return bassFilter.magnitudeAt (hz); }

    const NoteMap& getNoteMap() const noexcept { return noteMap; }

private:
    /** Splits a signal into 4 bands and turns their envelopes into a 0..1 spectral position. */
    struct ColourSplitter
    {
        ml::BiquadCoeffs c1, c2, c3;
        ml::BiquadState s1, s2, s3;
        double env[4] {}, smooth = 0.0;

        void prepare (double fs)
        {
            c1 = ml::BiquadCoeffs::lowpass (fs, 160.0, 0.7071);
            c2 = ml::BiquadCoeffs::lowpass (fs, 1200.0, 0.7071);
            c3 = ml::BiquadCoeffs::lowpass (fs, juce::jmin (6000.0, 0.4 * fs), 0.7071);
            smooth = 1.0 - std::exp (-1.0 / (0.010 * fs));
            s1.reset(); s2.reset(); s3.reset();
            for (auto& e : env) e = 0.0;
        }

        inline uint8_t process (double x) noexcept
        {
            const double low = s1.process (c1, x);
            const double r1 = x - low;
            const double lowMid = s2.process (c2, r1);
            const double r2 = r1 - lowMid;
            const double hiMid = s3.process (c3, r2);
            const double high = r2 - hiMid;

            // Weights compensate the natural spectral tilt of music so treble can reach green
            const double b[4] = { std::abs (low), 2.2 * std::abs (lowMid), 5.0 * std::abs (hiMid), 9.0 * std::abs (high) };
            double sum = 1.0e-12, pos = 0.0;
            for (int i = 0; i < 4; ++i)
            {
                env[i] += smooth * (b[i] - env[i]);
                sum += env[i];
            }
            pos = (env[1] * (1.0 / 3.0) + env[2] * (2.0 / 3.0) + env[3]) / sum;
            return (uint8_t) juce::jlimit (0, 255, (int) std::lround (pos * 255.0));
        }
    };

    void reconfigure (double fs);
    void append (float l, float r) noexcept;
    void accumulateNoteMap();

    AudioColorProcessor& proc;
    double sampleRate = 0.0, bassRate = 3000.0;
    int decimation = 16, decCounter = 0;
    juce::uint64 readPos = 0;
    juce::int64 total = 0, bassTotal = 0;
    juce::uint32 lastGeneration = 0;
    bool primed = false;

    std::array<std::vector<float>, numSignals> hist;
    std::array<std::vector<uint8_t>, numSignals> histColour;
    std::array<ColourSplitter, numSignals> colour;
    int writeIdx = 0;

    ml::ButterworthLowpass<2> antiAlias;
    ml::ButterworthLowpass<4> bassFilter;
    std::array<std::vector<float>, numSignals> bassRaw, bassFilt;
    int bassWrite = 0;

    // note map
    static constexpr int noteFftOrder = 12;
    juce::dsp::FFT noteFft { noteFftOrder };
    std::vector<float> noteBuf, noteWindow;
    int noteHop = 0;
    NoteMap noteMap;

    std::vector<float> tmpL, tmpR;
};
