#include "AnalysisHub.h"

AnalysisHub::AnalysisHub (AudioColorProcessor& p) : proc (p)
{
    for (int s = 0; s < numSignals; ++s)
    {
        hist[(size_t) s].assign ((size_t) histSize, 0.0f);
        histColour[(size_t) s].assign ((size_t) histSize, 0);
        bassRaw[(size_t) s].assign ((size_t) bassSize, 0.0f);
        bassFilt[(size_t) s].assign ((size_t) bassSize, 0.0f);
    }

    const int n = 1 << noteFftOrder;
    noteBuf.assign ((size_t) (2 * n), 0.0f);
    noteWindow.resize ((size_t) n);
    for (int i = 0; i < n; ++i)
        noteWindow[(size_t) i] = 0.5f - 0.5f * std::cos (2.0f * juce::MathConstants<float>::pi * (float) i / (float) (n - 1));

    tmpL.resize (4096);
    tmpR.resize (4096);
}

void AnalysisHub::reconfigure (double fs)
{
    sampleRate = fs;
    decimation = juce::jmax (1, (int) std::lround (fs / 3000.0));
    bassRate = fs / decimation;
    decCounter = 0;

    for (auto& c : colour)
        c.prepare (fs);

    antiAlias.setup (fs, 0.4 * bassRate, 8);
    antiAlias.reset();
    bassFilter.reset();

    for (int s = 0; s < numSignals; ++s)
    {
        std::fill (hist[(size_t) s].begin(), hist[(size_t) s].end(), 0.0f);
        std::fill (histColour[(size_t) s].begin(), histColour[(size_t) s].end(), (uint8_t) 0);
        std::fill (bassRaw[(size_t) s].begin(), bassRaw[(size_t) s].end(), 0.0f);
        std::fill (bassFilt[(size_t) s].begin(), bassFilt[(size_t) s].end(), 0.0f);
    }

    total = bassTotal = 0;
    writeIdx = bassWrite = 0;
    noteMap = {};
    noteHop = 0;
}

void AnalysisHub::setBassFilter (double cutoffHz, int order)
{
    bassFilter.setup (bassRate, juce::jmin (cutoffHz, 0.45 * bassRate), order);
}

void AnalysisHub::update()
{
    juce::ScopedNoDenormals noDenormals;

    const double fs = proc.getAnalysisRate();
    if (fs != sampleRate && fs > 0.0)
        reconfigure (fs);

    const auto gen = proc.getResetGeneration();
    if (gen != lastGeneration)
    {
        lastGeneration = gen;
        noteMap = {};
    }

    const auto& ring = proc.getRing();
    const auto pos = ring.getWritePosition();
    const juce::uint64 maxCatchUp = (juce::uint64) ml::SampleRing::capacity / 2;

    if (! primed)
    {
        // Start with whatever recent audio already exists so the views fill instantly
        readPos = pos > maxCatchUp ? pos - maxCatchUp : 0;
        primed = true;
    }

    if (pos < readPos)
        readPos = pos;

    auto avail = pos - readPos;
    if (avail > maxCatchUp)
    {
        readPos = pos - maxCatchUp;
        avail = maxCatchUp;
    }

    while (avail > 0)
    {
        const int n = (int) std::min<juce::uint64> (avail, (juce::uint64) tmpL.size());
        ring.read (readPos, tmpL.data(), tmpR.data(), n);
        for (int i = 0; i < n; ++i)
            append (tmpL[(size_t) i], tmpR[(size_t) i]);
        readPos += (juce::uint64) n;
        avail -= (juce::uint64) n;
    }
}

void AnalysisHub::append (float l, float r) noexcept
{
    const float v[numSignals] = { l, r, 0.5f * (l + r), 0.5f * (l - r) };

    for (int s = 0; s < numSignals; ++s)
    {
        hist[(size_t) s][(size_t) writeIdx] = v[s];
        histColour[(size_t) s][(size_t) writeIdx] = colour[(size_t) s].process (v[s]);
    }
    writeIdx = (writeIdx + 1) & histMask;
    ++total;

    const double al = antiAlias.processSample (0, l);
    const double ar = antiAlias.processSample (1, r);

    if (++decCounter >= decimation)
    {
        decCounter = 0;
        const double b[numSignals] = { al, ar, 0.5 * (al + ar), 0.5 * (al - ar) };
        for (int s = 0; s < numSignals; ++s)
        {
            bassRaw[(size_t) s][(size_t) bassWrite] = (float) b[s];
            bassFilt[(size_t) s][(size_t) bassWrite] = (float) bassFilter.processSample (s, b[s]);
        }
        bassWrite = (bassWrite + 1) & bassMask;
        ++bassTotal;

        if (++noteHop >= (int) (0.5 * bassRate))
        {
            noteHop = 0;
            accumulateNoteMap();
        }
    }
}

void AnalysisHub::copyLatest (int sig, float* dest, int n, int offset) const noexcept
{
    const auto& h = hist[(size_t) sig];
    const int end = writeIdx - offset;
    for (int i = 0; i < n; ++i)
        dest[i] = h[(size_t) ((end - n + i) & histMask)];
}

void AnalysisHub::copyLatestColour (int sig, uint8_t* dest, int n, int offset) const noexcept
{
    const auto& h = histColour[(size_t) sig];
    const int end = writeIdx - offset;
    for (int i = 0; i < n; ++i)
        dest[i] = h[(size_t) ((end - n + i) & histMask)];
}

void AnalysisHub::copyLatestBass (int sig, bool filtered, float* dest, int n) const noexcept
{
    const auto& h = filtered ? bassFilt[(size_t) sig] : bassRaw[(size_t) sig];
    for (int i = 0; i < n; ++i)
        dest[i] = h[(size_t) ((bassWrite - n + i) & bassMask)];
}

void AnalysisHub::accumulateNoteMap()
{
    const int n = 1 << noteFftOrder;
    if (bassTotal < n)
        return;

    copyLatestBass (sigM, false, noteBuf.data(), n);

    double sq = 0.0;
    for (int i = 0; i < n; ++i)
        sq += (double) noteBuf[(size_t) i] * noteBuf[(size_t) i];
    if (ml::powerToDb (sq / n) < -50.0) // ignore silence / breakdowns without bass
        return;

    for (int i = 0; i < n; ++i)
        noteBuf[(size_t) i] *= noteWindow[(size_t) i];
    std::fill (noteBuf.begin() + n, noteBuf.end(), 0.0f);
    noteFft.performFrequencyOnlyForwardTransform (noteBuf.data(), true);

    const double binHz = bassRate / n;
    for (int note = 0; note < NoteMap::numNotes; ++note)
    {
        const double f = 440.0 * std::pow (2.0, (NoteMap::firstMidi + note - 69) / 12.0);
        const int k0 = (int) std::ceil (f * std::pow (2.0, -1.0 / 24.0) / binHz);
        const int k1 = (int) std::floor (f * std::pow (2.0, 1.0 / 24.0) / binHz);
        double e = 0.0;
        for (int k = juce::jmax (1, k0); k <= juce::jmin (n / 2, k1); ++k)
            e += (double) noteBuf[(size_t) k] * noteBuf[(size_t) k];
        noteMap.energy[(size_t) note] += e;
    }
    ++noteMap.frames;
}
