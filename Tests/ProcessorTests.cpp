// Processor-level checks: the real AudioColorProcessor, fed known signals, output compared with
// what the feature must produce. Run with: AudioColorSnapshot --processor-tests
#include "PluginProcessor.h"
#include "gui/UIState.h"
#include <atomic>
#include <limits>
#include <thread>

namespace ptests
{
namespace
{
int fails = 0, passes = 0;

void check (bool ok, const juce::String& what)
{
    std::printf ("%s  %s\n", ok ? "PASS" : "FAIL", what.toRawUTF8());
    (ok ? passes : fails)++;
}

void setParam (AudioColorProcessor& p, const juce::String& id, float plain)
{
    if (auto* param = p.apvts.getParameter (id))
        param->setValueNotifyingHost (param->convertTo0to1 (plain));
}

struct Rig
{
    explicit Rig (double rate = 48000.0, int blockSize = 512) : fs (rate), block (blockSize)
    {
        proc.setPlayConfigDetails (2, 2, fs, block);
        proc.prepareToPlay (fs, block);
    }

    /** Processes the whole signal in place, block by block. */
    void run (std::vector<float>& l, std::vector<float>& r)
    {
        juce::AudioBuffer<float> buf (2, block);
        juce::MidiBuffer midi;
        for (size_t pos = 0; pos < l.size(); pos += (size_t) block)
        {
            const int n = (int) juce::jmin ((size_t) block, l.size() - pos);
            buf.setSize (2, n, false, false, true);
            buf.copyFrom (0, 0, l.data() + pos, n);
            buf.copyFrom (1, 0, r.data() + pos, n);
            proc.processBlock (buf, midi);
            std::memcpy (l.data() + pos, buf.getReadPointer (0), (size_t) n * sizeof (float));
            std::memcpy (r.data() + pos, buf.getReadPointer (1), (size_t) n * sizeof (float));
        }
    }

    AudioColorProcessor proc;
    double fs;
    int block;
};

std::vector<float> tone (double fs, double seconds, std::initializer_list<std::pair<double, double>> partials, double phase = 0.0)
{
    std::vector<float> x ((size_t) (fs * seconds));
    for (size_t i = 0; i < x.size(); ++i)
    {
        double v = 0.0;
        for (auto [f, a] : partials)
            v += a * std::sin (2.0 * juce::MathConstants<double>::pi * f * (double) i / fs + phase);
        x[i] = (float) v;
    }
    return x;
}

/** Level of the component at f (dBFS, a full-scale sine = 0 dB), Blackman-Harris windowed DFT. */
double toneDb (const float* x, int n, double f, double fs)
{
    double re = 0.0, im = 0.0, wsum = 0.0;
    for (int i = 0; i < n; ++i)
    {
        const double a = 2.0 * juce::MathConstants<double>::pi * i / (n - 1);
        const double w = 0.35875 - 0.48829 * std::cos (a) + 0.14128 * std::cos (2 * a) - 0.01168 * std::cos (3 * a);
        const double ph = 2.0 * juce::MathConstants<double>::pi * f * i / fs;
        re += x[i] * w * std::cos (ph);
        im -= x[i] * w * std::sin (ph);
        wsum += w;
    }
    return 20.0 * std::log10 (juce::jmax (1.0e-12, 2.0 * std::sqrt (re * re + im * im) / wsum));
}

double maxDiff (const std::vector<float>& a, const std::vector<float>& b, size_t from)
{
    double m = 0.0;
    for (size_t i = from; i < a.size(); ++i)
        m = juce::jmax (m, (double) std::abs (a[i] - b[i]));
    return m;
}

//==============================================================================
void listenModes()
{
    constexpr double fs = 48000.0;
    const auto inL = tone (fs, 0.6, { { 440.0, 0.5 } });
    const auto inR = tone (fs, 0.6, { { 1320.0, 0.3 } });
    std::vector<float> zero (inL.size(), 0.0f), mid (inL.size()), side (inL.size());
    for (size_t i = 0; i < inL.size(); ++i)
    {
        mid[i] = 0.5f * (inL[i] + inR[i]);
        side[i] = 0.5f * (inL[i] - inR[i]);
    }

    struct Case { int mode; const char* name; const std::vector<float>* outL; const std::vector<float>* outR; };
    const Case cases[] = {
        { 0, "Stereo", &inL, &inR },
        { 1, "L: left channel on the left speaker only", &inL, &zero },
        { 2, "R: right channel on the right speaker only", &zero, &inR },
        { 3, "Mid: (L+R)/2 on both", &mid, &mid },
        { 4, "Side: (L-R)/2 on both", &side, &side },
    };
    for (const auto& c : cases)
    {
        Rig rig (fs);
        setParam (rig.proc, ParamIDs::listenMode, (float) c.mode);
        auto l = inL, r = inR;
        rig.run (l, r);
        const auto from = (size_t) (0.1 * fs);
        const double dl = maxDiff (l, *c.outL, from), dr = maxDiff (r, *c.outR, from);
        check (dl < 1.0e-5 && dr < 1.0e-5, juce::String ("listen ") + c.name + juce::String::formatted (" (max error L %.1e, R %.1e)", dl, dr));
    }
}

//==============================================================================
void bitDepth()
{
    constexpr double fs = 48000.0;
    const auto inL = tone (fs, 1.0, { { 997.0, 0.6 }, { 3001.0, 0.25 } });
    const auto inR = tone (fs, 1.0, { { 997.0, 0.6 }, { 3001.0, 0.25 } }, 1.0);

    for (double bits : { 16.0, 12.0, 8.0, 6.0, 4.0, 2.0 })
    {
        for (bool dither : { false, true })
        {
            Rig rig (fs);
            setParam (rig.proc, ParamIDs::bitsOn, 1.0f);
            setParam (rig.proc, ParamIDs::bitDepth, (float) bits);
            setParam (rig.proc, ParamIDs::dither, dither ? 1.0f : 0.0f);
            setParam (rig.proc, ParamIDs::ditherShape, 0.0f);
            auto l = inL, r = inR;
            rig.run (l, r);

            const double lsb = std::exp2 (1.0 - bits);
            double errSq = 0.0, worst = 0.0, offGrid = 0.0;
            std::set<long long> levels;
            const size_t from = 4800;
            for (size_t i = from; i < l.size(); ++i)
            {
                const double q = l[i] / lsb;
                offGrid = juce::jmax (offGrid, std::abs (q - std::round (q)));
                levels.insert ((long long) std::llround (q));
                const double e = (double) l[i] - (double) inL[i];
                errSq += e * e;
                worst = juce::jmax (worst, std::abs (e));
            }
            const double rms = std::sqrt (errSq / (double) (l.size() - from));
            double expected = dither ? 0.5 * lsb : lsb / std::sqrt (12.0); // TPDF: LSB^2/12 + LSB^2/6
            // (2 bits: levels -1, -0.5, 0, +0.5 - the peaks above +0.5 clip like a 2-bit file)
            const bool clips = bits <= 2.0 && ! dither;
            if (clips)
                expected = rms;
            const double ratioDb = 20.0 * std::log10 (rms / expected);
            juce::String what = juce::String::formatted ("bits %.0f %ls: error %.1f dBFS (theory %.1f), %d levels, off-grid %.1e",
                                                         bits, dither ? L"TPDF" : L"no dither", 20.0 * std::log10 (rms),
                                                         20.0 * std::log10 (expected), (int) levels.size(), offGrid);
            if (clips)
                what << " (clips above +0.5, like a 2-bit file)";
            const bool rmsOk = std::abs (ratioDb) < (bits <= 2.0 ? 3.0 : 1.0);
            const bool gridOk = offGrid < 0.02;
            const bool boundOk = dither || clips || worst <= 0.5 * lsb * 1.0001 + 1.0e-6;
            check (rmsOk && gridOk && boundOk && (int) levels.size() <= (int) std::exp2 (bits), what);
        }
    }
}

//==============================================================================
/** DITHER is off until asked for: in a new instance, and in sessions saved while it was on by default
    but had nothing to do (the bit-depth preview off). Sessions that used it keep their sound. */
void ditherOffByDefault()
{
    auto on = [] (AudioColorProcessor& p, const juce::String& id) { return p.apvts.getRawParameterValue (id)->load() > 0.5f; };
    auto noiseInSilence = [] (Rig& rig)
    {
        std::vector<float> l (9600, 0.0f), r (9600, 0.0f);
        rig.run (l, r);
        float peak = 0.0f;
        for (size_t i = 2400; i < l.size(); ++i)
            peak = std::max ({ peak, std::abs (l[i]), std::abs (r[i]) });
        return peak;
    };

    {
        Rig rig;
        const bool offAtStart = ! on (rig.proc, ParamIDs::dither) && ! on (rig.proc, ParamIDs::bitsOn);
        setParam (rig.proc, ParamIDs::bitsOn, 1.0f);
        setParam (rig.proc, ParamIDs::bitDepth, 8.0f);
        const float plain = noiseInSilence (rig);
        setParam (rig.proc, ParamIDs::dither, 1.0f);
        const float dithered = noiseInSilence (rig);
        check (offAtStart && plain == 0.0f && dithered > 0.0f,
               juce::String ("A new instance opens with DITHER off: 8-bit silence stays silent (peak ") + juce::String (plain)
                   + "), and hisses once DITHER is pressed (" + juce::String (dithered, 4) + ")");
    }

    // sessions: 'format' is what the version that saved them wrote (none before dither went off by default)
    auto reload = [&on] (bool bits, bool oldFormat)
    {
        Rig a, b;
        setParam (a.proc, ParamIDs::dither, 1.0f);
        setParam (a.proc, ParamIDs::bitsOn, bits ? 1.0f : 0.0f);
        juce::MemoryBlock saved;
        a.proc.getStateInformation (saved);
        if (oldFormat)
        {
            auto xml = juce::AudioProcessor::getXmlFromBinary (saved.getData(), (int) saved.getSize());
            xml->removeAttribute ("format");
            juce::AudioProcessor::copyXmlToBinary (*xml, saved);
        }
        b.proc.setStateInformation (saved.getData(), (int) saved.getSize());
        return on (b.proc, ParamIDs::dither);
    };
    const bool oldIdle = reload (false, true), oldUsed = reload (true, true), newIdle = reload (false, false);
    check (! oldIdle && oldUsed && newIdle,
           juce::String ("Sessions: dither saved by an older version with the bit-depth preview off opens off (") + (oldIdle ? "NO" : "yes")
               + "), with the preview on it stays (" + (oldUsed ? "yes" : "NO") + "), and what you set from now on is kept ("
               + (newIdle ? "yes" : "NO") + ")");
}

//==============================================================================
void sampleRate()
{
    constexpr double fs = 48000.0;
    const auto in = tone (fs, 1.5, { { 1000.0, 0.4 }, { 6000.0, 0.4 } });

    auto render = [&] (int mode, double hz)
    {
        Rig rig (fs);
        setParam (rig.proc, ParamIDs::srcOn, 1.0f);
        setParam (rig.proc, ParamIDs::srcRate, (float) hz);
        setParam (rig.proc, ParamIDs::srcMode, (float) mode);
        auto l = in, r = in;
        rig.run (l, r);
        return l;
    };
    auto level = [&] (const std::vector<float>& y, double f)
    {
        const int from = (int) (0.5 * fs);
        return toneDb (y.data() + from, (int) y.size() - from, f, fs);
    };

    {
        const auto y = render (0, 8000.0);
        const double base = level (y, 1000.0), above = level (y, 6000.0), alias = level (y, 2000.0);
        check (std::abs (base - 20.0 * std::log10 (0.4)) < 0.3 && above < -90.0 && alias < -90.0,
               juce::String::formatted ("SRC clean 8 kHz: 1 kHz %.2f dB, 6 kHz %.1f dB, alias 2 kHz %.1f dB", base, above, alias));
    }
    {
        const auto y = render (1, 8000.0);
        const double alias = level (y, 2000.0);
        check (alias > -30.0, juce::String::formatted ("SRC raw 8 kHz: 6 kHz folds to 2 kHz at %.1f dB", alias));
    }
    {
        // stepped: clean sampling (no alias, 6 kHz gone) but held steps -> images of 1 kHz at 8k +/- 1k,
        // shaped by the hold's sinc response: 7 kHz at sinc(7/8)/sinc(1/8) = -16.9 dB, 9 kHz at -19.1 dB
        const auto y = render (2, 8000.0);
        const double base = level (y, 1000.0), alias = level (y, 2000.0), i7 = level (y, 7000.0), i9 = level (y, 9000.0);
        const double ref = 20.0 * std::log10 (0.4);
        check (std::abs (base - (ref - 0.22)) < 0.3 && alias < -90.0 && std::abs ((i7 - base) + 16.9) < 0.6 && std::abs ((i9 - base) + 19.0) < 0.6,
               juce::String::formatted ("SRC stepped 8 kHz: 1 kHz %.2f dB, images 7 kHz %.1f / 9 kHz %.1f dB (re 1 kHz), alias %.1f dB",
                                        base, i7 - base, i9 - base, alias));
    }
    {
        // stepped below 1/16 of the session rate (low-rate path): 50 Hz at 1 kHz -> images at 950 / 1050 Hz
        Rig rig (fs);
        const auto in50 = tone (fs, 2.0, { { 50.0, 0.4 } });
        setParam (rig.proc, ParamIDs::srcOn, 1.0f);
        setParam (rig.proc, ParamIDs::srcRate, 1000.0f);
        setParam (rig.proc, ParamIDs::srcMode, 2.0f);
        auto l = in50, r = in50;
        rig.run (l, r);
        const int from = (int) (0.5 * fs);
        const double base = toneDb (l.data() + from, (int) l.size() - from, 50.0, fs);
        const double img = toneDb (l.data() + from, (int) l.size() - from, 950.0, fs);
        check (img - base > -30.0 && img - base < -20.0,
               juce::String::formatted ("SRC stepped 1 kHz: image at 950 Hz %.1f dB re 50 Hz (hold: -25.6 dB)", img - base));
    }
}
//==============================================================================
void widthSoloMute()
{
    constexpr double fs = 48000.0;
    const auto in = tone (fs, 1.5, { { 100.0, 0.4 }, { 5000.0, 0.4 } });
    auto render = [&] (const juce::String& id)
    {
        Rig rig (fs);
        setParam (rig.proc, ParamIDs::widthBands, 2.0f);
        setParam (rig.proc, ParamIDs::widthXover (0), 1000.0f);
        if (id.isNotEmpty())
            setParam (rig.proc, id, 1.0f);
        auto l = in, r = in;
        rig.run (l, r);
        const int from = (int) (0.5 * fs);
        return std::make_pair (toneDb (l.data() + from, (int) l.size() - from, 100.0, fs),
                               toneDb (l.data() + from, (int) l.size() - from, 5000.0, fs));
    };
    const double ref = 20.0 * std::log10 (0.4);
    {
        const auto [lo, hi] = render ({});
        check (std::abs (lo - ref) < 0.1 && std::abs (hi - ref) < 0.1,
               juce::String::formatted ("width bands untouched: 100 Hz %.2f dB, 5 kHz %.2f dB", lo, hi));
    }
    {
        const auto [lo, hi] = render (ParamIDs::widthSolo (0));
        check (std::abs (lo - ref) < 0.3 && hi < ref - 45.0,
               juce::String::formatted ("width band 1 solo: 100 Hz %.2f dB, 5 kHz %.1f dB", lo, hi));
    }
    {
        const auto [lo, hi] = render (ParamIDs::widthMute (0));
        check (lo < ref - 60.0 && std::abs (hi - ref) < 0.3,
               juce::String::formatted ("width band 1 mute: 100 Hz %.1f dB, 5 kHz %.2f dB", lo, hi));
    }
}
//==============================================================================
// 1.5.2 requests: unity gain counter-moves the knobs; all-soloed / all-muted bands cancel
float plain (AudioColorProcessor& p, const juce::String& id)
{
    return p.apvts.getRawParameterValue (id)->load();
}

/** Lets the message thread run: the UNITY link moves the other knob there. */
void settle()
{
    juce::MessageManager::getInstance()->runDispatchLoopUntil (30);
}

/** The link tests need a message loop that delivers async updates: check that first. */
void messageLoopWorks()
{
    struct Probe : juce::AsyncUpdater
    {
        std::atomic<int> count { 0 };
        void handleAsyncUpdate() override { ++count; }
    } probe;
    auto* mm = juce::MessageManager::getInstance();
    const bool messageThread = mm->isThisTheMessageThread();
    probe.triggerAsyncUpdate();
    const bool running = mm->runDispatchLoopUntil (100);
    check (probe.count.load() == 1, juce::String ("test harness: the message loop delivers async updates (message thread ")
                                        + (messageThread ? "yes" : "NO") + ", loop running " + (running ? "yes" : "NO")
                                        + ", delivered " + juce::String (probe.count.load()) + ")");
}

/** 0 dB is exactly 0, and every 0.1 dB step the number it says, whatever way the processor rounds (on
    Apple Silicon a multiply-add is one operation: 0 dB came back from a session as 0.0000004 dB). */
void gainSteps()
{
    AudioColorProcessor p;
    for (const juce::String& id : { juce::String (ParamIDs::gain), juce::String (ParamIDs::inputGain) })
    {
        auto* param = p.apvts.getParameter (id);
        const auto* raw = p.apvts.getRawParameterValue (id);
        int wrong = 0;
        juce::String first;
        for (int i = -240; i <= 240; ++i)
        {
            const float want = (float) (i / 10.0);
            param->setValueNotifyingHost (0.25f); // (from somewhere else, so that the value is set anew)
            param->setValueNotifyingHost (param->convertTo0to1 (want));
            const float got = raw->load();
            const auto text = param->getText (param->getValue(), 32);
            if (got != want || std::signbit (got) != (i < 0) || text != juce::String (want, 1))
                if (wrong++ == 0)
                    first = juce::String::formatted (" - %.1f dB is %.9g dB, shown as ", (double) want, (double) got) + text;
        }
        check (wrong == 0, id + ": 0 dB is exactly 0, and all 481 steps are exact" + first);
    }
}

void gainLink()
{
    constexpr double fs = 48000.0;
    Rig rig (fs);
    auto& p = rig.proc;
    struct Gestures : juce::AudioProcessorParameter::Listener
    {
        void parameterValueChanged (int, float) override {}
        void parameterGestureChanged (int, bool starting) override { (starting ? begins : ends)++; }
        int begins = 0, ends = 0;
    } outGestures;
    auto* in = p.apvts.getParameter (ParamIDs::inputGain);
    auto* out = p.apvts.getParameter (ParamIDs::gain);
    out->addListener (&outGestures);

    // off: independent
    setParam (p, ParamIDs::gain, 3.0f);
    setParam (p, ParamIDs::inputGain, 6.0f);
    settle();
    const bool independent = std::abs (plain (p, ParamIDs::gain) - 3.0f) < 0.01f;
    // on: the output jumps to minus the input...
    setParam (p, ParamIDs::gainMatch, 1.0f);
    settle();
    const float atOn = plain (p, ParamIDs::gain);
    // ... and turning either knob turns the other the opposite way, with gestures for the host: a drag
    // (the link opens a gesture on the other knob while the drag lasts) and a quick click
    const int b0 = outGestures.begins;
    in->beginChangeGesture();
    settle();
    in->setValueNotifyingHost (in->convertTo0to1 (7.0f));
    settle();
    in->setValueNotifyingHost (in->convertTo0to1 (9.5f));
    settle();
    const bool openDuringDrag = outGestures.begins == b0 + 1 && outGestures.ends == b0;
    in->endChangeGesture();
    settle();
    const float afterIn = plain (p, ParamIDs::gain);
    const bool dragGestured = openDuringDrag && outGestures.begins == b0 + 1 && outGestures.ends == outGestures.begins;
    in->beginChangeGesture();
    in->setValueNotifyingHost (in->convertTo0to1 (8.0f));
    in->endChangeGesture();
    settle();
    const float afterClick = plain (p, ParamIDs::gain);
    const bool gestured = dragGestured && outGestures.begins == b0 + 2 && outGestures.ends == outGestures.begins;
    setParam (p, ParamIDs::gain, 4.0f);
    settle();
    const float inAfterOut = plain (p, ParamIDs::inputGain);
    // off again: independent
    setParam (p, ParamIDs::gainMatch, 0.0f);
    setParam (p, ParamIDs::inputGain, 1.0f);
    settle();
    const bool freeAgain = std::abs (plain (p, ParamIDs::gain) - 4.0f) < 0.01f;
    out->removeListener (&outGestures);
    check (independent && std::abs (atOn + 6.0f) < 0.01f && std::abs (afterIn + 9.5f) < 0.01f && std::abs (afterClick + 8.0f) < 0.01f
               && std::abs (inAfterOut + 4.0f) < 0.01f && gestured && freeAgain,
           juce::String::formatted ("UNITY GAIN links the knobs: on -> output %.1f (input +6), input +9.5 -> output %.1f, output +4 -> "
                                    "input %.1f; host sees the output gesture %ls; off -> independent %ls",
                                    atOn, afterIn, inAfterOut, gestured ? L"yes" : L"NO", freeAgain && independent ? L"yes" : L"NO"));

    // the audio: linked knobs cancel exactly, also while they move
    {
        Rig r2 (fs);
        setParam (r2.proc, ParamIDs::gainMatch, 1.0f);
        auto l = tone (fs, 1.0, { { 440.0, 0.25 } }), rr = l;
        const auto ref = l;
        r2.run (l, rr);
        double worstDb = 0.0;
        for (int k = 0; k < 6; ++k)
        {
            setParam (r2.proc, ParamIDs::inputGain, k % 2 == 0 ? 12.0f : -6.0f);
            auto a = tone (fs, 0.25, { { 440.0, 0.25 } }), b = a;
            const auto dry = a;
            r2.run (a, b);
            for (size_t s0 = 0; s0 + 480 <= a.size(); s0 += 480)
            {
                double e = 0.0, d = 0.0;
                for (size_t i = s0; i < s0 + 480; ++i) { e += (double) a[i] * a[i]; d += (double) dry[i] * dry[i]; }
                worstDb = juce::jmax (worstDb, std::abs (10.0 * std::log10 (e / d)));
            }
        }
        check (worstDb < 0.1, juce::String::formatted ("UNITY GAIN: input jumps of +12 / -6 dB, the output knob following -> "
                                                       "level change at most %.3f dB (10 ms windows)", worstDb));
    }

    // a session saved with UNITY GAIN on: the knobs counter-move from output = minus input
    {
        Rig r3 (fs);
        setParam (r3.proc, ParamIDs::inputGain, 5.0f);
        setParam (r3.proc, ParamIDs::gain, 2.0f); // (unity off while setting up)
        setParam (r3.proc, ParamIDs::gainMatch, 1.0f);
        setParam (r3.proc, ParamIDs::gain, 2.0f); // now linked: input -> -2 (on the message thread)
        settle();
        juce::MemoryBlock mb;
        r3.proc.getStateInformation (mb);
        Rig r4 (fs);
        r4.proc.setStateInformation (mb.getData(), (int) mb.getSize());
        const float i4 = plain (r4.proc, ParamIDs::inputGain), o4 = plain (r4.proc, ParamIDs::gain);
        check (std::abs (i4 + o4) < 0.01f && std::abs (i4 + 2.0f) < 0.01f,
               juce::String::formatted ("UNITY GAIN session restored: input %.1f, output %.1f (they cancel)", i4, o4));
    }
}

// UNITY GAIN with both knobs moved at once from two threads (automation on one while the other is
// turned): the link used to move the other knob from inside JUCE's lock on the first, so the two
// threads took the two locks in opposite orders and could deadlock - the DAW would hang
void gainLinkThreads()
{
    auto* rig = new Rig (48000.0); // not deleted if the threads deadlock (they still use it)
    auto& p = rig->proc;
    setParam (p, ParamIDs::gainMatch, 1.0f);
    auto* in = p.apvts.getParameter (ParamIDs::inputGain);
    auto* out = p.apvts.getParameter (ParamIDs::gain);
    std::atomic<bool> running { true };
    std::atomic<int> movesIn { 0 }, movesOut { 0 };
    std::thread a ([&]
    {
        juce::Random r (1);
        while (running.load())
        {
            in->setValueNotifyingHost (r.nextFloat());
            ++movesIn;
        }
    });
    std::thread b ([&]
    {
        juce::Random r (2);
        while (running.load())
        {
            out->setValueNotifyingHost (r.nextFloat());
            ++movesOut;
        }
    });

    // watch for 1.5 s while the message thread keeps running (the link's knob moves happen there)
    bool stalled = false;
    int lastIn = -1, lastOut = -1;
    double lastProgress = juce::Time::getMillisecondCounterHiRes();
    const double t0 = lastProgress;
    while (juce::Time::getMillisecondCounterHiRes() - t0 < 1500.0)
    {
        juce::MessageManager::getInstance()->runDispatchLoopUntil (10);
        const int ni = movesIn.load(), no = movesOut.load();
        const double now = juce::Time::getMillisecondCounterHiRes();
        if (ni != lastIn && no != lastOut)
            lastProgress = now;
        lastIn = ni;
        lastOut = no;
        if (now - lastProgress > 700.0)
        {
            stalled = true;
            break;
        }
    }
    running.store (false);
    if (stalled)
    {
        a.detach(); // deadlocked: they never return
        b.detach();
        check (false, juce::String::formatted ("UNITY GAIN, both knobs moved from two threads: DEADLOCK after %d / %d moves",
                                               movesIn.load(), movesOut.load()));
        return;
    }
    a.join();
    b.join();
    // the last move wins and the knobs end up cancelling
    juce::MessageManager::getInstance()->runDispatchLoopUntil (50);
    const float i = plain (p, ParamIDs::inputGain), o = plain (p, ParamIDs::gain);
    check (std::abs (i + o) < 0.01f,
           juce::String::formatted ("UNITY GAIN, both knobs moved from two threads for 1.5 s (%d / %d moves): no deadlock, "
                                    "the knobs end up cancelling (input %.2f, output %.2f)",
                                    movesIn.load(), movesOut.load(), i, o));
    delete rig;
}

/** Hosts load and save on other threads too (autosave, undo history, duplicating a track). The UI
    settings saved with a session live in a tree the window changes on the message thread. */
void stateOffMessageThread()
{
    auto uiOf = [] (const juce::MemoryBlock& m)
    {
        if (auto xml = juce::AudioProcessor::getXmlFromBinary (m.getData(), (int) m.getSize()))
            return juce::ValueTree::fromXml (*xml).getChildWithName ("UI");
        return juce::ValueTree();
    };

    // a plain save and reload (on the message thread, as most hosts do): every UI setting comes back.
    // (XML hands the values back as text - "14" - and the range check took text for garbage: the
    // FFT size, tilt, scope, LUFS target, pages and Bass Room settings all reset on every reload)
    {
        Rig a, b;
        const std::pair<juce::Identifier, juce::var> settings[] = {
            { ui::viewMode, 2 }, { ui::fftOrder, 14 }, { ui::tilt, 4 }, { ui::response, 900.0 }, { ui::rangeDb, 120 },
            { ui::peakHold, false }, { ui::scopeWindowMs, 250.0 }, { ui::scopeRefreshHz, 60.0 }, { ui::scopeTrigger, false },
            { ui::scopeZoom, 4.0 }, { ui::lufsTarget, 3 }, { ui::coachMode, 2 }, { ui::coachTab, 1 }, { ui::page, 1 },
            { ui::uiScale, 1.5 }, { ui::uiScaleUser, true }, { ui::bassView, 2 }, { ui::bassGear, 1 }, { ui::abMode, 2 },
            { ui::abCue, 12.5 }, { ui::abMatch, false }, { ui::bassFftOrder, 13 }, { ui::bassResponse, 1200.0 },
            { ui::target, "avg:Trap" } };
        for (auto& [id, value] : settings)
            a.proc.uiState.setProperty (id, value, nullptr);
        juce::MemoryBlock saved;
        a.proc.getStateInformation (saved);
        b.proc.setStateInformation (saved.getData(), (int) saved.getSize());
        juce::StringArray lost;
        for (auto& [id, value] : settings)
        {
            const auto now = b.proc.uiState.getProperty (id);
            const bool same = value.isString() ? now.toString() == value.toString() : std::abs ((double) now - (double) value) < 1.0e-9;
            if (! same)
                lost.add (id.toString() + " " + value.toString() + " -> " + now.toString());
        }
        check (lost.isEmpty(), "Every UI setting survives saving and reloading the session ("
                                   + juce::String ((int) std::size (settings)) + " settings)"
                                   + (lost.isEmpty() ? juce::String() : "; reset: " + lost.joinIntoString (", ")));
    }

    // loaded on a loader thread, saved right away (before the message thread has run): the save must
    // hold the UI settings just loaded, not the instance's previous ones
    {
        Rig a, b;
        a.proc.uiState.setProperty (ui::bassView, 2, nullptr);
        a.proc.uiState.setProperty (ui::fftOrder, 14, nullptr);
        juce::MemoryBlock saved, again;
        a.proc.getStateInformation (saved);
        std::thread loader ([&]
        {
            b.proc.setStateInformation (saved.getData(), (int) saved.getSize());
            b.proc.getStateInformation (again);
        });
        loader.join();
        const auto ui = uiOf (again);
        const bool savedRight = (int) ui.getProperty (ui::bassView, -1) == 2 && (int) ui.getProperty (ui::fftOrder, -1) == 14;
        juce::MessageManager::getInstance()->runDispatchLoopUntil (50); // the window's tree gets it now
        const bool applied = (int) b.proc.uiState.getProperty (ui::bassView, -1) == 2;
        const auto first = uiOf (saved);
        check (savedRight && applied, juce::String ("State loaded and saved again on a loader thread: the save holds the loaded UI settings (")
                                          + (savedRight ? "yes" : "NO - the previous ones") + "), the window gets them ("
                                          + (applied ? "yes" : "NO") + ")"
                                          + (savedRight && applied ? juce::String()
                                                                   : " [bass view / FFT order: saved " + first.getProperty (ui::bassView).toString()
                                                                         + " / " + first.getProperty (ui::fftOrder).toString() + ", saved again "
                                                                         + ui.getProperty (ui::bassView).toString() + " / "
                                                                         + ui.getProperty (ui::fftOrder).toString() + ", window "
                                                                         + b.proc.uiState.getProperty (ui::bassView).toString() + "]"));
    }

    // saved on another thread while the window keeps changing UI settings (the race checker build
    // shows the race this used to be: the save read the tree the window was writing)
    {
        Rig r;
        std::atomic<bool> running { true };
        std::atomic<int> saves { 0 }, bad { 0 };
        std::thread saver ([&]
        {
            while (running.load())
            {
                juce::MemoryBlock m;
                r.proc.getStateInformation (m);
                if (! uiOf (m).isValid())
                    ++bad;
                ++saves;
            }
        });
        int k = 0;
        const double t0 = juce::Time::getMillisecondCounterHiRes();
        while (juce::Time::getMillisecondCounterHiRes() - t0 < 800.0)
        {
            r.proc.uiState.setProperty (ui::uiScale, 1.0 + 0.001 * (k % 500), nullptr);
            r.proc.uiState.setProperty (ui::bassView, k % 3, nullptr);
            if (k % 40 == 0) // new properties too: the property list grows (reallocates)
                r.proc.uiState.setProperty (juce::Identifier ("testProbe" + juce::String (k / 40 % 64)), k, nullptr);
            if (++k % 200 == 0)
                juce::MessageManager::getInstance()->runDispatchLoopUntil (1);
        }
        running.store (false);
        saver.join();
        check (bad.load() == 0 && saves.load() > 20,
               "State saved on another thread " + juce::String (saves.load()) + " times while the window changed UI settings "
                   + juce::String (k) + " times: every save complete");
    }
}

void allOnCancels()
{
    Rig rig (48000.0);
    auto& p = rig.proc;
    setParam (p, ParamIDs::numBands, 4.0f);
    for (int b = 0; b < 3; ++b)
        setParam (p, ParamIDs::solo (b), 1.0f);
    const bool keptThree = ! p.cancelWhenAllOn (ParamIDs::solo, 4) && plain (p, ParamIDs::solo (0)) > 0.5f;
    setParam (p, ParamIDs::solo (3), 1.0f);
    const bool cancelled = p.cancelWhenAllOn (ParamIDs::solo, 4);
    bool allOff = true;
    for (int b = 0; b < ml::BandSplitter::maxBands; ++b)
        allOff = allOff && plain (p, ParamIDs::solo (b)) < 0.5f;
    for (int b = 0; b < 4; ++b)
        setParam (p, ParamIDs::mute (b), 1.0f);
    const bool muteCancelled = p.cancelWhenAllOn (ParamIDs::mute, 4) && plain (p, ParamIDs::mute (2)) < 0.5f;
    check (keptThree && cancelled && allOff && muteCancelled,
           juce::String::formatted ("bands: 3 of 4 soloed stay soloed (%ls); all 4 soloed -> every solo off (%ls); all 4 muted -> every mute off (%ls)",
                                    keptThree ? L"yes" : L"NO", cancelled && allOff ? L"yes" : L"NO", muteCancelled ? L"yes" : L"NO"));
}

//==============================================================================
// 1.5.2 review: every check below failed before its fix
std::vector<float> slice (const std::vector<float>& x, size_t from, size_t to)
{
    return { x.begin() + (std::ptrdiff_t) from, x.begin() + (std::ptrdiff_t) juce::jmin (to, x.size()) };
}

bool allFinite (const std::vector<float>& x)
{
    for (auto v : x)
        if (! std::isfinite (v))
            return false;
    return true;
}

void robustness()
{
    constexpr double fs = 48000.0;
    // ---- one NaN / Inf / absurd sample from a misbehaving plug-in upstream ----
    // Every filter that "always runs" (DC filter, phase all-pass, width split, bass listen, meters)
    // used to keep the NaN for good: switching any of them on later gave a dead output.
    {
        Rig rig (fs);
        auto l = tone (fs, 1.0, { { 1000.0, 0.25 } }), r = l;
        l[24000] = std::numeric_limits<float>::quiet_NaN();
        r[24007] = std::numeric_limits<float>::infinity();
        l[24300] = 1.0e30f;
        rig.run (l, r);
        const bool firstOk = allFinite (l) && allFinite (r);
        setParam (rig.proc, ParamIDs::dcFilter, 1.0f);
        setParam (rig.proc, ParamIDs::phaseRotate, 90.0f);
        setParam (rig.proc, ParamIDs::width (0), 150.0f);
        setParam (rig.proc, ParamIDs::bassListen, 1.0f);
        auto l2 = tone (fs, 2.0, { { 1000.0, 0.25 }, { 60.0, 0.25 } }), r2 = l2;
        rig.run (l2, r2);
        const bool laterOk = allFinite (l2) && allFinite (r2);
        double peak = 0.0;
        for (size_t i = (size_t) fs; i < l2.size(); ++i)
            peak = juce::jmax (peak, (double) std::abs (l2[i]));
        const float momentary = rig.proc.getLoudness().getMomentary();
        check (firstOk && laterOk && peak > 0.05 && momentary > -40.0f,
               juce::String::formatted ("NaN / Inf / 1e30 input: output finite (%ls, then %ls), bass listen still plays (peak %.2f), "
                                        "loudness still measured (%.1f LUFS)",
                                        firstOk ? L"yes" : L"NO", laterOk ? L"yes" : L"NO", peak, momentary));
    }
    // ---- phase APPLY TO switched while the phase is turned: no click ----
    {
        Rig rig (fs);
        setParam (rig.proc, ParamIDs::phaseRotate, 90.0f);
        auto l = tone (fs, 1.0, { { 220.0, 0.5 } }), r = l;
        rig.run (l, r);
        setParam (rig.proc, ParamIDs::phaseTarget, 1.0f); // LEFT: the right channel stops being rotated
        auto l2 = tone (fs, 0.5, { { 220.0, 0.5 } }), r2 = l2;
        rig.run (l2, r2);
        double worst = std::abs (r2[0] - r.back());
        for (size_t i = 1; i < (size_t) (0.1 * fs); ++i)
            worst = juce::jmax (worst, (double) std::abs (r2[i] - r2[i - 1]));
        const double sineStep = 0.5 * 2.0 * juce::MathConstants<double>::pi * 220.0 / fs;
        check (worst < 1.6 * sineStep,
               juce::String::formatted ("phase APPLY TO both -> left at 90 deg: largest step on the right %.4f (a 220 Hz sine's own: %.4f)",
                                        worst, sineStep));
    }
    // ---- the sample-rate delta: only what the conversion changes, time-aligned ----
    {
        auto run = [&] (bool startOff, std::vector<float>& l, std::vector<float>& r)
        {
            Rig rig (fs);
            setParam (rig.proc, ParamIDs::srcRate, 32000.0f);
            setParam (rig.proc, ParamIDs::srcMode, 0.0f);
            setParam (rig.proc, ParamIDs::deltaStage, (float) AudioColorProcessor::deltaSrc);
            if (startOff)
            {
                auto a = slice (l, 0, (size_t) (0.5 * fs)), b = slice (r, 0, (size_t) (0.5 * fs));
                rig.run (a, b);
                setParam (rig.proc, ParamIDs::srcOn, 1.0f);
                auto c = slice (l, (size_t) (0.5 * fs), l.size()), d = slice (r, (size_t) (0.5 * fs), r.size());
                rig.run (c, d);
                std::copy (a.begin(), a.end(), l.begin());
                std::copy (c.begin(), c.end(), l.begin() + (std::ptrdiff_t) a.size());
                std::copy (b.begin(), b.end(), r.begin());
                std::copy (d.begin(), d.end(), r.begin() + (std::ptrdiff_t) b.size());
            }
            else
            {
                setParam (rig.proc, ParamIDs::srcOn, 1.0f);
                rig.run (l, r);
            }
        };
        auto in = tone (fs, 2.0, { { 200.0, 0.3 }, { 1000.0, 0.3 }, { 20000.0, 0.1 } });
        auto l = in, r = in;
        run (false, l, r);
        const int from = (int) fs;
        const int n = (int) l.size() - from;
        const double ref = 20.0 * std::log10 (0.3), ref20k = 20.0 * std::log10 (0.1);
        const double d200 = toneDb (l.data() + from, n, 200.0, fs), d1k = toneDb (l.data() + from, n, 1000.0, fs);
        const double d20k = toneDb (l.data() + from, n, 20000.0, fs);
        check (d200 < ref - 50.0 && d1k < ref - 50.0 && std::abs (d20k - ref20k) < 1.0,
               juce::String::formatted ("SRC delta at 32 kHz: 200 Hz %.1f dB, 1 kHz %.1f dB (kept: should be gone), "
                                        "20 kHz %.1f dB (removed: should be heard, %.1f)", d200 - ref, d1k - ref, d20k, ref20k));

        // switching the converter on while its delta plays: no burst of the music
        auto l2 = in, r2 = in;
        run (true, l2, r2);
        double burst = 0.0, steady = 0.0;
        for (size_t i = (size_t) (0.5 * fs); i < (size_t) (0.65 * fs); ++i)
            burst = juce::jmax (burst, (double) std::abs (l2[i]));
        for (size_t i = (size_t) (1.5 * fs); i < l2.size(); ++i)
            steady = juce::jmax (steady, (double) std::abs (l2[i]));
        check (burst < 1.3 * steady + 1.0e-3,
               juce::String::formatted ("SRC switched on while its delta plays: first 150 ms peak %.3f vs steady %.3f", burst, steady));
    }
}

/** All parameters finite and inside their range (what the host and the audio read). */
bool paramsSane (AudioColorProcessor& p, juce::String* firstBad = nullptr)
{
    for (auto* param : p.getParameters())
    {
        const float v = param->getValue();
        bool ok = std::isfinite (v) && v >= 0.0f && v <= 1.0f;
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (param))
            ok = ok && std::isfinite (p.apvts.getRawParameterValue (ranged->getParameterID())->load());
        if (! ok)
        {
            if (firstBad != nullptr)
                *firstBad = param->getName (40) + " = " + juce::String (v);
            return false;
        }
    }
    return true;
}

/** A little audio through the processor: every output sample finite (and not absurd). */
bool processesSanely (Rig& rig, double seconds = 0.1)
{
    auto l = tone (rig.fs, seconds, { { 110.0, 0.3 }, { 2500.0, 0.1 } }), r = tone (rig.fs, seconds, { { 165.0, 0.3 } });
    rig.run (l, r);
    for (size_t i = 0; i < l.size(); ++i)
        if (! std::isfinite (l[i]) || ! std::isfinite (r[i]) || std::abs (l[i]) > 1.0e4f || std::abs (r[i]) > 1.0e4f)
            return false;
    return true;
}

// Sessions come from disk, other machines and other versions: damaged, cut short, foreign, or with
// values no build ever wrote. Loading one must never crash, and never leave a parameter (or the
// audio) at NaN / infinity.
void damagedStates()
{
    Rig ref (48000.0);
    setParam (ref.proc, ParamIDs::gain, -3.0f);
    setParam (ref.proc, ParamIDs::width (1), 140.0f);
    setParam (ref.proc, ParamIDs::bassCutoff, 90.0f);
    juce::MemoryBlock good;
    ref.proc.getStateInformation (good);

    juce::Random rng (2024);
    int loads = 0;
    bool allOk = true;
    juce::StringArray failures;
    auto tryLoad = [&] (const void* data, int size, const juce::String& what)
    {
        Rig rig (48000.0);
        rig.proc.setStateInformation (data, size);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (1); // the UI part may arrive asynchronously
        juce::String bad;
        const bool paramsOk = paramsSane (rig.proc, &bad);
        const bool audioOk = processesSanely (rig);
        ++loads;
        if (! (paramsOk && audioOk) && failures.size() < 6)
            failures.add (what + " (" + (paramsOk ? juce::String() : bad + ", ") + (audioOk ? "audio finite" : "AUDIO NOT FINITE") + ")");
        allOk = allOk && paramsOk && audioOk;
    };

    tryLoad (nullptr, 0, "no data");
    tryLoad (good.getData(), 0, "zero bytes");
    for (int k = 0; k < 60; ++k)
    {
        juce::MemoryBlock junk ((size_t) rng.nextInt ({ 1, 3000 }));
        rng.fillBitsRandomly (junk.getData(), junk.getSize());
        if (k % 3 == 0 && junk.getSize() >= 8) // looks like the binary-XML header, the rest is junk
        {
            static const char magic[4] = { 'V', 'C', '2', '!' };
            std::memcpy (junk.getData(), magic, 4);
        }
        tryLoad (junk.getData(), (int) junk.getSize(), "random bytes " + juce::String (k));
    }
    for (size_t cut = 1; cut < good.getSize(); cut += juce::jmax ((size_t) 1, good.getSize() / 40))
        tryLoad (good.getData(), (int) cut, "cut to " + juce::String ((int) cut) + " bytes");
    for (int k = 0; k < 40; ++k)
    {
        juce::MemoryBlock flipped (good);
        auto* bytes = static_cast<unsigned char*> (flipped.getData());
        for (int f = 0; f < 4; ++f)
            bytes[(size_t) rng.nextInt ((int) flipped.getSize())] ^= (unsigned char) (1 << rng.nextInt (8));
        tryLoad (flipped.getData(), (int) flipped.getSize(), "bit flips " + juce::String (k));
    }

    // values no build writes: every parameter's value replaced by text that parses to NaN, infinity,
    // a huge number or nothing (a hand-edited or corrupted session)
    if (auto xml = juce::AudioProcessor::getXmlFromBinary (good.getData(), (int) good.getSize()))
    {
        for (const char* weird : { "nan", "inf", "-inf", "1e30", "-1e30", "", "abc" })
        {
            auto copy = std::make_unique<juce::XmlElement> (*xml);
            int replaced = 0;
            for (auto* params : copy->getChildIterator())
                for (auto* e : params->getChildIterator())
                    if (e->hasAttribute ("value"))
                    {
                        e->setAttribute ("value", weird);
                        ++replaced;
                    }
            juce::MemoryBlock mb;
            juce::AudioProcessor::copyXmlToBinary (*copy, mb);
            tryLoad (mb.getData(), (int) mb.getSize(), "every value = \"" + juce::String (weird) + "\" (" + juce::String (replaced) + ")");
        }
    }
    // a session of some other plug-in (another root, other parameter ids)
    {
        juce::XmlElement other ("PLUGIN_STATE");
        auto* p = other.createNewChildElement ("PARAM");
        p->setAttribute ("id", "gain");
        p->setAttribute ("value", 1.0e9);
        juce::MemoryBlock mb;
        juce::AudioProcessor::copyXmlToBinary (other, mb);
        tryLoad (mb.getData(), (int) mb.getSize(), "another plug-in's session");
    }
    check (allOk, "damaged sessions: " + juce::String (loads) + " loads (junk, cut short, bit flips, NaN / inf / huge / empty values, "
                  "a foreign session) - no crash, parameters and audio stay finite" + (allOk ? juce::String() : ": FAILED on " + failures.joinIntoString ("; ")));
}

// Automation from the host can move any parameter to any value at any block boundary, in any
// combination: the output must stay finite whatever the combination (extremes included).
void parameterFuzz()
{
    // a host (or a damaged automation lane) sending NaN to every parameter: each goes back to its
    // default before the audio reads it, instead of turning the output into NaN for good
    {
        Rig rig (48000.0);
        processesSanely (rig);
        for (auto* param : rig.proc.getParameters())
            param->setValueNotifyingHost (std::numeric_limits<float>::quiet_NaN());
        const bool audioOk = processesSanely (rig, 0.3);
        juce::String bad;
        const bool paramsOk = paramsSane (rig.proc, &bad);
        check (audioOk && paramsOk, juce::String ("NaN automation on every parameter: audio finite ") + (audioOk ? "yes" : "NO")
                                        + ", parameters back to sane values " + (paramsOk ? "yes" : "NO (" + bad + ")"));
    }

    bool ok = true;
    juce::String failure;
    int combos = 0;
    for (double fs : { 44100.0, 48000.0, 96000.0 })
    {
        Rig rig (fs, 512);
        juce::Random rng ((juce::int64) fs);
        auto& params = rig.proc.getParameters();
        juce::AudioBuffer<float> buf (2, 512);
        juce::MidiBuffer midi;
        double ph = 0.0;
        const int blocks = (int) (fs * 2.0 / 256.0);
        for (int b = 0; b < blocks && ok; ++b)
        {
            if (b % 4 == 0) // a new random combination (now and then every parameter at an extreme)
            {
                for (auto* param : params)
                {
                    const int pick = rng.nextInt (10);
                    param->setValueNotifyingHost (pick == 0 ? 0.0f : pick == 1 ? 1.0f : rng.nextFloat());
                }
                ++combos;
            }
            const int n = rng.nextInt ({ 1, 513 });
            buf.setSize (2, n, false, false, true);
            for (int i = 0; i < n; ++i)
            {
                ph += 2.0 * juce::MathConstants<double>::pi * 97.0 / fs;
                const float x = (float) (0.4 * std::sin (ph)) + 0.05f * (rng.nextFloat() - 0.5f);
                buf.setSample (0, i, x);
                buf.setSample (1, i, 0.8f * x);
            }
            rig.proc.processBlock (buf, midi);
            for (int ch = 0; ch < 2 && ok; ++ch)
                for (int i = 0; i < n; ++i)
                    if (! std::isfinite (buf.getSample (ch, i)))
                    {
                        ok = false;
                        failure = juce::String::formatted ("non-finite at %.0f Hz, block %d", fs, b);
                        break;
                    }
        }
    }
    check (ok, "random automation of every parameter (" + juce::String (combos) + " combinations, extremes included, random block sizes, "
               "44.1 / 48 / 96 kHz): output always finite" + (ok ? juce::String() : ": " + failure));
}

// Rates a DAW can run at, beyond the usual ones: every filter (crossovers dragged to the top
// included) must stay stable, and the plug-in must stay bit-transparent when nothing is engaged.
void unusualRates()
{
    juce::StringArray bad;
    for (double fs : { 22050.0, 32000.0, 88200.0, 176400.0, 352800.0, 384000.0 })
    {
        Rig rig (fs, 512);
        auto l = tone (fs, 0.3, { { 100.0, 0.3 }, { 3000.0, 0.1 } }), r = l;
        const auto inL = l;
        rig.run (l, r);
        const bool exact = maxDiff (l, inL, 0) == 0.0;
        // everything on, crossovers at the top of their range
        for (int b = 0; b < 5; ++b)
        {
            if (auto* x = rig.proc.apvts.getParameter (ParamIDs::xover (b)))
                x->setValueNotifyingHost (1.0f);
            if (auto* x = rig.proc.apvts.getParameter (ParamIDs::widthXover (b)))
                x->setValueNotifyingHost (1.0f);
        }
        setParam (rig.proc, ParamIDs::numBands, 6.0f);
        setParam (rig.proc, ParamIDs::widthBands, 6.0f);
        setParam (rig.proc, ParamIDs::width (5), 200.0f);
        setParam (rig.proc, ParamIDs::bassCutoff, 300.0f);
        setParam (rig.proc, ParamIDs::bassListen, 1.0f);
        setParam (rig.proc, ParamIDs::phaseRotate, 90.0f);
        setParam (rig.proc, ParamIDs::dcFilter, 1.0f);
        setParam (rig.proc, ParamIDs::srcOn, 1.0f);
        setParam (rig.proc, ParamIDs::srcRate, 192000.0f);
        setParam (rig.proc, ParamIDs::bitsOn, 1.0f);
        const auto runs = [&] (const juce::String& what)
        {
            auto l2 = tone (fs, 0.5, { { 100.0, 0.3 }, { 3000.0, 0.1 } }), r2 = l2;
            rig.run (l2, r2);
            double peak = 0.0;
            bool finite = true;
            for (size_t i = l2.size() / 2; i < l2.size(); ++i)
            {
                finite = finite && std::isfinite (l2[i]) && std::isfinite (r2[i]);
                peak = juce::jmax (peak, (double) std::abs (l2[i]));
            }
            if (! exact || ! finite || peak < 0.01 || peak > 4.0)
                bad.add (juce::String (fs / 1000.0, 2) + " kHz" + what + " (" + (exact ? "" : "not transparent, ") + (finite ? "" : "NaN, ")
                         + juce::String (peak, 3) + " peak)");
        };
        runs ({});
        // the same with PITCH as well, up and down an octave, every algorithm
        setParam (rig.proc, ParamIDs::pitchOn, 1.0f);
        for (int mode = 0; mode < ml::PitchShifter::numModes; ++mode)
        {
            setParam (rig.proc, ParamIDs::pitchMode, (float) mode);
            setParam (rig.proc, ParamIDs::pitch, mode % 2 == 0 ? 12.0f : -12.0f);
            runs (juce::String (" ") + ml::PitchShifter::modeName (mode));
        }
    }
    check (bad.isEmpty(), "22.05 / 32 / 88.2 / 176.4 / 352.8 / 384 kHz: transparent when neutral, stable with every filter on, "
                          "the crossovers at the top and PITCH at +/-12 st" + (bad.isEmpty() ? juce::String() : ": " + bad.joinIntoString ("; ")));
}

void srcSwitching()
{
    constexpr double fs = 48000.0;
    // ---- switching the converter on, or changing its mode while it plays: no gap ----
    // the converter needs its 12 ms delay before it has output; the crossfade used to start at
    // once, so the sound dipped (switching on) or dropped out for ~12 ms (changing the mode)
    auto worstWindow = [fs] (const std::vector<float>& x, double fromSec, double toSec)
    {
        const int w = (int) (0.002 * fs);
        double worst = 1.0e9;
        for (int s = (int) (fromSec * fs); s + w <= (int) (toSec * fs); s += w / 2)
        {
            double e = 0.0;
            for (int i = s; i < s + w; ++i)
                e += (double) x[(size_t) i] * x[(size_t) i];
            worst = juce::jmin (worst, std::sqrt (e / w));
        }
        return worst;
    };
    const double steady = 0.5 / std::sqrt (2.0);
    {
        Rig rig (fs);
        setParam (rig.proc, ParamIDs::srcRate, 32000.0f);
        auto a = tone (fs, 0.5, { { 1000.0, 0.5 } }), b = a;
        rig.run (a, b);
        setParam (rig.proc, ParamIDs::srcOn, 1.0f);
        auto c = tone (fs, 0.5, { { 1000.0, 0.5 } }), d = c;
        rig.run (c, d);
        const double low = worstWindow (c, 0.0, 0.1);
        check (low > 0.8 * steady, juce::String::formatted ("SRC switched on: quietest 2 ms %.3f (steady %.3f)", low, steady));
        setParam (rig.proc, ParamIDs::srcMode, 2.0f); // CLEAN -> STEPPED: a new converter
        auto e = tone (fs, 0.5, { { 1000.0, 0.5 } }), f = e;
        rig.run (e, f);
        const double low2 = worstWindow (e, 0.0, 0.1);
        check (low2 > 0.8 * steady, juce::String::formatted ("SRC mode changed while playing: quietest 2 ms %.3f (steady %.3f)", low2, steady));
    }
}

// ---------------------------------------------------------------------------------------------
// round 5
// ---------------------------------------------------------------------------------------------
juce::File writeTone (const juce::String& name, double hz, double seconds, double fs = 48000.0)
{
    const auto file = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile (name);
    file.deleteFile();
    const auto x = tone (fs, seconds, { { hz, 0.25 } });
    juce::AudioBuffer<float> b (2, (int) x.size());
    for (int ch = 0; ch < 2; ++ch)
        b.copyFrom (ch, 0, x.data(), (int) x.size());
    juce::WavAudioFormat format;
    std::unique_ptr<juce::AudioFormatWriter> writer (format.createWriterFor (new juce::FileOutputStream (file), fs, 2, 24, {}, 0));
    if (writer != nullptr)
        writer->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
    return file;
}

/** Waits for the A/B player to finish loading, then lets the audio thread pick the track up. */
void waitForReference (Rig& rig)
{
    auto& player = rig.proc.getReferencePlayer();
    for (int i = 0; i < 1000 && player.isLoading(); ++i)
        juce::Thread::sleep (10);
    std::vector<float> l (1024, 0.0f), r (1024, 0.0f);
    rig.run (l, r);
}

/** An offline export always contains your master, never the reference song that happened to be
    playing; and what a host is told about the plug-in's tail. */
void offlineExport()
{
    constexpr double fs = 48000.0;
    const auto file = writeTone ("audiocolor_ptest_export.wav", 440.0, 4.0);
    Rig rig (fs);
    const double idleTail = rig.proc.getTailLengthSeconds();
    rig.proc.getReferencePlayer().load (file);
    waitForReference (rig);
    rig.proc.setReferenceMatch (false);
    rig.proc.setListeningToReference (true);

    const auto song = tone (fs, 0.6, { { 1000.0, 0.25 } });
    auto level = [&] (const std::vector<float>& x, double hz) { return toneDb (x.data() + 9600, 19200, hz, fs); };
    auto l = song, r = song;
    rig.run (l, r);
    const bool heardB = level (l, 440.0) > -14.0 && level (l, 1000.0) < -80.0;
    const double playingTail = rig.proc.getTailLengthSeconds();

    rig.proc.setNonRealtime (true); // the host starts an export, B still selected
    rig.proc.prepareToPlay (fs, 512);
    auto el = song, er = song;
    rig.run (el, er);
    const double exportTail = rig.proc.getTailLengthSeconds();
    check (heardB && maxDiff (el, song, 0) == 0.0 && maxDiff (er, song, 0) == 0.0,
           juce::String::formatted ("Export with B selected: the file holds your master, bit for bit (440 Hz %.0f dB, 1 kHz %.0f dB)",
                                    level (el, 440.0), level (el, 1000.0)));

    rig.proc.setNonRealtime (false);
    rig.proc.prepareToPlay (fs, 512);
    auto bl = song, br = song;
    rig.run (bl, br);
    check (level (bl, 440.0) > -14.0, "After the export B plays again");

    // hosts stop calling a plug-in once its input is silent and its tail is over: with no tail the
    // meters froze at their last reading, and B fell silent with the track
    check (idleTail >= 3.0 && idleTail < 10.0, juce::String::formatted ("Tail while playing: %.1f s, so the meters can fall (short-term needs 3 s)", idleTail));
    check (std::isinf (playingTail), "Tail while B plays: infinite - a silent track doesn't stop the reference");
    check (exportTail == 0.0, juce::String::formatted ("Tail in an export: %.1f s - nothing is added to the file", exportTail));
    file.deleteFile();
}

/** Loading a state gives exactly that state: nothing of what the plug-in was doing before stays. */
void stateReplacesEverything()
{
    // ---- a state that doesn't know a control (saved by a version that didn't have it) ----
    {
        AudioColorProcessor fresh, used;
        juce::MemoryBlock mb;
        fresh.getStateInformation (mb);
        auto xml = juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize());
        auto* params = xml->getChildByName ("PARAMS");
        const juce::StringArray unknown { ParamIDs::inputGain, ParamIDs::phaseRotate, ParamIDs::widthSolo (1), ParamIDs::ditherShape,
                                          ParamIDs::pitch, ParamIDs::pitchCents, ParamIDs::pitchOn, ParamIDs::pitchMode };
        for (auto* p = params->getFirstChildElement(); p != nullptr;)
        {
            auto* next = p->getNextElement();
            if (unknown.contains (p->getStringAttribute ("id")))
                params->removeChildElement (p, true);
            p = next;
        }
        juce::MemoryBlock old;
        juce::AudioProcessor::copyXmlToBinary (*xml, old);

        setParam (used, ParamIDs::inputGain, 6.0f);
        setParam (used, ParamIDs::phaseRotate, 90.0f);
        setParam (used, ParamIDs::widthSolo (1), 1.0f);
        setParam (used, ParamIDs::ditherShape, 3.0f);
        setParam (used, ParamIDs::pitch, -3.0f);
        setParam (used, ParamIDs::pitchCents, 12.5f);
        setParam (used, ParamIDs::pitchOn, 1.0f);
        setParam (used, ParamIDs::pitchMode, 0.0f);
        setParam (used, ParamIDs::gain, -5.0f); // (this one is in the state)
        used.setStateInformation (old.getData(), (int) old.getSize());
        juce::StringArray kept;
        for (auto& id : unknown)
            if (auto* p = used.apvts.getParameter (id); std::abs (p->getValue() - p->getDefaultValue()) > 1.0e-6f)
                kept.add (id);
        const float gain = used.apvts.getRawParameterValue (ParamIDs::gain)->load();
        check (kept.isEmpty() && gain == 0.0f, "State without a control (from an earlier version): that control goes to its default"
                                                   + (kept.isEmpty() ? juce::String() : " - kept: " + kept.joinIntoString (", ")));
    }

    // ---- the A/B reference ----
    const auto one = writeTone ("audiocolor_ptest_one.wav", 440.0, 3.0), two = writeTone ("audiocolor_ptest_two.wav", 660.0, 3.0);
    auto stateWith = [] (const juce::String& path)
    {
        AudioColorProcessor p;
        p.uiState.setProperty (ui::abFile, path, nullptr);
        juce::MemoryBlock mb;
        p.getStateInformation (mb);
        return mb;
    };
    auto load = [] (AudioColorProcessor& p, const juce::MemoryBlock& mb) { p.setStateInformation (mb.getData(), (int) mb.getSize()); };
    auto playing = [] (AudioColorProcessor& p)
    {
        const auto t = p.getReferencePlayer().getTrack();
        return t != nullptr ? t->file.getFileName() : juce::String ("nothing");
    };
    {
        Rig rig;
        load (rig.proc, stateWith (one.getFullPathName()));
        load (rig.proc, stateWith (two.getFullPathName())); // right after, while the first is still loading
        waitForReference (rig);
        check (playing (rig.proc) == two.getFileName(), "Two states in quick succession: the second one's reference is loaded (" + playing (rig.proc) + ")");
        load (rig.proc, stateWith ({}));
        waitForReference (rig);
        check (playing (rig.proc) == "nothing" && ! rig.proc.getReferencePlayer().hasTrack(),
               "A state without a reference empties the A/B player (" + playing (rig.proc) + ")");
    }
    {
        Rig rig;
        load (rig.proc, stateWith (one.getFullPathName()));
        waitForReference (rig);
        const auto gone = one.getSiblingFile ("a song that is not on this computer.wav");
        load (rig.proc, stateWith (gone.getFullPathName()));
        waitForReference (rig);
        juce::MemoryBlock again;
        rig.proc.getStateInformation (again);
        const auto xml = juce::AudioProcessor::getXmlFromBinary (again.getData(), (int) again.getSize());
        const auto saved = juce::ValueTree::fromXml (*xml).getChildWithName ("UI").getProperty (ui::abFile).toString();
        const auto status = rig.proc.getReferencePlayer().getStatus();
        check (playing (rig.proc) == "nothing" && saved == gone.getFullPathName() && status.contains (gone.getFileName()),
               "A reference that isn't on this computer: said so (" + status + "), and still in the session");
    }
    one.deleteFile();
    two.deleteFile();
}

/** PITCH: what the host is told, what a session keeps, the host's bypass, and the reference in step. */
void pitch()
{
    constexpr double fs = 48000.0;
    const auto delay = (size_t) ml::PitchShifter::latencyFor (fs);
    juce::Random random (4);
    std::vector<float> songL ((size_t) (fs * 1.0)), songR (songL.size());
    for (auto* v : { &songL, &songR })
        for (auto& x : *v)
            x = 0.5f * (random.nextFloat() - 0.5f);
    auto delayed = [delay] (const std::vector<float>& out, const std::vector<float>& in, size_t from)
    {
        for (size_t i = from; i + delay < out.size(); ++i)
            if (out[i + delay] != in[i])
                return false;
        return true;
    };

    // ---- the latency the host is told ----
    {
        Rig rig (fs);
        const int off = rig.proc.getLatencySamples();
        setParam (rig.proc, ParamIDs::pitch, 3.0f); // (automation of the knob alone doesn't switch it on)
        settle();
        const int knob = rig.proc.getLatencySamples();
        setParam (rig.proc, ParamIDs::pitchOn, 1.0f);
        settle();
        const int on = rig.proc.getLatencySamples();
        rig.proc.setPlayConfigDetails (2, 2, 96000.0, 512);
        rig.proc.prepareToPlay (96000.0, 512);
        const int on96 = rig.proc.getLatencySamples();
        setParam (rig.proc, ParamIDs::pitchOn, 0.0f);
        settle();
        const int offAgain = rig.proc.getLatencySamples();
        check (off == 0 && knob == 0 && on == 5760 && on96 == 11520 && offAgain == 0,
               juce::String::formatted ("PITCH latency for the host: off %d, knob moved %d, on %d, on at 96 kHz %d, off again %d samples", off, knob, on, on96, offAgain));
        check (! rig.proc.apvts.getParameter (ParamIDs::pitchOn)->isAutomatable() && rig.proc.apvts.getParameter (ParamIDs::pitch)->isAutomatable(),
               "PITCH: the knob can be automated, its switch (which changes the latency) can't");
    }

    // ---- a session: on from the first sample, with the latency known before the host asks ----
    {
        juce::MemoryBlock state;
        {
            AudioColorProcessor p;
            setParam (p, ParamIDs::pitch, -4.0f);
            setParam (p, ParamIDs::pitchCents, 25.0f);
            setParam (p, ParamIDs::pitchOn, 1.0f);
            setParam (p, ParamIDs::pitchMode, (float) ml::PitchShifter::beats);
            p.getStateInformation (state);
        }
        AudioColorProcessor p;
        p.setStateInformation (state.getData(), (int) state.getSize());
        p.setPlayConfigDetails (2, 2, fs, 512);
        p.prepareToPlay (fs, 512);
        const int latency = p.getLatencySamples();
        const auto raw = [&p] (const juce::String& id) { return p.apvts.getRawParameterValue (id)->load(); };
        check (raw (ParamIDs::pitch) == -4.0f && raw (ParamIDs::pitchCents) == 25.0f && raw (ParamIDs::pitchOn) > 0.5f
                   && (int) raw (ParamIDs::pitchMode) == ml::PitchShifter::beats && latency == 5760,
               juce::String::formatted ("PITCH in a session: %.0f st %+.0f ct, on, algorithm %d, latency %d right after loading", (double) raw (ParamIDs::pitch), (double) raw (ParamIDs::pitchCents),
                                        (int) raw (ParamIDs::pitchMode), latency));
        auto l = tone (fs, 0.6, { { 500.0, 0.25 } }), r = l;
        juce::AudioBuffer<float> buf (2, 512);
        juce::MidiBuffer midi;
        for (size_t pos = 0; pos + 512 <= l.size(); pos += 512)
        {
            buf.copyFrom (0, 0, l.data() + pos, 512);
            buf.copyFrom (1, 0, r.data() + pos, 512);
            p.processBlock (buf, midi);
            std::memcpy (l.data() + pos, buf.getReadPointer (0), 512 * sizeof (float));
        }
        // a preset or a session loaded while it runs: the host may ask at once, before any message is delivered
        AudioColorProcessor running;
        running.setPlayConfigDetails (2, 2, fs, 512);
        running.prepareToPlay (fs, 512);
        const int before = running.getLatencySamples();
        running.setStateInformation (state.getData(), (int) state.getSize());
        const int after = running.getLatencySamples();
        juce::MemoryBlock plain;
        AudioColorProcessor().getStateInformation (plain);
        running.setStateInformation (plain.getData(), (int) plain.getSize());
        const int back = running.getLatencySamples();
        check (before == 0 && after == 5760 && back == 0,
               juce::String::formatted ("... loaded into a running plug-in, the latency is right at once: %d, %d with PITCH, %d without", before, after, back));
        const double wanted = 500.0 * std::pow (2.0, -3.75 / 12.0); // semitones and cents together
        const double first = toneDb (l.data() + delay + 1200, 4800, wanted, fs), dry = toneDb (l.data() + delay + 1200, 4800, 500.0, fs);
        check (first > -12.6 && dry < -45.0, juce::String::formatted ("... and the first notes are already shifted (%.1f dB at the new pitch, %.0f dB at the old one)", first, dry));
    }

    // ---- the host's bypass, and the transport's reset ----
    {
        Rig rig (fs);
        setParam (rig.proc, ParamIDs::pitch, 5.0f);
        setParam (rig.proc, ParamIDs::gain, 6.0f);
        auto bypassed = [&rig] (std::vector<float> l, std::vector<float> r)
        {
            juce::AudioBuffer<float> buf (2, 480);
            juce::MidiBuffer midi;
            for (size_t pos = 0; pos + 480 <= l.size(); pos += 480)
            {
                buf.copyFrom (0, 0, l.data() + pos, 480);
                buf.copyFrom (1, 0, r.data() + pos, 480);
                rig.proc.processBlockBypassed (buf, midi);
                std::memcpy (l.data() + pos, buf.getReadPointer (0), 480 * sizeof (float));
                std::memcpy (r.data() + pos, buf.getReadPointer (1), 480 * sizeof (float));
            }
            return std::make_pair (l, r);
        };
        const auto off = bypassed (songL, songR);
        const bool offSame = off.first == songL && off.second == songR;
        setParam (rig.proc, ParamIDs::pitchOn, 1.0f);
        settle();
        rig.proc.prepareToPlay (fs, 512);
        const auto on = bypassed (songL, songR);
        check (offSame && delayed (on.first, songL, 0) && delayed (on.second, songR, 0),
               "Host bypass: the input, bit for bit - and 120 ms later while PITCH is on, as the host was told");

        auto l = songL, r = songR;
        rig.run (l, r); // the end of it is still in the delay
        rig.proc.reset();
        std::vector<float> zero (12000, 0.0f), zeroR = zero;
        rig.run (zero, zeroR);
        float loudest = 0.0f;
        for (auto v : zero)
            loudest = juce::jmax (loudest, std::abs (v));
        check (loudest < 1.0e-6f, juce::String::formatted ("After a stop the last 120 ms are forgotten, not played at the next start (loudest %.1e)", (double) loudest));
    }

    // ---- NaN, infinity and absurd values from upstream: gone from every algorithm a moment later, also
    //      when they came in while the host bypassed the plug-in (its delay keeps listening then) ----
    for (const bool bypassed : { false, true })
    {
        juce::StringArray stuck;
        for (int mode = 0; mode < ml::PitchShifter::numModes; ++mode)
        {
            Rig rig (fs);
            setParam (rig.proc, ParamIDs::pitch, 3.0f);
            setParam (rig.proc, ParamIDs::pitchMode, (float) mode);
            setParam (rig.proc, ParamIDs::pitchOn, 1.0f);
            settle();
            rig.proc.prepareToPlay (fs, 512);
            auto l = tone (fs, 0.3, { { 220.0, 0.2 }, { 440.0, 0.1 } }), r = l;
            rig.run (l, r);
            juce::AudioBuffer<float> junk (2, 512);
            juce::MidiBuffer midi;
            for (int i = 0; i < 512; ++i)
            {
                const float values[] = { std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(), 1.0e30f, -1.0e30f, 0.1f };
                junk.setSample (0, i, values[i % 5]);
                junk.setSample (1, i, values[(i + 2) % 5]);
            }
            if (bypassed)
                rig.proc.processBlockBypassed (junk, midi);
            else
                rig.proc.processBlock (junk, midi);
            l = tone (fs, 1.2, { { 220.0, 0.2 }, { 440.0, 0.1 } });
            r = l;
            rig.run (l, r);
            float loudest = 0.0f;
            bool finite = true;
            for (size_t i = l.size() * 3 / 4; i < l.size(); ++i)
            {
                finite = finite && std::isfinite (l[i]) && std::isfinite (r[i]);
                loudest = juce::jmax (loudest, std::abs (l[i]), std::abs (r[i]));
            }
            if (! finite || loudest > 0.6f || loudest < 0.1f)
                stuck.add (juce::String (ml::PitchShifter::modeName (mode)) + (finite ? " (" + juce::String (loudest, 3) + ")" : juce::String (" (NaN)")));
        }
        check (stuck.isEmpty(), juce::String ("PITCH, a block of NaN, infinity and 1e30") + (bypassed ? " while the host bypasses the plug-in" : "")
                                    + ": good audio again within a second with every algorithm" + (stuck.isEmpty() ? juce::String() : "; NOT with " + stuck.joinIntoString (", ")));
    }

    // ---- A/B in SYNC: the reference plays the moment that is heard, not the one that comes in ----
    {
        const auto file = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("audiocolor_ptest_sync.wav");
        file.deleteFile();
        {
            juce::AudioBuffer<float> b (2, (int) songL.size());
            b.copyFrom (0, 0, songL.data(), (int) songL.size());
            b.copyFrom (1, 0, songR.data(), (int) songR.size());
            juce::WavAudioFormat fmt;
            std::unique_ptr<juce::AudioFormatWriter> w (fmt.createWriterFor (new juce::FileOutputStream (file), fs, 2, 24, {}, 0));
            w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
        }
        struct Clock : juce::AudioPlayHead
        {
            juce::Optional<PositionInfo> getPosition() const override
            {
                PositionInfo p;
                p.setIsPlaying (true);
                p.setTimeInSamples (now);
                return p;
            }
            juce::int64 now = 0;
        } clock;
        Rig rig (fs, 480);
        rig.proc.getReferencePlayer().load (file);
        waitForReference (rig);
        rig.proc.getReferencePlayer().setMode (coach::ReferencePlayer::modeSync);
        rig.proc.setReferenceMatch (false);
        rig.proc.setPlayHead (&clock);
        setParam (rig.proc, ParamIDs::pitchOn, 1.0f); // at 0 st: the delay alone
        settle();
        rig.proc.prepareToPlay (fs, 480);
        rig.proc.setListeningToReference (true);
        juce::AudioBuffer<float> buf (2, 480);
        juce::MidiBuffer midi;
        double worst = 0.0;
        for (size_t pos = 0; pos + 480 <= songL.size(); pos += 480)
        {
            clock.now = (juce::int64) pos;
            buf.copyFrom (0, 0, songL.data() + pos, 480);
            buf.copyFrom (1, 0, songR.data() + pos, 480);
            rig.proc.processBlock (buf, midi);
            if (pos >= 24000) // B has faded in: the same song at the same place as A would be
                for (int i = 0; i < 480; ++i)
                    worst = juce::jmax (worst, (double) std::abs (buf.getSample (0, i) - songL[pos + (size_t) i - delay]));
        }
        rig.proc.setPlayHead (nullptr);
        check (worst < 1.0e-3, juce::String::formatted ("A/B SYNC with PITCH on: the reference is in step with the delayed mix (largest difference %.1e)", worst));
        file.deleteFile();
    }
}

} // namespace

int run()
{
    std::printf ("---- processor tests ----\n");
    listenModes();
    bitDepth();
    ditherOffByDefault();
    sampleRate();
    widthSoloMute();
    robustness();
    srcSwitching();
    messageLoopWorks();
    gainSteps();
    gainLink();
    gainLinkThreads();
    stateOffMessageThread();
    allOnCancels();
    damagedStates();
    parameterFuzz();
    unusualRates();
    offlineExport();
    stateReplacesEverything();
    pitch();
    std::printf ("processor tests: %d passed, %d failed\n", passes, fails);
    return fails;
}
} // namespace ptests
