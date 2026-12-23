#include "ReferencePlayer.h"
#include "AudioLimits.h"
#include "../dsp/LoudnessMeter.h"

namespace coach
{
namespace
{
double besselI0 (double x)
{
    double sum = 1.0, term = 1.0;
    for (int k = 1; k < 40; ++k)
    {
        term *= (x / (2.0 * k)) * (x / (2.0 * k));
        sum += term;
        if (term < 1.0e-12 * sum)
            break;
    }
    return sum;
}
} // namespace

//==============================================================================
class ReferencePlayer::Loader : public juce::Thread
{
public:
    Loader (ReferencePlayer& p, juce::File f) : juce::Thread ("UTILITYZER A/B loader"), owner (p), file (std::move (f)) {}
    ~Loader() override { stopThread (10000); }

    void run() override
    {
        auto setStatus = [this] (const juce::String& s)
        {
            const juce::ScopedLock sl (owner.guiLock);
            owner.status = s;
        };

        juce::AudioFormatManager formats;
        formats.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
        if (reader == nullptr)
        {
            setStatus ("Can't read " + file.getFileName());
            owner.loading.store (false);
            return;
        }
        const double rate = reader->sampleRate;
        const auto length = reader->lengthInSamples;
        if (const auto problem = AudioLimits::problemWith (*reader); problem.isNotEmpty())
        {
            setStatus ("Can't use " + file.getFileName() + ": " + problem);
            owner.loading.store (false);
            return;
        }
        if ((double) length / rate > maxMinutes * 60.0 || length > maxSamples)
        {
            // the limit is 12 minutes, or less at high rates (the memory it takes): say which applies
            const double limit = juce::jmin (maxMinutes, (double) maxSamples / rate / 60.0);
            const double khz = rate / 1000.0;
            setStatus ("Too long (" + juce::String ((double) length / rate / 60.0, 1) + " min): at "
                       + juce::String (khz, std::abs (khz - std::round (khz)) < 0.05 ? 0 : 1) + " kHz files up to "
                       + juce::String (std::floor (limit * 10.0) / 10.0, 1) + " minutes fit");
            owner.loading.store (false);
            return;
        }

        auto t = std::make_shared<Track>();
        t->file = file;
        t->rate = rate;
        t->length = length;
        juce::String title = reader->metadataValues.getValue ("title", reader->metadataValues.getValue ("INAM", {}));
        t->name = title.isNotEmpty() ? title : file.getFileNameWithoutExtension();
        t->audio.setSize (2, (int) length);

        // decode in 1 s pieces so a new load / closing the plugin can interrupt
        setStatus ("Loading " + file.getFileName());
        const int piece = (int) rate;
        const int srcChannels = (int) reader->numChannels;
        for (juce::int64 done = 0; done < length; done += piece)
        {
            if (threadShouldExit())
            {
                owner.loading.store (false);
                return;
            }
            const int n = (int) juce::jmin ((juce::int64) piece, length - done);
            reader->read (&t->audio, (int) done, n, done, true, srcChannels > 1);
        }
        if (srcChannels < 2)
            t->audio.copyFrom (1, 0, t->audio, 0, 0, (int) length);
        for (int ch = 0; ch < 2; ++ch) // a float file can hold NaN / Inf: never play or measure them
            for (juce::int64 done = 0; done < length; done += piece)
                ml::sanitise (t->audio.getWritePointer (ch, (int) done), (int) juce::jmin ((juce::int64) piece, length - done));

        // overview (min / max of the mid signal)
        const int points = 1200;
        t->overview.resize ((size_t) points);
        const float* l = t->audio.getReadPointer (0);
        const float* r = t->audio.getReadPointer (1);
        for (int p = 0; p < points; ++p)
        {
            const auto a = (juce::int64) (length * p / points), b = juce::jmax (a + 1, (juce::int64) (length * (p + 1) / points));
            float lo = 0.0f, hi = 0.0f;
            for (auto i = a; i < b; ++i)
            {
                const float m = 0.5f * (l[i] + r[i]);
                lo = juce::jmin (lo, m);
                hi = juce::jmax (hi, m);
            }
            t->overview[(size_t) p] = { lo, hi };
        }

        // whole-song statistics with the plugin's own meters
        setStatus ("Measuring " + file.getFileName());
        ReferenceAnalyzer analyzer;
        analyzer.prepare (rate);
        ml::LoudnessMeter loudness; // the file's own integrated loudness, valid for short files too
        loudness.prepare (rate);
        for (juce::int64 done = 0; done < length; done += piece)
        {
            if (threadShouldExit())
            {
                owner.loading.store (false);
                return;
            }
            const int n = (int) juce::jmin ((juce::int64) piece, length - done);
            analyzer.process (l + done, r + done, n);
            loudness.process (l + done, r + done, n);
        }
        analyzer.flush();
        t->lufs = loudness.getIntegrated();
        juce::String problem;
        t->metricsValid = analyzer.result (t->metrics, problem);

        buildTable (*t, owner.sessionRateAtomic.load());
        owner.publish (std::move (t));
        setStatus ({});
        owner.loading.store (false);
    }

private:
    ReferencePlayer& owner;
    juce::File file;
};

//==============================================================================
ReferencePlayer::ReferencePlayer() = default;

ReferencePlayer::~ReferencePlayer()
{
    loader.reset();
}

void ReferencePlayer::load (const juce::File& f)
{
    loader.reset(); // stops a load in progress
    requested = f;
    loading.store (true);
    {
        const juce::ScopedLock sl (guiLock);
        status = "Loading " + f.getFileName();
    }
    loader = std::make_unique<Loader> (*this, f);
    loader->startThread();
}

void ReferencePlayer::unload (const juce::String& why)
{
    loader.reset();
    requested = juce::File();
    loading.store (false);
    publish (nullptr);
    const juce::ScopedLock sl (guiLock);
    status = why;
}

juce::String ReferencePlayer::getStatus() const
{
    const juce::ScopedLock sl (guiLock);
    return status;
}

std::shared_ptr<const ReferencePlayer::Track> ReferencePlayer::getTrack() const
{
    const juce::ScopedLock sl (guiLock);
    return guiTrack;
}

void ReferencePlayer::publish (std::shared_ptr<Track> t)
{
    {
        const juce::ScopedLock sl (guiLock);
        guiTrack = t;
    }
    std::shared_ptr<Track> dropped;
    {
        const juce::SpinLock::ScopedLockType sl (swapLock);
        dropped = std::move (pending); // a track that never reached the audio thread, or a retired one
        pending = std::move (t);
        pendingSet = true;
    }
    trackLufs.store (-200.0);
    // 'dropped' is released here, outside the lock and off the audio thread
}

void ReferencePlayer::collectGarbage()
{
    std::shared_ptr<Track> retired;
    {
        const juce::SpinLock::ScopedLockType sl (swapLock);
        if (! pendingSet)
            retired = std::move (pending);
    }
}

void ReferencePlayer::prepare (double fs)
{
    sessionRate = fs > 0.0 ? fs : 48000.0;
    sessionRateAtomic.store (sessionRate);
    if (audioTrack != nullptr && audioTrack->tableRate != sessionRate)
        buildTable (*audioTrack, sessionRate);
    // a track loaded but not yet picked up was built for the old rate: rebuild it too, or it would
    // play through the linear fallback until the next rate change (prepare never runs during render)
    const juce::SpinLock::ScopedLockType sl (swapLock);
    if (pendingSet && pending != nullptr && pending->tableRate != sessionRate)
        buildTable (*pending, sessionRate);
}

void ReferencePlayer::buildTable (Track& t, double fs)
{
    // Kaiser-windowed sinc. Upsampling: cutoff just under the file's Nyquist; downsampling:
    // under the session's Nyquist (anti-aliasing), with proportionally more taps.
    const double ratio = t.rate / fs;
    const double cutoff = 0.5 * juce::jmin (1.0, 1.0 / ratio) * 0.94; // cycles per file sample
    const int zeroCrossings = juce::jlimit (16, 64, (int) std::ceil (16.0 * juce::jmax (1.0, ratio)));
    const int taps = 2 * zeroCrossings;
    const int phases = 512;
    constexpr double beta = 8.6;
    const double norm = besselI0 (beta);

    t.taps = taps;
    t.phases = phases;
    t.table.assign ((size_t) ((phases + 1) * taps), 0.0f);
    for (int p = 0; p <= phases; ++p)
    {
        const double frac = (double) p / phases;
        double sum = 0.0;
        for (int j = 0; j < taps; ++j)
        {
            const double x = (double) (j - zeroCrossings + 1) - frac; // distance in file samples
            const double s = std::abs (x) < 1.0e-9 ? 1.0 : std::sin (2.0 * juce::MathConstants<double>::pi * cutoff * x)
                                                            / (juce::MathConstants<double>::pi * x);
            const double w = std::abs (x) >= zeroCrossings ? 0.0
                                                           : besselI0 (beta * std::sqrt (1.0 - (x / zeroCrossings) * (x / zeroCrossings))) / norm;
            const double h = (std::abs (x) < 1.0e-9 ? 2.0 * cutoff : s) * w;
            t.table[(size_t) (p * taps + j)] = (float) h;
            sum += h;
        }
        // unity DC gain for every phase
        for (int j = 0; j < taps; ++j)
            t.table[(size_t) (p * taps + j)] = (float) (t.table[(size_t) (p * taps + j)] / sum);
    }
    t.tableRate = fs;
}

void ReferencePlayer::jumpTo (double filePosition) noexcept
{
    pos = juce::jmax (0.0, filePosition);
    fadeIn = fadeLen;
}

void ReferencePlayer::pickUp() noexcept
{
    // a new track from the loader (try-lock: never wait on the GUI)
    const juce::SpinLock::ScopedTryLockType sl (swapLock);
    if (sl.isLocked() && pendingSet)
    {
        std::swap (audioTrack, pending); // the old track waits in 'pending' for collectGarbage()
        pendingSet = false;
        pos = 0.0;
        fadeIn = fadeLen;
        trackReady.store (audioTrack != nullptr);
        trackLufs.store (audioTrack != nullptr ? audioTrack->lufs : -200.0);
    }
}

void ReferencePlayer::render (float* outL, float* outR, int n, const Host& host, bool activated) noexcept
{
    pickUp();

    const Track* t = audioTrack.get();
    if (t == nullptr || t->length <= 0)
    {
        juce::FloatVectorOperations::clear (outL, n);
        juce::FloatVectorOperations::clear (outR, n);
        return;
    }

    const double step = t->rate / sessionRate;
    const int m = mode.load();
    const double seekTo = seekRequest.exchange (-1.0);
    if (seekTo >= 0.0)
        jumpTo (seekTo * t->rate);
    if (activated && m == modeCue)
        jumpTo (cueSeconds.load() * t->rate);

    // FREE / CUE play on their own, whatever the DAW's transport does; SYNC follows the timeline
    bool advance = true;
    bool silent = false;
    if (m == modeSync && host.known)
    {
        // the DAW's timeline drives the reference: project 0:00 = the reference's cue point
        const double target = ((double) host.timeInSamples / sessionRate + cueSeconds.load()) * t->rate;
        if (target < 0.0)
            silent = true;
        else if (std::abs (target - pos) > 0.05 * t->rate)
            jumpTo (target);
        silent = silent || ! host.playing;
        advance = host.playing && target >= 0.0;
    }

    const float* srcL = t->audio.getReadPointer (0);
    const float* srcR = t->audio.getReadPointer (1);
    const bool exact = std::abs (step - 1.0) < 1.0e-12 && t->tableRate > 0.0;
    const bool haveTable = t->tableRate == sessionRate && ! t->table.empty();
    const int taps = t->taps, half = taps / 2;

    for (int i = 0; i < n; ++i)
    {
        if (pos >= (double) t->length)
        {
            if (m == modeSync)
                silent = true;
            else
                pos -= (double) t->length * std::floor (pos / (double) t->length); // loop
        }

        float l = 0.0f, r = 0.0f;
        if (! silent)
        {
            const auto i0 = (juce::int64) pos;
            const double frac = pos - (double) i0;
            if (exact && frac < 1.0e-9)
            {
                l = srcL[i0];
                r = srcR[i0];
            }
            else if (haveTable)
            {
                const double ph = frac * t->phases;
                const int p0 = juce::jmin (t->phases - 1, (int) ph);
                const float a = (float) (ph - p0);
                const float* c0 = t->table.data() + (size_t) (p0 * taps);
                const float* c1 = c0 + taps;
                const juce::int64 first = i0 - half + 1;
                for (int j = 0; j < taps; ++j)
                {
                    const juce::int64 k = first + j;
                    if (k < 0 || k >= t->length)
                        continue;
                    const float c = c0[j] + a * (c1[j] - c0[j]);
                    l += c * srcL[k];
                    r += c * srcR[k];
                }
            }
            else // session rate changed since loading: linear until the table is rebuilt
            {
                const juce::int64 k1 = juce::jmin (t->length - 1, i0 + 1);
                l = srcL[i0] + (float) frac * (srcL[k1] - srcL[i0]);
                r = srcR[i0] + (float) frac * (srcR[k1] - srcR[i0]);
            }
            if (fadeIn > 0)
            {
                const float g = 1.0f - (float) fadeIn / (float) fadeLen;
                l *= g;
                r *= g;
                --fadeIn;
            }
        }
        outL[i] = l;
        outR[i] = r;
        if (advance)
            pos += step;
    }
    positionSeconds.store (pos / t->rate);
}
} // namespace coach
