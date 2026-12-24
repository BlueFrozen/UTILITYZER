// Loads the built UTILITYZER.vst3 through JUCE's VST3 hosting code (like a DAW would) and
// checks: zero latency, bit-transparency when nothing is engaged, every feature at several
// sample rates and odd block sizes, state round-trip, and the editor running while a
// separate thread streams audio (real concurrency between audio and GUI threads).
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <atomic>
#include <cstdio>
#include <thread>

#if JUCE_WINDOWS
 #include <windows.h>
#endif

static int failures = 0, passes = 0;

/** Wine (used to run the Windows build on Linux) has no working DXGI without a GPU, and JUCE's
    Windows window code needs it: editors are skipped there (real Windows runs them in CI). */
static bool runningUnderWine()
{
   #if JUCE_WINDOWS
    if (auto ntdll = GetModuleHandleA ("ntdll.dll"))
        return GetProcAddress (ntdll, "wine_get_version") != nullptr;
   #endif
    return false;
}

static void check (bool ok, const juce::String& what)
{
    std::printf ("%s  %s\n", ok ? "PASS" : "FAIL", what.toRawUTF8());
    ok ? ++passes : ++failures;
}

static juce::AudioProcessorParameter* findParam (juce::AudioPluginInstance& p, const juce::String& name)
{
    for (auto* param : p.getParameters())
        if (param->getName (100) == name)
            return param;
    std::printf ("  (parameter '%s' not found)\n", name.toRawUTF8());
    return nullptr;
}

static void setParam (juce::AudioPluginInstance& p, const juce::String& name, float normalised)
{
    if (auto* param = findParam (p, name))
        param->setValueNotifyingHost (normalised);
}

struct Signal
{
    juce::Random rng { 7 };
    double phase = 0.0;
    void fill (juce::AudioBuffer<float>& b, double fs)
    {
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            phase += 2.0 * juce::MathConstants<double>::pi * 55.0 / fs;
            const float s = (float) (0.4 * std::sin (phase));
            b.setSample (0, i, s + 0.1f * (rng.nextFloat() - 0.5f));
            b.setSample (1, i, s + 0.1f * (rng.nextFloat() - 0.5f));
        }
    }
};

/** Runs blocks of the given sizes; returns {bit-exact vs input, all finite}. */
static std::pair<bool, bool> run (juce::AudioPluginInstance& p, double fs, std::initializer_list<int> sizes, int repeats,
                                  bool reportMismatch = true)
{
    Signal sig;
    juce::MidiBuffer midi;
    bool exact = true, finite = true;
    for (int r = 0; r < repeats; ++r)
        for (int n : sizes)
        {
            juce::AudioBuffer<float> buf (2, n), ref (2, n);
            sig.fill (buf, fs);
            ref.makeCopyOf (buf);
            p.processBlock (buf, midi);
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < n; ++i)
                {
                    const float v = buf.getSample (ch, i);
                    finite = finite && std::isfinite (v) && std::abs (v) < 8.0f;
                    if (reportMismatch && exact && v != ref.getSample (ch, i))
                        std::printf ("      first mismatch: repeat %d, block %d, ch %d, sample %d: %.9g vs %.9g\n",
                                     r, n, ch, i, (double) v, (double) ref.getSample (ch, i));
                    exact = exact && v == ref.getSample (ch, i);
                }
        }
    return { exact, finite };
}

int main (int argc, char** argv)
{
    if (argc < 2)
    {
        std::printf ("usage: AudioColorHostTest <path to UTILITYZER.vst3>\n");
        return 2;
    }

    juce::ScopedJuceInitialiser_GUI init;
    juce::VST3PluginFormat format;
    juce::OwnedArray<juce::PluginDescription> types;
    format.findAllTypesForFile (types, juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]).getFullPathName());
    check (types.size() == 1, "VST3 bundle scanned (" + juce::String (types.size()) + " plugin found)");
    if (types.isEmpty())
        return 1;
    std::printf ("      %s by %s, category '%s'\n", types[0]->name.toRawUTF8(), types[0]->manufacturerName.toRawUTF8(),
                 types[0]->category.toRawUTF8());

    juce::String error;
    auto plugin = format.createInstanceFromDescription (*types[0], 48000.0, 512, error);
    check (plugin != nullptr, "Instance created " + error);
    if (plugin == nullptr)
        return 1;

    check (plugin->getLatencySamples() == 0, "Reports zero latency");
    check (plugin->getParameters().size() >= 26, "Parameters exposed: " + juce::String (plugin->getParameters().size()));

    // what the DAW sees when the plug-in opens: nothing that changes the sound is on
    {
        juce::StringArray on;
        for (auto* p : plugin->getParameters())
            for (auto* name : { "SRC Preview", "Bit Depth Preview", "Dither", "Bass Listen", "Unity Gain", "DC Filter", "Invert Left", "Invert Right", "Pitch On" })
                if (p->getName (64) == name && p->getValue() > 0.5f)
                    on.add (name);
        check (on.isEmpty(), "Opens with everything off, dither too" + (on.isEmpty() ? juce::String() : ": on are " + on.joinIntoString (", ")));
    }

    auto layout = plugin->getBusesLayout();
    layout.inputBuses.getReference (0) = juce::AudioChannelSet::stereo();
    layout.outputBuses.getReference (0) = juce::AudioChannelSet::stereo();
    check (plugin->setBusesLayout (layout), "Stereo in/out accepted");

    for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        const juce::String at = " @ " + juce::String (fs / 1000.0, 1) + " kHz";
        plugin->setRateAndBufferSizeDetails (fs, 512);
        plugin->prepareToPlay (fs, 512);

        // (block sizes stay within the announced maximum, as the VST3 contract requires)
        auto [exact, finite] = run (*plugin, fs, { 1, 7, 64, 512, 333, 128 }, 20);
        check (exact && finite, "Bit-transparent with nothing engaged (1/7/64/333/512-sample blocks)" + at);

        struct Feature { const char* param; float value; const char* label; };
        const Feature features[] = {
            { "Listen", 0.25f, "Listen = Left" }, { "Listen", 0.5f, "Listen = Right" }, { "Listen", 0.75f, "Listen = Mid" },
            { "Listen", 1.0f, "Listen = Side" },
            { "Band 2 Solo", 1.0f, "Band 2 solo" }, { "Band 3 Mute", 1.0f, "Band 3 mute" },
            { "Bass Listen", 1.0f, "Bass listen" }, { "Bass Slope", 1.0f, "Brickwall slope" },
            { "SRC Preview", 1.0f, "SRC preview 44.1k" }, { "SRC Rate", 0.738760f, "SRC 8 kHz" }, { "SRC Rate", 0.567827f, "SRC 1 kHz (low-rate path)" },
            { "SRC Rate", 0.0f, "SRC 1 Hz" }, { "SRC Converter", 0.5f, "SRC raw at 1 Hz" }, { "SRC Rate", 0.847410f, "SRC raw 30 kHz" },
            { "SRC Converter", 1.0f, "SRC stepped 30 kHz" }, { "SRC Rate", 0.738760f, "SRC stepped 8 kHz" },
            { "SRC Rate", 0.567827f, "SRC stepped 1 kHz (low-rate path)" }, { "SRC Rate", 0.0f, "SRC stepped 1 Hz" },
            { "SRC Rate", 1.0f, "SRC 192 kHz" },
            { "Bit Depth Preview", 1.0f, "Bit depth 16" }, { "Bit Depth", 0.6f, "Bit depth 8" }, { "Bit Depth", 0.0f, "Bit depth 1" },
            { "Bit Depth", 0.808898f, "Bit depth 16.5" }, { "Dither", 0.0f, "Dither off" },
            { "Dither", 1.0f, "Dither on" }, { "Dither Shape", 1.0f, "Dither Weighted 9-tap" },
            { "Dither Shape", 5.0f / 6.0f, "Dither Weighted" }, { "Dither Shape", 4.0f / 6.0f, "Dither Optimized" },
            { "Delta", 1.0f, "Delta: bit depth" }, { "Delta Gain", 0.5f, "Delta gain +48 dB" }, { "Delta Gain", 1.0f, "Delta gain +96 dB" },
            { "Delta", 6.0f / 7.0f, "Delta: sample rate" },
            { "Gain", 0.75f, "Gain +12 dB" }, { "Invert Left", 1.0f, "Polarity flip L" }, { "Phase Rotation", 0.25f, "Phase 90 deg" },
            { "Phase Target", 0.5f, "Phase on L only" }, { "Phase Rotation", 1.0f, "Phase 360 deg" }, { "Phase Rotation", 0.5f, "Phase 180 deg" },
            { "Width Band 1", 0.0f, "Width band 1 mono" }, { "Width Band 4", 1.0f, "Width band 4 200 %" },
            { "Width Bands", 1.0f, "6 width bands" }, { "Width Crossover 1", 0.9f, "Width crossover dragged" },
            { "Width Band 2 Solo", 1.0f, "Width band 2 solo" }, { "Width Band 5 Mute", 1.0f, "Width band 5 mute (with a solo)" },
            { "Width Band 2 Solo", 0.0f, "Width band 2 solo off" }, { "Width Band 1 Mute", 1.0f, "Width bands 1 + 5 muted" },
            { "DC Filter", 1.0f, "DC filter" }, { "DC Offset", 0.9f, "DC offset +" }, { "DC Offset", 0.0f, "DC offset -25 %" },
            { "Unity Gain", 1.0f, "Unity gain (loudness match)" },
            { "Input Gain", 0.75f, "Input gain +12 dB, undone by unity gain" }, { "Input Gain", 0.25f, "Input gain -12 dB" },
            { "Phase Rotation", 0.97f, "Phase across the top: 349 deg" }, { "Phase Rotation", 0.03f, "... to 11 deg" },
            { "Delta", 1.0f / 7.0f, "Delta: DC" }, { "Delta", 2.0f / 7.0f, "Delta: polarity" }, { "Delta", 3.0f / 7.0f, "Delta: phase" },
            { "Delta", 4.0f / 7.0f, "Delta: width" }, { "Delta", 5.0f / 7.0f, "Delta: gain" },
            { "Utility Bypass", 1.0f, "Utility bypassed" }, { "Utility Bypass", 0.0f, "Utility back on" },
            { "Pitch On", 1.0f, "Pitch on at 0" }, { "Pitch", 0.625f, "Pitch +3" }, { "Pitch Cents", 0.6f, "... and +20 cents" }, { "Pitch Algorithm", 0.0f, "Vocal" }, { "Pitch Algorithm", 0.2f, "Melody" },
            { "Pitch", 0.0f, "Pitch -12" }, { "Pitch Algorithm", 0.6f, "Classic" }, { "Pitch Algorithm", 0.8f, "Beats" }, { "Pitch", 1.0f, "Pitch +12" }, { "Pitch Cents", 1.0f, "... and +100 cents" },
            { "Pitch Algorithm", 1.0f, "Sampler" }, { "Unity Gain", 0.0f, "Pitch without unity gain" }, { "Pitch Algorithm", 0.4f, "Modern" },
        };
        bool allFinite = true;
        for (auto& f : features)
        {
            setParam (*plugin, f.param, f.value);
            auto [ex, fin] = run (*plugin, fs, { 128, 512, 77 }, 30, false);
            juce::ignoreUnused (ex);
            if (! fin) std::printf ("  non-finite with %s%s\n", f.label, at.toRawUTF8());
            allFinite = allFinite && fin;
        }
        check (allFinite, "All " + juce::String ((int) std::size (features)) + " feature states produce sane output" + at);

        // switch everything back off: after the fades the output must be bit-exact again
        for (auto* name : { "Listen", "Band 2 Solo", "Band 3 Mute", "Bass Listen", "SRC Preview", "Bit Depth Preview",
                            "Invert Left", "Phase Rotation", "Phase Target", "DC Filter", "Unity Gain", "Delta", "Delta Gain",
                            "Dither Shape", "Width Band 1 Mute", "Width Band 5 Mute", "Pitch On" })
            setParam (*plugin, name, 0.0f);
        setParam (*plugin, "Pitch", 0.5f);
        setParam (*plugin, "Pitch Cents", 0.5f);
        setParam (*plugin, "DC Offset", 0.5f);
        setParam (*plugin, "Gain", 0.5f);
        setParam (*plugin, "Input Gain", 0.5f);
        setParam (*plugin, "Width Band 1", 0.5f);
        setParam (*plugin, "Width Band 4", 0.5f);
        setParam (*plugin, "Width Bands", 0.6f);
        run (*plugin, fs, { 512 }, (int) (fs / 512 * 0.5) + 2, false); // let the fades finish (unity gain: 250 ms)
        auto [exactAgain, finiteAgain] = run (*plugin, fs, { 512, 3 }, 10);
        check (exactAgain && finiteAgain, "Bit-transparent again after switching everything off" + at);

        // restore defaults for the next rate
        setParam (*plugin, "Bass Slope", 3.0f / 8.0f);
        setParam (*plugin, "SRC Rate", 0.879079f); // 44.1 kHz on the log scale
        setParam (*plugin, "SRC Converter", 0.0f);
        setParam (*plugin, "Bit Depth", 0.8f); // 16 bits on the log scale
        setParam (*plugin, "Dither", 0.0f);
        plugin->releaseResources();
    }

    // ---- pitch: the latency a DAW is told, and what it then hears ----
    {
        auto messages = [] { juce::MessageManager::getInstance()->runDispatchLoopUntil (150); };
        messages(); // (what the tests above have left)
        plugin->setRateAndBufferSizeDetails (48000.0, 512);
        plugin->prepareToPlay (48000.0, 512);
        const int off = plugin->getLatencySamples();
        setParam (*plugin, "Pitch", 0.625f); // +3 semitones, but not switched on
        messages();
        const int knobOnly = plugin->getLatencySamples();
        auto [stillExact, stillFinite] = run (*plugin, 48000.0, { 512, 100 }, 20, false);
        setParam (*plugin, "Pitch On", 1.0f);
        messages();
        const int on = plugin->getLatencySamples();
        check (off == 0 && knobOnly == 0 && stillExact && stillFinite && on == 5760,
               juce::String::formatted ("Pitch: latency %d samples while off, %d on (120 ms), and off means untouched", knobOnly, on));

        // a 440 Hz tone with the host's compensation applied
        plugin->prepareToPlay (48000.0, 512);
        juce::MidiBuffer midi;
        std::vector<float> in (48000), out;
        for (size_t i = 0; i < in.size(); ++i)
            in[i] = 0.25f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 440.0 * (double) i / 48000.0);
        auto feed = [&]
        {
            out.assign (in.size(), 0.0f);
            for (size_t pos = 0; pos + 512 <= in.size(); pos += 512)
            {
                juce::AudioBuffer<float> buf (2, 512);
                buf.copyFrom (0, 0, in.data() + pos, 512);
                buf.copyFrom (1, 0, in.data() + pos, 512);
                plugin->processBlock (buf, midi);
                std::copy_n (buf.getReadPointer (0), 512, out.begin() + (std::ptrdiff_t) pos);
            }
        };
        auto level = [&out] (double hz)
        {
            double re = 0.0, im = 0.0;
            for (size_t i = 12000; i < 36000; ++i)
            {
                const double w = 0.5 - 0.5 * std::cos (2.0 * juce::MathConstants<double>::pi * (double) (i - 12000) / 24000.0);
                re += w * out[i] * std::cos (2.0 * juce::MathConstants<double>::pi * hz * (double) i / 48000.0);
                im += w * out[i] * std::sin (2.0 * juce::MathConstants<double>::pi * hz * (double) i / 48000.0);
            }
            return 20.0 * std::log10 (std::sqrt (re * re + im * im) / 6000.0 / 0.25 + 1.0e-9);
        };
        feed();
        const double wanted = level (440.0 * std::pow (2.0, 0.25)), left = level (440.0);
        check (std::abs (wanted) < 0.3 && left < -50.0, juce::String::formatted ("Pitch +3 through the VST3: 440 Hz comes out as 523 Hz (%.2f dB, %.0f dB left at 440)", wanted, left));

        setParam (*plugin, "Pitch", 0.5f);
        plugin->prepareToPlay (48000.0, 512);
        feed();
        bool same = true;
        for (size_t i = 2400; i + 5760 + 512 < in.size(); ++i) // (first the crossfade back to 0)
            same = same && out[i + 5760] == in[i];
        check (same, "Pitch on at 0: the input 5760 samples later, bit for bit");

        setParam (*plugin, "Pitch On", 0.0f);
        messages();
        plugin->prepareToPlay (48000.0, 512);
        run (*plugin, 48000.0, { 512 }, 10, false); // the crossfade
        auto [exact, finite] = run (*plugin, 48000.0, { 512, 33 }, 20);
        check (plugin->getLatencySamples() == 0 && exact && finite, "Pitch off again: no latency, bit-transparent");
        plugin->releaseResources();
    }

    // ---- state round trip ----
    {
        setParam (*plugin, "Bands", 0.6f);
        setParam (*plugin, "Bass Cutoff", 0.3f);
        setParam (*plugin, "Listen", 0.75f);
        juce::MemoryBlock state;
        plugin->getStateInformation (state);
        auto second = format.createInstanceFromDescription (*types[0], 48000.0, 512, error);
        second->setStateInformation (state.getData(), (int) state.getSize());
        bool same = true;
        for (int i = 0; i < plugin->getParameters().size(); ++i)
            same = same && std::abs (plugin->getParameters()[i]->getValue() - second->getParameters()[i]->getValue()) < 1.0e-5f;
        check (same && state.getSize() > 100, "State save/restore round trip (" + juce::String ((int) state.getSize()) + " bytes)");
        setParam (*plugin, "Listen", 0.0f);
    }

    // ---- mono in / out (a mono track): nothing engaged = bit-exact, every feature sane ----
    {
        auto mono = plugin->getBusesLayout();
        mono.inputBuses.getReference (0) = juce::AudioChannelSet::mono();
        mono.outputBuses.getReference (0) = juce::AudioChannelSet::mono();
        plugin->releaseResources();
        const bool accepted = plugin->setBusesLayout (mono);
        plugin->setRateAndBufferSizeDetails (48000.0, 512);
        plugin->prepareToPlay (48000.0, 512);
        juce::MidiBuffer midi;
        juce::Random rng (3);
        auto block = [&] (int n, bool& exact, bool& finite)
        {
            juce::AudioBuffer<float> buf (1, n), ref (1, n);
            for (int i = 0; i < n; ++i)
                buf.setSample (0, i, 0.3f * std::sin (0.01f * (float) i) + 0.05f * (rng.nextFloat() - 0.5f));
            ref.makeCopyOf (buf);
            plugin->processBlock (buf, midi);
            for (int i = 0; i < n; ++i)
            {
                finite = finite && std::isfinite (buf.getSample (0, i)) && std::abs (buf.getSample (0, i)) < 8.0f;
                exact = exact && buf.getSample (0, i) == ref.getSample (0, i);
            }
        };
        bool exact = true, finite = true;
        for (int k = 0; k < 20; ++k)
            block (k % 2 == 0 ? 512 : 77, exact, finite);
        bool featuresFinite = true;
        for (auto [name, value] : { std::pair<const char*, float> { "Listen", 1.0f }, { "Bass Listen", 1.0f }, { "Phase Rotation", 0.25f },
                                    { "Width Band 1", 0.0f }, { "DC Filter", 1.0f }, { "Unity Gain", 1.0f }, { "Input Gain", 0.75f },
                                    { "SRC Preview", 1.0f }, { "Bit Depth Preview", 1.0f }, { "Delta", 3.0f / 7.0f }, { "Delta", 6.0f / 7.0f },
                                    { "Delta", 1.0f } })
        {
            setParam (*plugin, name, value);
            bool ex = true;
            for (int k = 0; k < 30; ++k)
                block (k % 3 == 0 ? 512 : 128, ex, featuresFinite);
        }
        for (auto* name : { "Listen", "Bass Listen", "Phase Rotation", "DC Filter", "Unity Gain", "SRC Preview", "Bit Depth Preview", "Delta" })
            setParam (*plugin, name, 0.0f);
        setParam (*plugin, "Width Band 1", 0.5f);
        setParam (*plugin, "Input Gain", 0.5f);
        setParam (*plugin, "Gain", 0.5f); // with UNITY on, the input move above counter-moved the output
        check (accepted && exact && finite && featuresFinite,
               juce::String ("Mono in/out: ") + (accepted ? "accepted" : "REFUSED") + ", bit-exact when neutral " + (exact ? "yes" : "NO")
                   + ", every feature sane " + (featuresFinite ? "yes" : "NO"));
        auto stereo = plugin->getBusesLayout();
        stereo.inputBuses.getReference (0) = juce::AudioChannelSet::stereo();
        stereo.outputBuses.getReference (0) = juce::AudioChannelSet::stereo();
        plugin->releaseResources();
        plugin->setBusesLayout (stereo);
    }

    // ---- what DAWs and plug-in validators also do ----
    {
        juce::MidiBuffer midi;
        plugin->setRateAndBufferSizeDetails (48000.0, 512);
        plugin->prepareToPlay (48000.0, 512);

        // every parameter's text, typed back in, gives the same text (hosts let you type values)
        int textCases = 0;
        juce::StringArray badText;
        for (auto* param : plugin->getParameters())
            for (float v : { 0.0f, 0.13f, 0.5f, 0.87f, 1.0f })
            {
                const auto text = param->getText (v, 64);
                const auto again = param->getText (param->getValueForText (text), 64);
                ++textCases;
                if (again != text && badText.size() < 8)
                    badText.add (param->getName (40) + ": '" + text + "' -> '" + again + "'");
            }
        check (badText.isEmpty(), "Every parameter's displayed value, typed back in, gives the same value (" + juce::String (textCases)
                                      + " cases)" + (badText.isEmpty() ? juce::String() : ": " + badText.joinIntoString ("; ")));

        // host bypass: the output is exactly the input, whatever is engaged (with PITCH on: later, see above)
        if (auto* bypass = plugin->getBypassParameter())
        {
            setParam (*plugin, "Gain", 0.75f);
            setParam (*plugin, "Listen", 0.75f);
            setParam (*plugin, "Phase Rotation", 0.25f);
            run (*plugin, 48000.0, { 512 }, 20, false);
            bypass->setValueNotifyingHost (1.0f);
            run (*plugin, 48000.0, { 512 }, 2, false);
            auto [same, fin] = run (*plugin, 48000.0, { 512, 100, 7 }, 10, false);
            bypass->setValueNotifyingHost (0.0f);
            setParam (*plugin, "Gain", 0.5f);
            setParam (*plugin, "Listen", 0.0f);
            setParam (*plugin, "Phase Rotation", 0.0f);
            check (same && fin, juce::String ("Host bypass: output identical to the input with gain, listen and phase engaged: ") + (same ? "yes" : "NO"));
        }
        else
            check (false, "Host bypass parameter exposed");

        // a zero-length block (VST3 hosts send them to flush parameter changes), then blocks larger
        // than announced (hosts are not supposed to, some do)
        {
            juce::AudioBuffer<float> empty (2, 0);
            plugin->processBlock (empty, midi);
            plugin->prepareToPlay (48000.0, 256);
            auto [ex, fin] = run (*plugin, 48000.0, { 1024, 4096, 0, 3000, 1 }, 3);
            check (ex && fin, "Zero-length blocks and blocks larger than announced (256 announced, up to 4096 sent): transparent, no crash");
            plugin->prepareToPlay (48000.0, 512);
        }

        // offline rendering (non-realtime) behaves the same
        {
            const double liveTail = plugin->getTailLengthSeconds();
            plugin->setNonRealtime (true);
            plugin->prepareToPlay (48000.0, 512);
            run (*plugin, 48000.0, { 64 }, 1); // (JUCE's host announces the export with the first block)
            const double offlineTail = plugin->getTailLengthSeconds();
            check (liveTail >= 3.0 && liveTail < 10.0 && offlineTail == 0.0,
                   juce::String::formatted ("Tail as the host sees it: %.1f s live (the meters fall), %.1f s in an export", liveTail, offlineTail));
            auto [ex, fin] = run (*plugin, 48000.0, { 512, 37 }, 20);
            setParam (*plugin, "Width Band 1", 0.0f);
            auto [ex2, fin2] = run (*plugin, 48000.0, { 512 }, 20, false);
            juce::ignoreUnused (ex2);
            setParam (*plugin, "Width Band 1", 0.5f);
            run (*plugin, 48000.0, { 512 }, 30, false);
            plugin->setNonRealtime (false);
            plugin->prepareToPlay (48000.0, 512);
            check (ex && fin && fin2, "Offline (non-realtime) rendering: transparent when neutral, sane with a feature on");
        }

        // silence after loud audio with every filter running: no denormal slowdown (CPU spikes)
        {
            for (auto [name, value] : { std::pair<const char*, float> { "Phase Rotation", 0.25f }, { "DC Filter", 1.0f }, { "Bass Listen", 1.0f },
                                        { "Width Band 1", 0.2f }, { "Width Band 4", 0.8f }, { "SRC Preview", 1.0f }, { "Bit Depth Preview", 1.0f },
                                        { "Dither", 0.0f } })
                setParam (*plugin, name, value);
            juce::AudioBuffer<float> buf (2, 512);
            juce::Random rng (11);
            auto timeBlocks = [&] (bool silent, int count)
            {
                const double t0 = juce::Time::getMillisecondCounterHiRes();
                for (int k = 0; k < count; ++k)
                {
                    for (int ch = 0; ch < 2; ++ch)
                        for (int i = 0; i < 512; ++i)
                            buf.setSample (ch, i, silent ? 0.0f : 0.5f * (rng.nextFloat() - 0.5f));
                    plugin->processBlock (buf, midi);
                }
                return (juce::Time::getMillisecondCounterHiRes() - t0) / count;
            };
            timeBlocks (false, 200);
            const double loud = timeBlocks (false, 400);
            const double quiet = timeBlocks (true, 900); // ~10 s of digital silence: filters decay into the denormal range
            for (auto* name : { "Phase Rotation", "DC Filter", "Bass Listen", "SRC Preview", "Bit Depth Preview" })
                setParam (*plugin, name, 0.0f);
            setParam (*plugin, "Width Band 1", 0.5f);
            setParam (*plugin, "Width Band 4", 0.5f);
            check (quiet < 2.5 * loud + 0.05, juce::String::formatted ("Silence after loud audio costs no more (no denormals): %.3f ms per block "
                                                                      "in silence, %.3f ms with audio", quiet, loud));
        }

        // a broken plug-in earlier in the chain sends one block with NaN, infinity and a huge value:
        // once good audio returns, every feature must give good audio again (an IIR filter holding a
        // NaN would stay silent or NaN until the transport restarts)
        {
            struct Case { const char* label; std::vector<std::pair<const char*, float>> params; };
            const std::vector<Case> cases {
                { "nothing engaged", {} },
                { "gain +12 dB", { { "Gain", 0.75f } } },
                { "phase rotation", { { "Phase Rotation", 0.25f } } },
                { "DC filter", { { "DC Filter", 1.0f } } },
                { "DC offset", { { "DC Offset", 0.9f } } },
                { "width bands", { { "Width Band 1", 0.2f }, { "Width Band 4", 0.8f } } },
                { "width band solo", { { "Width Band 2 Solo", 1.0f } } },
                { "analyzer band solo", { { "Band 2 Solo", 1.0f } } },
                { "bass listen", { { "Bass Listen", 1.0f } } },
                { "listen side", { { "Listen", 1.0f } } },
                { "SRC preview", { { "SRC Preview", 1.0f } } },
                { "SRC stepped 8 kHz", { { "SRC Preview", 1.0f }, { "SRC Converter", 1.0f }, { "SRC Rate", 0.738760f } } },
                { "bit depth, no dither", { { "Bit Depth Preview", 1.0f } } },
                { "bit depth + dither", { { "Bit Depth Preview", 1.0f }, { "Dither", 1.0f } } },
                { "bit depth, optimized dither", { { "Bit Depth Preview", 1.0f }, { "Dither", 1.0f }, { "Dither Shape", 4.0f / 6.0f } } },
                { "unity gain", { { "Unity Gain", 1.0f }, { "Input Gain", 0.75f } } },
                { "delta: phase", { { "Phase Rotation", 0.25f }, { "Delta", 3.0f / 7.0f } } },
                { "delta: bit depth", { { "Bit Depth Preview", 1.0f }, { "Dither", 1.0f }, { "Delta", 1.0f } } },
                { "pitch -3, vocal", { { "Pitch On", 1.0f }, { "Pitch", 0.375f }, { "Pitch Algorithm", 0.0f } } },
                { "pitch +3, modern", { { "Pitch On", 1.0f }, { "Pitch", 0.625f }, { "Pitch Algorithm", 0.4f } } },
                { "pitch +7, classic, unity gain", { { "Pitch On", 1.0f }, { "Pitch", 0.791667f }, { "Pitch Algorithm", 0.6f }, { "Unity Gain", 1.0f } } },
            };
            const std::pair<const char*, float> neutral[] = {
                { "Gain", 0.5f }, { "Phase Rotation", 0.0f }, { "DC Filter", 0.0f }, { "DC Offset", 0.5f }, { "Width Band 1", 0.5f },
                { "Width Band 4", 0.5f }, { "Width Band 2 Solo", 0.0f }, { "Band 2 Solo", 0.0f }, { "Bass Listen", 0.0f }, { "Listen", 0.0f },
                { "SRC Preview", 0.0f }, { "SRC Converter", 0.0f }, { "SRC Rate", 0.879079f }, { "Bit Depth Preview", 0.0f },
                { "Dither", 0.0f }, { "Dither Shape", 0.0f }, { "Unity Gain", 0.0f }, { "Input Gain", 0.5f }, { "Delta", 0.0f },
                { "Pitch On", 0.0f }, { "Pitch", 0.5f }, { "Pitch Algorithm", 0.4f } };
            juce::StringArray stuck;
            for (auto& c : cases)
            {
                for (auto [name, value] : c.params)
                    setParam (*plugin, name, value);
                run (*plugin, 48000.0, { 512 }, 40, false);
                juce::AudioBuffer<float> bad (2, 512);
                Signal sig;
                sig.fill (bad, 48000.0);
                bad.setSample (0, 100, std::numeric_limits<float>::quiet_NaN());
                bad.setSample (1, 200, std::numeric_limits<float>::infinity());
                bad.setSample (0, 300, -std::numeric_limits<float>::infinity());
                bad.setSample (1, 400, 1.0e30f);
                plugin->processBlock (bad, midi);
                run (*plugin, 48000.0, { 512 }, 94, false);                       // 1 s to settle
                auto [ex, fin] = run (*plugin, 48000.0, { 512, 100 }, 40, false); // then all good
                juce::ignoreUnused (ex);
                if (! fin)
                    stuck.add (c.label);
                for (auto [name, value] : neutral)
                    setParam (*plugin, name, value);
                run (*plugin, 48000.0, { 512 }, 30, false);
            }
            plugin->prepareToPlay (48000.0, 512); // (a fresh start for the tests below either way)
            auto [exactAfter, finiteAfter] = run (*plugin, 48000.0, { 512, 3 }, 10);
            check (stuck.isEmpty() && exactAfter && finiteAfter,
                   "One block of NaN / infinity / 1e30 from upstream: good audio again within a second ("
                       + juce::String ((int) cases.size()) + " feature states)"
                       + (stuck.isEmpty() ? juce::String() : "; stuck with: " + stuck.joinIntoString (", ")));
        }
        plugin->releaseResources();
    }

    // ---- four instances on four audio threads, editors opening and closing meanwhile ----
    {
        std::vector<std::unique_ptr<juce::AudioPluginInstance>> many;
        for (int k = 0; k < 4; ++k)
            if (auto inst = format.createInstanceFromDescription (*types[0], 48000.0, 512, error))
            {
                inst->prepareToPlay (48000.0, 512);
                many.push_back (std::move (inst));
            }
        std::atomic<bool> running { true };
        std::atomic<int> insane { 0 }, totalBlocks { 0 };
        std::vector<std::thread> threads;
        for (size_t k = 0; k < many.size(); ++k)
            threads.emplace_back ([&, k]
            {
                auto& inst = *many[k];
                juce::Random rng ((juce::int64) k + 1);
                juce::AudioBuffer<float> buf (2, 512);
                juce::MidiBuffer midi;
                Signal sig;
                int b = 0;
                while (running.load())
                {
                    if (b++ % 8 == 0)
                    {
                        auto& params = inst.getParameters();
                        auto* param = params[rng.nextInt (params.size())];
                        param->setValueNotifyingHost (rng.nextFloat());
                    }
                    sig.fill (buf, 48000.0);
                    inst.processBlock (buf, midi);
                    for (int ch = 0; ch < 2; ++ch)
                        for (int i = 0; i < 512; ++i)
                            if (! std::isfinite (buf.getSample (ch, i)))
                                ++insane;
                    ++totalBlocks;
                    std::this_thread::sleep_for (std::chrono::milliseconds (2));
                }
            });
        auto* mm = juce::MessageManager::getInstance();
        int editorsOpened = 0;
        for (int round = 0; round < 6; ++round)
        {
            if (runningUnderWine())
            {
                mm->runDispatchLoopUntil (300);
                editorsOpened += 2;
                continue;
            }
            // (createEditorIfNeeded hands out the open editor again: two different instances here)
            std::unique_ptr<juce::AudioProcessorEditor> a (many[0]->createEditorIfNeeded()),
                                                        b (many[1 + (size_t) round % (many.size() - 1)]->createEditorIfNeeded());
            editorsOpened += (a != nullptr) + (b != nullptr);
            mm->runDispatchLoopUntil (250);
            b.reset();
            a.reset();
            mm->runDispatchLoopUntil (50);
        }
        running = false;
        for (auto& t : threads)
            t.join();
        for (auto& inst : many)
            inst->releaseResources();
        many.clear();
        check (insane.load() == 0 && totalBlocks.load() > 200 && editorsOpened >= 10,
               "Four instances, each on its own audio thread with random automation, while editors open and close: "
                   + juce::String (totalBlocks.load()) + " blocks, " + juce::String (insane.load()) + " non-finite samples, "
                   + juce::String (editorsOpened) + " editors");
    }

    // ---- editor open while audio streams on another thread ----
    {
        plugin->prepareToPlay (48000.0, 512);
        std::atomic<bool> running { true };
        std::atomic<int> blocks { 0 };
        std::thread audio ([&]
        {
            Signal sig;
            juce::MidiBuffer midi;
            juce::AudioBuffer<float> buf (2, 512);
            while (running.load())
            {
                sig.fill (buf, 48000.0);
                plugin->processBlock (buf, midi);
                ++blocks;
                std::this_thread::sleep_for (std::chrono::microseconds (10600));
            }
        });

        // how fast this machine runs the loop without the GUI (sleeps can be stretched a lot, e.g. by
        // macOS timer coalescing on a CI runner): the GUI must not slow it down much
        const double tb0 = juce::Time::getMillisecondCounterHiRes();
        juce::MessageManager::getInstance()->runDispatchLoopUntil (1000);
        const double aloneRate = blocks.load() / ((juce::Time::getMillisecondCounterHiRes() - tb0) * 0.001);
        const int blocksBeforeGui = blocks.load();
        const double tg0 = juce::Time::getMillisecondCounterHiRes();

        if (runningUnderWine())
            std::printf ("      (editor tests skipped under Wine: no DXGI)\n");
        std::unique_ptr<juce::AudioProcessorEditor> editor (runningUnderWine() ? nullptr : plugin->createEditorIfNeeded());
        check (editor != nullptr || runningUnderWine(), "Editor created");
        if (editor != nullptr)
        {
            // Not embedded in a desktop window here (no window manager in this headless test
            // environment); the plugin's timers still run through the host run loop.
            auto* mm = juce::MessageManager::getInstance();
            mm->runDispatchLoopUntil (1500);
            setParam (*plugin, "SRC Preview", 1.0f);
            setParam (*plugin, "Band 1 Solo", 1.0f);
            editor->setSize (1100, 680);
            mm->runDispatchLoopUntil (1000);
            setParam (*plugin, "SRC Preview", 0.0f);
            setParam (*plugin, "Band 1 Solo", 0.0f);
            editor->setSize (1700, 1000);
            mm->runDispatchLoopUntil (1000);
            check (editor->getWidth() == 1700, "Editor resizes (" + juce::String (editor->getWidth()) + "x" + juce::String (editor->getHeight()) + ")");
            editor.reset(); // close while audio is still running
            mm->runDispatchLoopUntil (300);
        }
        else
        {
            juce::MessageManager::getInstance()->runDispatchLoopUntil (3800); // parameters still move meanwhile
        }

        const double guiRate = (blocks.load() - blocksBeforeGui) / ((juce::Time::getMillisecondCounterHiRes() - tg0) * 0.001);
        running = false;
        audio.join();
        check (aloneRate > 10.0 && guiRate > 0.6 * aloneRate,
               juce::String::formatted ("Audio thread kept running alongside the GUI: %.0f blocks per second with the editor open, "
                                        "%.0f without", guiRate, aloneRate));
        plugin->releaseResources();
    }

    plugin.reset();
    std::printf ("\n%d passed, %d failed\n", passes, failures);
    return failures == 0 ? 0 : 1;
}
