// Headless snapshot tool: plays a synthetic track through the real processor, drives the
// editor frame by frame, and writes PNG snapshots. Developer tool, not part of the plugin.
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "OnScreen.h"
#include <thread>
#include <typeinfo>

namespace
{
struct SyntheticTrack
{
    double fs = 48000.0;
    juce::int64 n = 0;
    juce::Random rng { 42 };
    double bassPhase = 0.0, kickPhase = 0.0, padPhase[6] {};
    double hatState = 0.0;
    double bassGain = 1.0;

    void render (float* l, float* r, int count)
    {
        const double bpm = 124.0, beat = 60.0 / bpm;
        static const double bassNotes[4] = { 55.0, 55.0, 43.65, 49.0 }; // A1 A1 F1 G1
        static const double pad[6] = { 220.0, 220.9, 261.63, 262.4, 329.63, 330.4 };

        for (int i = 0; i < count; ++i, ++n)
        {
            const double t = n / fs;
            const double tb = std::fmod (t, beat);
            const int beatIndex = (int) (t / beat);

            // kick: pitch drop 150 -> 48 Hz
            const double kf = 48.0 + 102.0 * std::exp (-tb * 28.0);
            kickPhase += 2.0 * juce::MathConstants<double>::pi * kf / fs;
            const double kick = 0.85 * std::sin (kickPhase) * std::exp (-tb * 7.0);

            // bass, ducked by the kick
            const double bf = bassNotes[(beatIndex / 4) % 4];
            bassPhase += 2.0 * juce::MathConstants<double>::pi * bf / fs;
            const double duck = 1.0 - 0.8 * std::exp (-tb * 9.0);
            const double bass = 0.32 * bassGain * duck * (std::sin (bassPhase) + 0.35 * std::sin (2.0 * bassPhase) + 0.12 * std::sin (3.0 * bassPhase));

            // snare on 2 and 4
            const bool snareBeat = (beatIndex % 2) == 1;
            const double snareEnv = snareBeat ? std::exp (-tb * 18.0) : 0.0;
            const double noise = rng.nextDouble() * 2.0 - 1.0;
            const double snare = snareEnv * (0.22 * noise + 0.25 * std::sin (2.0 * juce::MathConstants<double>::pi * 190.0 * tb));

            // hats on the off-beat eighths
            const double th = std::fmod (t + beat * 0.5, beat * 0.5);
            const double hatNoise = noise - hatState;
            hatState = noise;
            const double hat = 0.10 * hatNoise * std::exp (-th * 60.0);

            // pad (wide stereo, detuned saws)
            double padL = 0.0, padR = 0.0;
            for (int v = 0; v < 6; ++v)
            {
                padPhase[v] += pad[v] / fs;
                padPhase[v] -= std::floor (padPhase[v]);
                const double saw = 2.0 * padPhase[v] - 1.0;
                (v % 2 == 0 ? padL : padR) += 0.035 * saw;
            }

            const double centre = kick + bass + snare;
            l[i] = (float) (0.9 * (centre + padL + 0.8 * hat));
            r[i] = (float) (0.9 * (centre + padR + 1.0 * hat));
        }
    }
};

void setParam (AudioColorProcessor& p, const juce::String& id, float plainValue)
{
    if (auto* param = p.apvts.getParameter (id))
        param->setValueNotifyingHost (param->convertTo0to1 (plainValue));
}

int guiFailures = 0;

/** "PASS" or "FAIL" - and a failure makes the program return 1, so the CI notices. */
const char* verdict (bool ok)
{
    guiFailures += ok ? 0 : 1;
    return ok ? "PASS" : "FAIL";
}

void writePng (juce::Component& c, const juce::File& f, float scale = 1.0f)
{
    const auto img = c.createComponentSnapshot (c.getLocalBounds(), true, scale);
    f.deleteFile();
    juce::FileOutputStream out (f);
    juce::PNGImageFormat png;
    png.writeImageToStream (img, out);
    std::printf ("wrote %s (%dx%d)\n", f.getFullPathName().toRawUTF8(), img.getWidth(), img.getHeight());
}
} // namespace

namespace ptests { int run(); }
namespace btests { int run (const juce::File& outDir); }
namespace monkey { int run (int events, juce::int64 seed, int blocksPerRate); }

class SnapshotApp : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override { return "AudioColorSnapshot"; }
    const juce::String getApplicationVersion() override { return "1.0"; }

    void initialise (const juce::String& commandLine) override
    {
        std::setvbuf (stdout, nullptr, _IONBF, 0); // everything up to a crash gets into the log
        juce::Process::makeForegroundProcess(); // (macOS: only the active app gets the keyboard and keeps its menus open)
        if (commandLine.contains ("--processor-tests"))
        {
            setApplicationReturnValue (ptests::run() == 0 ? 0 : 1);
            quit();
            return;
        }
        if (commandLine.contains ("--monkey"))
        {
            juce::StringArray args;
            args.addTokens (commandLine.fromFirstOccurrenceOf ("--monkey", false, false).trim(), true);
            const int events = args.size() > 0 && args[0].getIntValue() > 0 ? args[0].getIntValue() : 3000;
            const auto seed = args.size() > 1 ? args[1].getLargeIntValue() : (juce::int64) 1;
            const int blocksPerRate = args.size() > 2 ? juce::jmax (2, args[2].getIntValue()) : 400;
            setApplicationReturnValue (monkey::run (events, seed, blocksPerRate));
            quit();
            return;
        }
        // --look <page: 0 analyzer, 1 utility> <scale> <file.png> [help entry]: the window as it opens, sharp at any size
        if (commandLine.contains ("--look"))
        {
            const auto args = juce::StringArray::fromTokens (commandLine.fromFirstOccurrenceOf ("--look", false, false).trim(), true);
            AudioColorProcessor p;
            p.prepareToPlay (48000.0, 512);
            p.uiState.setProperty (ui::page, args[0].getIntValue(), nullptr);
            std::unique_ptr<juce::AudioProcessorEditor> editor (p.createEditor());
            editor->setSize (1360, 840);
            if (auto* window = dynamic_cast<AudioColorEditor*> (editor.get()); window != nullptr && args.size() > 3)
                window->getView().openHelp (args[3]);
            writePng (*editor, juce::File::getCurrentWorkingDirectory().getChildFile (args[2].unquoted()), juce::jlimit (0.5f, 4.0f, args[1].getFloatValue()));
            editor.reset();
            quit();
            return;
        }

        if (commandLine.contains ("--genre-browser"))
        {
            const auto dir = juce::File (commandLine.fromFirstOccurrenceOf ("--genre-browser", false, false).trim().unquoted());
            dir.createDirectory();
            setApplicationReturnValue (btests::run (dir) == 0 ? 0 : 1);
            quit();
            return;
        }
        const auto outDir = juce::File (commandLine.trim().isEmpty() ? juce::File::getCurrentWorkingDirectory().getFullPathName()
                                                                     : commandLine.trim().unquoted());
        outDir.createDirectory();

        constexpr double fs = 48000.0;
        constexpr int block = 512;
        AudioColorProcessor proc;
        proc.setPlayConfigDetails (2, 2, fs, block);
        proc.prepareToPlay (fs, block);

        SyntheticTrack track;
        juce::AudioBuffer<float> buffer (2, block);
        juce::MidiBuffer midi;

        auto play = [&] (int samples)
        {
            while (samples > 0)
            {
                const int n = juce::jmin (block, samples);
                buffer.setSize (2, n, false, false, true);
                track.render (buffer.getWritePointer (0), buffer.getWritePointer (1), n);
                proc.processBlock (buffer, midi);
                samples -= n;
            }
        };

        // ---- two stand-in "reference songs" (heavier bass) captured into a temporary library ----
        const auto libFile = outDir.getChildFile ("snapshot_references.xml");
        libFile.deleteFile();
        coach::ReferenceLibrary::fileOverride() = libFile;
        {
            coach::ReferenceLibrary lib;
            for (int i = 0; i < 2; ++i)
            {
                track.bassGain = i == 0 ? 1.9 : 1.6;
                proc.requestReset();
                play ((int) (fs * 14.0));
                coach::Reference r;
                r.name = i == 0 ? "Synthetic ref A" : "Synthetic ref B";
                r.tag = "Rage";
                r.m = coach::measure (coach::computeMetrics (proc.getCoachSnapshot(), false),
                                      proc.getBassImpact().integrated, proc.getTruePeakMaxDb());
                std::printf ("captured %s: bass vs mix %.2f LU, impact %.2f LU, bass peak vs mix %.2f dB\n",
                             r.name.toRawUTF8(), r.m.bassToMix(), r.m.impact(), r.m.peakVsMix());
                lib.add (r);
            }
            lib.save();
        }
        // sessions saved before 1.4: the preview rate was a choice index, the word length an int
        {
            juce::ValueTree root ("AudioColorState"), params (proc.apvts.state.getType());
            auto legacy = [&params] (const char* id, double v)
            {
                juce::ValueTree p ("PARAM");
                p.setProperty ("id", id, nullptr);
                p.setProperty ("value", v, nullptr);
                params.appendChild (p, nullptr);
            };
            legacy ("srcRate", 3.0);   // 22.05 kHz
            legacy ("bitDepth", 20.0);
            root.appendChild (params, nullptr);
            juce::MemoryBlock mb;
            if (auto xml = root.createXml())
                juce::AudioProcessor::copyXmlToBinary (*xml, mb);
            proc.setStateInformation (mb.getData(), (int) mb.getSize());
            const float hz = proc.apvts.getRawParameterValue (ParamIDs::srcRate)->load();
            const float bits = proc.apvts.getRawParameterValue (ParamIDs::bitDepth)->load();
            std::printf ("%s  legacy state migrated (rate %.1f Hz, %.2f bits)\n",
                         verdict (std::abs (hz - 22050.0f) < 1.0f && std::abs (bits - 20.0f) < 0.01f), hz, bits);
            proc.apvts.getParameter (ParamIDs::srcRate)->setValueNotifyingHost (
                proc.apvts.getParameter (ParamIDs::srcRate)->convertTo0to1 (44100.0f));
            proc.apvts.getParameter (ParamIDs::bitDepth)->setValueNotifyingHost (
                proc.apvts.getParameter (ParamIDs::bitDepth)->convertTo0to1 (16.0f));
        }

        // ---- 1.5.2 review: display settings from a damaged or foreign session are brought back in range
        //      (a 0 dB range divided by zero; an FFT size the menu doesn't have re-allocated every frame) ----
        {
            juce::ValueTree root ("AudioColorState"), uiTree ("UI");
            uiTree.setProperty (ui::rangeDb, 0, nullptr);
            uiTree.setProperty (ui::fftOrder, 40, nullptr);
            uiTree.setProperty (ui::viewMode, 99, nullptr);
            uiTree.setProperty (ui::scopeZoom, -5.0, nullptr);
            uiTree.setProperty (ui::response, -1.0, nullptr);
            uiTree.setProperty (ui::tilt, 17, nullptr);
            uiTree.setProperty (ui::bassFftOrder, 3, nullptr);
            uiTree.setProperty (ui::page, 7, nullptr);
            root.appendChild (proc.apvts.copyState(), nullptr);
            root.appendChild (uiTree, nullptr);
            juce::MemoryBlock mb;
            if (auto xml = root.createXml())
                juce::AudioProcessor::copyXmlToBinary (*xml, mb);
            proc.setStateInformation (mb.getData(), (int) mb.getSize());
            const auto& u = proc.uiState;
            const int range = u.getProperty (ui::rangeDb), order = u.getProperty (ui::fftOrder), vm = u.getProperty (ui::viewMode);
            const int tilt = u.getProperty (ui::tilt), bassOrder = u.getProperty (ui::bassFftOrder), page = u.getProperty (ui::page);
            const double zoom = u.getProperty (ui::scopeZoom), response = u.getProperty (ui::response);
            const bool sane = (range == 60 || range == 90 || range == 120) && order >= 11 && order <= 15 && vm >= 0 && vm < ui::numViewModes
                              && zoom >= 1.0 && response >= 20.0 && tilt >= 1 && tilt <= 4 && bassOrder >= 10 && bassOrder <= 14
                              && (page == 0 || page == 1);
            std::printf ("%s  session: damaged display settings brought back in range (range %d dB, FFT order %d, view %d, zoom %.1f, "
                         "release %.0f ms, tilt id %d, bass FFT order %d, page %d)\n", verdict (sane),
                         range, order, vm, zoom, response, tilt, bassOrder, page);
            for (auto id : { ui::rangeDb, ui::fftOrder, ui::viewMode, ui::scopeZoom, ui::response, ui::tilt, ui::bassFftOrder, ui::page })
                proc.uiState.removeProperty (id, nullptr);
            ui::ensureDefaults (proc.uiState);
        }

        track.bassGain = 1.0;
        proc.requestReset();
        play ((int) (fs * 14.0)); // "your mix"

        // ---- 1.5.2: the window size. A window the user hasn't sized opens as large as the screen allows
        //      (every window used to open at the 60 % minimum: setResizeLimits overwrote the saved zoom);
        //      a size the user chose is kept, but never larger than the screen ----
        {
            const auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay();
            const auto area = display != nullptr ? display->userArea : juce::Rectangle<int> (0, 0, 1600, 1000);
            auto openWith = [&proc] (double zoom, bool user)
            {
                proc.uiState.setProperty (ui::uiScale, zoom, nullptr);
                proc.uiState.setProperty (ui::uiScaleUser, user, nullptr);
                std::unique_ptr<juce::AudioProcessorEditor> e (proc.createEditor());
                return e->getBounds();
            };
            auto report = [&area] (bool ok, const char* what, juce::Rectangle<int> b)
            {
                std::printf ("%s  window: %s -> %dx%d on a %dx%d screen\n", verdict (ok), what, b.getWidth(), b.getHeight(),
                             area.getWidth(), area.getHeight());
            };
            const auto fresh = openWith (0.0, false);
            report ((fresh.getHeight() >= (int) (0.8 * area.getHeight()) || fresh.getWidth() >= (int) (0.9 * area.getWidth()))
                        && fresh.getWidth() <= area.getWidth() && fresh.getHeight() <= area.getHeight(),
                    "a new session opens as large as the screen allows (80 % of its height or 90 % of its width)", fresh);
            const auto old = openWith (0.6, false);
            report (old == fresh, "a 1.5.1 session (zoom 0.6 saved, never chosen) opens at the same size", old);
            // (a size that fits this screen: 80 %, or less on a small screen such as a CI runner's)
            const double fits = AudioColorEditor::largestFittingScale();
            const double pick = juce::jmin (0.8, std::floor (fits * 0.9 * 100.0) / 100.0);
            const auto chosen = openWith (pick, true);
            report (chosen.getWidth() == juce::roundToInt (1360 * pick) && chosen.getHeight() == juce::roundToInt (840 * pick),
                    (juce::String ("a size the user chose (") + juce::String (juce::roundToInt (pick * 100)) + " %) is kept").toRawUTF8(), chosen);
            const auto tooBig = openWith (2.0, true);
            report (tooBig.getWidth() <= area.getWidth() && tooBig.getHeight() <= area.getHeight(),
                    "a chosen 200 % zoom on this smaller screen opens no larger than the screen", tooBig);
            {
                // a zoom chosen on a big screen (300 % on a 4K or 8K monitor) survives saving and reloading the
                // session (the validator used to reset anything above 250 % to the default size)
                proc.uiState.setProperty (ui::uiScale, 3.0, nullptr);
                proc.uiState.setProperty (ui::uiScaleUser, true, nullptr);
                juce::MemoryBlock mb;
                proc.getStateInformation (mb);
                proc.uiState.setProperty (ui::uiScale, 0.0, nullptr);
                proc.setStateInformation (mb.getData(), (int) mb.getSize());
                const double z = proc.uiState.getProperty (ui::uiScale);
                const bool u = proc.uiState.getProperty (ui::uiScaleUser);
                std::printf ("%s  window: a 300 %% zoom chosen on a big screen survives saving and reloading (%.2f, %s)\n",
                             verdict (std::abs (z - 3.0) < 1.0e-9 && u), z, u ? "chosen" : "not chosen");
            }
            {
                proc.uiState.setProperty (ui::uiScale, 0.0, nullptr);
                proc.uiState.setProperty (ui::uiScaleUser, false, nullptr);
                std::unique_ptr<juce::AudioProcessorEditor> e (proc.createEditor());
                const bool notUser = ! (bool) proc.uiState.getProperty (ui::uiScaleUser);
                e->setSize (1224, 756);
                const bool user = (bool) proc.uiState.getProperty (ui::uiScaleUser)
                                  && std::abs ((double) proc.uiState.getProperty (ui::uiScale) - 0.9) < 0.01;
                std::printf ("%s  window: opening doesn't count as the user's size (%s); resizing does (%s)\n",
                             verdict (notUser && user), notUser ? "yes" : "NO", user ? "yes" : "NO");
            }
            proc.uiState.setProperty (ui::uiScale, 0.0, nullptr);
            proc.uiState.setProperty (ui::uiScaleUser, false, nullptr);
        }
        // ---- 1.5.2: new oscilloscope defaults; a 1.5.1 session still on the old defaults moves to them ----
        {
            juce::ValueTree fresh ("UI");
            ui::ensureDefaults (fresh);
            juce::ValueTree old ("UI");
            old.setProperty (ui::scopeWindowMs, 40.0, nullptr);
            old.setProperty (ui::scopeRefreshHz, 185.0, nullptr);
            ui::migrate (old);
            ui::ensureDefaults (old);
            juce::ValueTree chosen ("UI");
            chosen.setProperty (ui::scopeWindowMs, 250.0, nullptr);
            chosen.setProperty (ui::scopeRefreshHz, 60.0, nullptr);
            ui::migrate (chosen);
            const bool ok = (double) fresh[ui::scopeWindowMs] == 2000.0 && (double) fresh[ui::scopeRefreshHz] == 240.0
                            && (double) old[ui::scopeWindowMs] == 2000.0 && (double) old[ui::scopeRefreshHz] == 240.0
                            && (double) chosen[ui::scopeWindowMs] == 250.0 && (double) chosen[ui::scopeRefreshHz] == 60.0
                            && ScopeView::maxRefreshHz >= 240.0;
            std::printf ("%s  scope: new sessions open on 2000 ms / 240 Hz; old defaults move there, chosen values stay\n",
                         verdict (ok));
            // the scope reads at most half the analysis history: 1.5.1's history cut the 2 s window to 1.37 s at
            // 192 kHz (1.49 s at 176.4 kHz) while the time axis still said 2000 ms
            const int available = AnalysisHub::histSize / 2 - 1, needed = 2 * 192000;
            std::printf ("%s  scope: the 2 s window fits the history at 192 kHz (%d samples available, %d needed)\n",
                         verdict (available >= needed), available, needed);
        }

        std::unique_ptr<juce::AudioProcessorEditor> editorBase (proc.createEditor());
        auto* editor = dynamic_cast<AudioColorEditor*> (editorBase.get());
        editor->setSize (1360, 840);

        double now = 1000.0;
        auto run = [&] (double seconds)
        {
            const int frames = (int) (seconds * 60.0);
            for (int f = 0; f < frames; ++f)
            {
                play ((int) (fs / 60.0));
                now += 1.0 / 60.0;
                editor->tick (now);
            }
        };

        run (8.0);
        writePng (*editor, outDir.getChildFile ("audiocolor_default.png"));
        // the window zooms as a whole: 115 % (the default on a large screen) and 150 %
        editor->setSize (juce::roundToInt (1360 * 1.15), juce::roundToInt (840 * 1.15));
        run (0.3);
        writePng (*editor, outDir.getChildFile ("audiocolor_zoom_115.png"));
        editor->setSize (1360 * 3 / 2, 840 * 3 / 2);
        run (0.3);
        writePng (*editor, outDir.getChildFile ("audiocolor_zoom_150.png"));
        editor->setSize (1360, 840);
        run (0.2);

        // ---- hover help: every tagged control points at an explanation that exists ----
        {
            auto& view = editor->getView();
            int tagged = 0, missing = 0;
            std::function<void (juce::Component&)> walk = [&] (juce::Component& c)
            {
                const auto id = c.getProperties()["help"].toString();
                if (id.isNotEmpty())
                {
                    ++tagged;
                    if (help::find (id) == nullptr)
                    {
                        ++missing;
                        std::printf ("help id without an entry: %s\n", id.toRawUTF8());
                    }
                }
                for (auto* child : c.getChildren())
                    walk (*child);
            };
            walk (view);
            for (const char* id : { "lufs", "lra", "truepeak", "plr", "correlation", "bass.room", "bass.genres", "bass.tips",
                                    "vectorscope", "src", "bits", "dither.shape", "feedback", "compare" })
                if (help::find (id) == nullptr)
                {
                    ++missing;
                    std::printf ("help id without an entry: %s\n", id);
                }
            std::printf ("%s  hover help: %d tagged controls, %d missing entries\n", verdict (missing == 0), tagged, missing);

            auto findTagged = [&view] (const char* id)
            {
                juce::Component* found = nullptr;
                std::function<void (juce::Component&)> search = [&] (juce::Component& c)
                {
                    if (! c.isVisible())
                        return; // hidden pages and panels
                    if (found == nullptr && c.getProperties()["help"].toString() == id)
                        found = &c;
                    for (auto* child : c.getChildren())
                        search (*child);
                };
                search (view);
                return found;
            };
            auto centreOf = [&view] (juce::Component& c) { return view.getLocalArea (&c, c.getLocalBounds()).getCentre().toFloat(); };

            // a control: the bubble sits under it
            if (auto* trig = findTagged ("scope.trigger"))
            {
                view.getHelpBubble().showFor (*trig, centreOf (*trig));
                writePng (*editor, outDir.getChildFile ("audiocolor_help_bubble.png"));
                view.getHelpBubble().dismiss();
            }
            // a readout inside a panel (the panel says which explanation): the bubble follows the mouse
            juce::Component* loudnessPanel = nullptr;
            std::function<void (juce::Component&)> findLoudness = [&] (juce::Component& c)
            {
                if (dynamic_cast<LoudnessPanel*> (&c) != nullptr && c.isVisible())
                    loudnessPanel = &c;
                for (auto* child : c.getChildren())
                    findLoudness (*child);
            };
            findLoudness (view);
            if (auto* src = dynamic_cast<help::Source*> (loudnessPanel))
            {
                for (int y = 0; y < loudnessPanel->getHeight(); y += 2)
                    if (src->getHelpId ({ loudnessPanel->getWidth() / 2, y }) == "truepeak")
                    {
                        const auto p = view.getLocalPoint (loudnessPanel, juce::Point<int> (loudnessPanel->getWidth() / 2, y + 4)).toFloat();
                        view.getHelpBubble().showFor (*loudnessPanel, p);
                        std::printf ("bubble on the true-peak readout: %s\n",
                                     view.getHelpBubble().getEntry() != nullptr ? view.getHelpBubble().getEntry()->id : "none");
                        writePng (*editor, outDir.getChildFile ("audiocolor_help_bubble_region.png"));
                        view.getHelpBubble().dismiss();
                        break;
                    }
            }

            // the detailed window
            view.openHelp ("src");
            writePng (*editor, outDir.getChildFile ("audiocolor_help_window.png"));
            view.getHelpWindow().close();
            view.openHelp ("dither.shape");
            writePng (*editor, outDir.getChildFile ("audiocolor_help_window_dither.png"));
            view.getHelpWindow().close();
            editor->setSize (1360 * 3 / 2, 840 * 3 / 2);
            view.openHelp ("correlation");
            writePng (*editor, outDir.getChildFile ("audiocolor_help_window_150.png"));
            view.getHelpWindow().close();
            editor->setSize (1360, 840);
            run (0.2);
        }

        // ---- correlation meter: the right channel flipped puts the mix out of phase ----
        setParam (proc, ParamIDs::invertR, 1.0f);
        run (1.2);
        writePng (*editor, outDir.getChildFile ("audiocolor_out_of_phase.png"));
        setParam (proc, ParamIDs::invertR, 0.0f);
        run (1.5);

        // ...and in motion: frames of the meter while the stereo relationship changes
        // (in phase -> right channel flipped -> 90 degree offset on the right -> in phase)
        {
            juce::Component* lp = nullptr;
            std::function<void (juce::Component&)> findLp = [&] (juce::Component& c)
            {
                if (dynamic_cast<LoudnessPanel*> (&c) != nullptr && c.isVisible())
                    lp = &c;
                for (auto* child : c.getChildren())
                    findLp (*child);
            };
            findLp (editor->getView());
            if (auto* src = dynamic_cast<help::Source*> (lp))
            {
                int top = -1, bottom = -1;
                for (int y = 0; y < lp->getHeight(); ++y)
                    if (src->getHelpId ({ lp->getWidth() / 2, y }) == "correlation")
                    {
                        if (top < 0)
                            top = y;
                        bottom = y;
                    }
                const auto area = editor->getLocalArea (lp, juce::Rectangle<int> (0, top - 6, lp->getWidth(), bottom - top + 12));
                const auto dir = outDir.getChildFile ("corr_frames");
                dir.deleteRecursively();
                dir.createDirectory();
                int frame = 0;
                auto film = [&] (double seconds)
                {
                    const int frames = (int) (seconds * 60.0);
                    for (int f = 0; f < frames; ++f)
                    {
                        play ((int) (fs / 60.0));
                        now += 1.0 / 60.0;
                        editor->tick (now);
                        if (f % 2 == 0) // 30 frames per second
                        {
                            const auto img = editor->createComponentSnapshot (area, true, 2.0f);
                            juce::FileOutputStream out (dir.getChildFile (juce::String::formatted ("frame_%03d.png", frame++)));
                            juce::PNGImageFormat().writeImageToStream (img, out);
                        }
                    }
                };
                film (0.7);
                setParam (proc, ParamIDs::invertR, 1.0f);
                film (1.6);
                setParam (proc, ParamIDs::invertR, 0.0f);
                setParam (proc, ParamIDs::phaseRotate, 90.0f);
                setParam (proc, ParamIDs::phaseTarget, 2.0f); // right only
                film (1.6);
                setParam (proc, ParamIDs::phaseRotate, 0.0f);
                setParam (proc, ParamIDs::phaseTarget, 0.0f);
                film (1.4);
                std::printf ("correlation meter: %d frames\n", frame);
            }
        }

        // Compare tab: against the average of the captured references, then against a niche preset
        proc.uiState.setProperty (ui::coachTab, 1, nullptr);
        proc.uiState.setProperty (ui::target, "avg:Rage", nullptr);
        run (0.5);
        writePng (*editor, outDir.getChildFile ("audiocolor_compare_refs.png"));
        proc.uiState.setProperty (ui::target, "preset:Psycore", nullptr);
        run (0.5);
        writePng (*editor, outDir.getChildFile ("audiocolor_compare_preset.png"));
        proc.uiState.setProperty (ui::coachTab, 0, nullptr);
        // a niche genre from the library: its mastering note and reference artists in the coach
        proc.uiState.setProperty (ui::target, "preset:Terror plugg (extremo, alarm plugg)", nullptr);
        run (0.5);
        writePng (*editor, outDir.getChildFile ("audiocolor_coach_genre.png"));
        proc.uiState.setProperty (ui::target, "preset:Rage", nullptr);

        // ---- A/B: a heavier-bass reference song (44.1 kHz file) in the A/B player ----
        const auto abWav = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("Heavy Reference.wav");
        {
            abWav.deleteFile();
            SyntheticTrack song;
            song.fs = 44100.0;
            song.bassGain = 2.0;
            const int len = (int) (song.fs * 30.0);
            juce::AudioBuffer<float> b (2, len);
            song.render (b.getWritePointer (0), b.getWritePointer (1), len);
            b.applyGain (0.8f);
            juce::WavAudioFormat format;
            std::unique_ptr<juce::AudioFormatWriter> writer (format.createWriterFor (new juce::FileOutputStream (abWav), song.fs, 2, 24, {}, 0));
            if (writer != nullptr)
                writer->writeFromAudioSampleBuffer (b, 0, len);
        }
        editor->getABPanel().loadFile (abWav);
        for (int i = 0; i < 600 && proc.getReferencePlayer().isLoading(); ++i)
            juce::Thread::sleep (25);
        if (auto t = proc.getReferencePlayer().getTrack())
            std::printf ("A/B reference loaded: %s, %.2f LUFS, bass vs mix %.2f LU (metrics %s)\n", t->name.toRawUTF8(), t->lufs,
                         t->metrics.bassToMix(), t->metricsValid ? "valid" : "invalid");
        proc.getReferencePlayer().setCue (6.0);

        // Bass Room: GENRES view (your mix vs the library, the target range and the A/B reference)
        proc.uiState.setProperty (ui::bassView, 1, nullptr);
        run (1.0);
        writePng (*editor, outDir.getChildFile ("audiocolor_bass_genres.png"));
        // TIPS view for 5" monitors, then the spectrum with the range they can't reproduce shaded
        proc.uiState.setProperty (ui::bassGear, 1, nullptr);
        proc.uiState.setProperty (ui::bassView, 2, nullptr);
        run (1.0);
        writePng (*editor, outDir.getChildFile ("audiocolor_bass_tips.png"));
        proc.uiState.setProperty (ui::bassView, 0, nullptr);
        run (0.5);
        writePng (*editor, outDir.getChildFile ("audiocolor_bass_gear.png"));
        editor->setSize (1100, 680);
        proc.uiState.setProperty (ui::bassView, 1, nullptr);
        run (0.5);
        writePng (*editor, outDir.getChildFile ("audiocolor_bass_genres_small.png"));
        proc.uiState.setProperty (ui::bassView, 2, nullptr);
        run (0.5);
        writePng (*editor, outDir.getChildFile ("audiocolor_bass_tips_small.png"));
        editor->setSize (1360, 840);
        proc.uiState.setProperty (ui::bassView, 1, nullptr);

        // B: listening to the reference (amber frame + badge, readouts show the reference, meters stay on the mix)
        proc.setListeningToReference (true);
        run (3.0);
        std::printf ("A/B: B playing = %d, match gain %.2f dB\n", proc.isListeningToReference() ? 1 : 0, proc.getReferenceMatchDb());
        writePng (*editor, outDir.getChildFile ("audiocolor_ab_b.png"));
        proc.setListeningToReference (false);
        run (1.0);
        proc.uiState.setProperty (ui::bassView, 0, nullptr);
        proc.uiState.setProperty (ui::bassGear, 0, nullptr);

        // System & security overlay: a Windows 11 build, then this one
        editor->getSystemPanel().setBounds (editor->getLocalBounds());
        editor->getSystemPanel().openWith (sys::exampleWindowsBuild());
        run (0.2);
        writePng (*editor, outDir.getChildFile ("audiocolor_system_windows.png"));
        editor->setSize (1100, 680);
        editor->getSystemPanel().openWith (sys::exampleWindowsBuild());
        run (0.2);
        writePng (*editor, outDir.getChildFile ("audiocolor_system_small.png"));
        editor->setSize (1360, 840);
        editor->openSystemPanel();
        run (0.2);
        writePng (*editor, outDir.getChildFile ("audiocolor_system_here.png"));
        editor->getSystemPanel().close();

        // Alternate state: M+S view, band 2 soloed, preview 22.05 kHz raw + 10-bit, longer scope window
        proc.uiState.setProperty (ui::viewMode, (int) ui::viewMidSide, nullptr);
        proc.uiState.setProperty (ui::scopeWindowMs, 400.0, nullptr);
        setParam (proc, ParamIDs::solo (1), 1.0f);
        setParam (proc, ParamIDs::srcOn, 1.0f);
        setParam (proc, ParamIDs::srcRate, 22050.0f); // 22.05 kHz
        setParam (proc, ParamIDs::srcMode, 1.0f);   // raw
        setParam (proc, ParamIDs::bitsOn, 1.0f);
        setParam (proc, ParamIDs::bitDepth, 10.0f);
        setParam (proc, ParamIDs::bassSlope, 8.0f); // brickwall
        setParam (proc, ParamIDs::bassCutoff, 90.0f);
        run (3.0);
        writePng (*editor, outDir.getChildFile ("audiocolor_preview_ms.png"));

        // Utility page: three semitones down, mono bass, wider top end, UNITY GAIN with the knobs counter-moved (+1.5 / -1.5 dB:
        // set both here - the link itself moves the other knob on the message thread, which this offline
        // render doesn't run); preview still on (moved here)
        proc.uiState.setProperty (ui::page, 1, nullptr);
        setParam (proc, ParamIDs::width (0), 0.0f);
        setParam (proc, ParamIDs::width (2), 135.0f);
        setParam (proc, ParamIDs::width (3), 165.0f);
        setParam (proc, ParamIDs::gainMatch, 1.0f);
        setParam (proc, ParamIDs::inputGain, 1.5f);
        setParam (proc, ParamIDs::gain, -1.5f);
        setParam (proc, ParamIDs::dcFilter, 1.0f);
        setParam (proc, ParamIDs::pitch, -3.0f);
        setParam (proc, ParamIDs::pitchCents, 20.0f);
        setParam (proc, ParamIDs::pitchOn, 1.0f);
        run (3.0);
        writePng (*editor, outDir.getChildFile ("audiocolor_utility.png"));

        // Utility page with the phase offset on the left channel and polarity flipped on the right
        setParam (proc, ParamIDs::phaseRotate, 90.0f);
        setParam (proc, ParamIDs::phaseTarget, 1.0f);
        setParam (proc, ParamIDs::invertR, 1.0f);
        setParam (proc, ParamIDs::widthBands, 6.0f);
        run (2.0);
        writePng (*editor, outDir.getChildFile ("audiocolor_utility_phase.png"));
        editor->setSize (1100, 680);
        run (1.0);
        writePng (*editor, outDir.getChildFile ("audiocolor_utility_small.png"));
        editor->setSize (1360, 840);
        setParam (proc, ParamIDs::pitch, 0.0f);
        setParam (proc, ParamIDs::pitchCents, 0.0f);
        setParam (proc, ParamIDs::pitchOn, 0.0f);

        // Delta: hear / see the dither of a 16-bit export at +48 dB. Flat TPDF is held as a ghost,
        // then Weighted noise shaping is compared against it (plus its theoretical curve)
        setParam (proc, ParamIDs::srcOn, 0.0f);
        setParam (proc, ParamIDs::phaseRotate, 0.0f);
        setParam (proc, ParamIDs::invertR, 0.0f);
        setParam (proc, ParamIDs::gainMatch, 0.0f);
        setParam (proc, ParamIDs::inputGain, 0.0f);
        setParam (proc, ParamIDs::gain, -3.0f); // headroom: no clipping in the 16-bit export
        setParam (proc, ParamIDs::bitsOn, 1.0f);
        setParam (proc, ParamIDs::bitDepth, 16.0f);
        setParam (proc, ParamIDs::dither, 1.0f);
        setParam (proc, ParamIDs::ditherShape, (float) ml::BitDepthPreview::flatTpdf);
        setParam (proc, ParamIDs::deltaStage, (float) AudioColorProcessor::deltaBits);
        setParam (proc, ParamIDs::deltaGain, 48.0f);
        run (2.5);
        editor->getDeltaPanel().holdCurrent();
        setParam (proc, ParamIDs::ditherShape, (float) ml::BitDepthPreview::weighted);
        run (3.0);
        writePng (*editor, outDir.getChildFile ("audiocolor_delta_dither.png"));
        editor->setSize (1100, 680);
        run (1.0);
        writePng (*editor, outDir.getChildFile ("audiocolor_delta_small.png"));
        editor->setSize (1360, 840);
        // regression: the bit-depth delta at every word length, scope zoom from 0 to +96 dB
        // (an int LSB-grid counter used to overflow at 25-32 bits and hang the window)
        for (int b : { 8, 24, 25, 28, 31, 32 })
        {
            setParam (proc, ParamIDs::bitDepth, (float) b);
            for (float zoom : { 0.0f, 48.0f, 96.0f })
            {
                setParam (proc, ParamIDs::deltaGain, zoom);
                run (0.15);
            }
        }
        std::printf ("bit-depth delta at 8-32 bits: window kept painting\n");
        setParam (proc, ParamIDs::bitDepth, 16.0f);
        // the phase offset's delta, on the analyzer page (magenta frame + badge show that a delta plays)
        editor->getDeltaPanel().clearHeld();
        setParam (proc, ParamIDs::deltaStage, (float) AudioColorProcessor::deltaPhase);
        setParam (proc, ParamIDs::phaseRotate, 90.0f);
        setParam (proc, ParamIDs::deltaGain, 0.0f);
        run (1.5);
        writePng (*editor, outDir.getChildFile ("audiocolor_delta_phase.png"));
        proc.uiState.setProperty (ui::page, 0, nullptr);
        run (1.0);
        writePng (*editor, outDir.getChildFile ("audiocolor_delta_analyzer.png"));
        proc.uiState.setProperty (ui::page, 1, nullptr);
        setParam (proc, ParamIDs::deltaStage, 0.0f);
        setParam (proc, ParamIDs::bitsOn, 0.0f);
        setParam (proc, ParamIDs::ditherShape, 0.0f);

        for (auto id : { ParamIDs::phaseRotate, ParamIDs::invertR, ParamIDs::gain, ParamIDs::gainMatch, ParamIDs::dcFilter })
            setParam (proc, id, 0.0f);
        setParam (proc, ParamIDs::phaseTarget, 0.0f);
        setParam (proc, ParamIDs::widthBands, 4.0f);
        for (int b = 0; b < 6; ++b)
            setParam (proc, ParamIDs::width (b), 100.0f);
        proc.uiState.setProperty (ui::page, 0, nullptr);

        // Add-reference dialog: streaming link, then an audio file dropped on it
        {
            auto& dlg = editor->getReferenceDialog();
            dlg.open ("Opium sound", { "Rage", "Digicore", "Trap Metal", "Psycore", "Psybient" });
            dlg.showSource (0);
            dlg.setLinkText ("https://open.spotify.com/track/4cOdK2wGLETKBW3PvgPWqT?si=1a2b3c4d");
            coach::links::Metadata md;
            md.title = "Demo Song";
            md.artist = "Demo Artist";
            md.ok = true;
            dlg.applyMetadataForTesting (md);
            run (0.2);
            writePng (*editor, outDir.getChildFile ("audiocolor_reference_link.png"));

            // the official preview, with the network answered here (AUDIOCOLOR_TEST_MP3, else a synthetic WAV)
            {
                juce::MemoryBlock audio;
                const auto mp3 = juce::File (juce::SystemStats::getEnvironmentVariable ("AUDIOCOLOR_TEST_MP3", {}));
                if (mp3.existsAsFile())
                    mp3.loadFileAsData (audio);
                else
                {
                    SyntheticTrack song;
                    song.fs = 44100.0;
                    const int len = (int) (song.fs * 30.0);
                    juce::AudioBuffer<float> b (2, len);
                    song.render (b.getWritePointer (0), b.getWritePointer (1), len);
                    juce::WavAudioFormat format; // the writer owns the stream, which writes into 'audio'
                    std::unique_ptr<juce::AudioFormatWriter> writer (format.createWriterFor (new juce::MemoryOutputStream (audio, false),
                                                                                             song.fs, 2, 16, {}, 0));
                    if (writer != nullptr)
                        writer->writeFromAudioSampleBuffer (b, 0, len);
                }
                coach::ReferenceSession::fetchHookForTesting() = [audio] (const juce::String& url, juce::MemoryBlock& body)
                {
                    if (url.contains ("open.spotify.com/track/"))
                    {
                        const juce::String page = R"(<meta property="og:title" content="Demo Song"/><meta name="music:musician_description" content="Demo Artist"/>)"
                                                  R"(<meta property="og:audio" content="https://p.scdn.co/mp3-preview/demo"/><meta name="music:duration" content="187"/>)";
                        body.replaceAll (page.toRawUTF8(), page.getNumBytesAsUTF8());
                        return true;
                    }
                    if (url == "https://p.scdn.co/mp3-preview/demo")
                    {
                        body = audio;
                        return true;
                    }
                    return false;
                };
                proc.referenceSession.startPreview (coach::links::parseLink ("https://open.spotify.com/track/4cOdK2wGLETKBW3PvgPWqT"), {}, {});
                for (int i = 0; i < 400 && proc.referenceSession.isBusy(); ++i)
                    juce::Thread::sleep (25);
                dlg.pollForTesting();
                run (0.3);
                writePng (*editor, outDir.getChildFile ("audiocolor_reference_preview.png"));
                std::printf ("reference preview: %s\n", proc.referenceSession.getStatus().toRawUTF8());
                coach::ReferenceSession::fetchHookForTesting() = nullptr;
            }

            const auto wav = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("Demo Artist - Demo Song.wav");
            wav.deleteFile();
            {
                SyntheticTrack song;
                song.fs = 44100.0;
                const int len = (int) (song.fs * 40.0);
                juce::AudioBuffer<float> b (2, len);
                song.render (b.getWritePointer (0), b.getWritePointer (1), len);
                juce::WavAudioFormat format;
                std::unique_ptr<juce::AudioFormatWriter> writer (format.createWriterFor (new juce::FileOutputStream (wav), song.fs, 2, 24, {}, 0));
                if (writer != nullptr)
                    writer->writeFromAudioSampleBuffer (b, 0, len);
            }
            dlg.filesDropped ({ wav.getFullPathName() }, 0, 0);
            for (int i = 0; i < 400 && proc.referenceSession.isBusy(); ++i)
                juce::Thread::sleep (25);
            dlg.pollForTesting();
            run (0.2);
            writePng (*editor, outDir.getChildFile ("audiocolor_reference_file.png"));
            std::printf ("reference file analysis: %s\n", proc.referenceSession.getStatus().toRawUTF8());
            dlg.close();
            wav.deleteFile();
        }

        // Compact window size
        setParam (proc, ParamIDs::srcOn, 0.0f);
        setParam (proc, ParamIDs::bitsOn, 0.0f);
        setParam (proc, ParamIDs::solo (1), 0.0f);
        proc.uiState.setProperty (ui::viewMode, (int) ui::viewStereo, nullptr);
        proc.uiState.setProperty (ui::scopeWindowMs, 25.0, nullptr);
        editor->setSize (1100, 680);
        run (2.0);
        writePng (*editor, outDir.getChildFile ("audiocolor_small.png"));

        // ---- concurrency stress: audio on its own thread, editor timer + painting on this one ----
        {
            std::atomic<bool> running { true };
            std::atomic<int> blocks { 0 };
            std::thread audio ([&]
            {
                SyntheticTrack t2;
                juce::AudioBuffer<float> b (2, block);
                juce::MidiBuffer m;
                while (running.load())
                {
                    t2.render (b.getWritePointer (0), b.getWritePointer (1), block);
                    proc.processBlock (b, m);
                    ++blocks;
                    std::this_thread::sleep_for (std::chrono::microseconds (10600));
                }
            });

            juce::Random rng (3);
            for (int i = 0; i < 40; ++i)
            {
                juce::MessageManager::getInstance()->runDispatchLoopUntil (50); // editor timer fires here
                proc.uiState.setProperty (ui::viewMode, rng.nextInt (ui::numViewModes), nullptr);
                setParam (proc, ParamIDs::srcOn, rng.nextBool() ? 1.0f : 0.0f);
                setParam (proc, ParamIDs::srcRate, (float) std::exp (rng.nextDouble() * std::log (192000.0)));
                setParam (proc, ParamIDs::bitsOn, rng.nextBool() ? 1.0f : 0.0f);
                setParam (proc, ParamIDs::numBands, (float) (1 + rng.nextInt (6)));
                setParam (proc, ParamIDs::solo (rng.nextInt (6)), rng.nextBool() ? 1.0f : 0.0f);
                proc.uiState.setProperty (ui::fftOrder, 11 + rng.nextInt (5), nullptr);
                proc.uiState.setProperty (ui::page, rng.nextInt (2), nullptr);
                setParam (proc, ParamIDs::widthBands, (float) (1 + rng.nextInt (6)));
                setParam (proc, ParamIDs::width (rng.nextInt (6)), (float) rng.nextInt (201));
                setParam (proc, ParamIDs::widthXover (rng.nextInt (5)), 20.0f * std::pow (1000.0f, rng.nextFloat()));
                setParam (proc, ParamIDs::phaseRotate, (float) rng.nextInt (361));
                setParam (proc, ParamIDs::utilBypass, rng.nextInt (4) == 0 ? 1.0f : 0.0f);
                setParam (proc, ParamIDs::deltaStage, (float) rng.nextInt (AudioColorProcessor::numDeltaTargets));
                setParam (proc, ParamIDs::deltaGain, (float) rng.nextInt (97));
                setParam (proc, ParamIDs::ditherShape, (float) rng.nextInt (ml::BitDepthPreview::numShapes));
                setParam (proc, ParamIDs::dither, rng.nextBool() ? 1.0f : 0.0f);
                setParam (proc, ParamIDs::bitDepth, 1.0f + 31.0f * rng.nextFloat());
                setParam (proc, ParamIDs::gainMatch, rng.nextBool() ? 1.0f : 0.0f);
                setParam (proc, ParamIDs::dcFilter, rng.nextBool() ? 1.0f : 0.0f);
                setParam (proc, ParamIDs::dcOffset, rng.nextFloat() * 2.0f - 1.0f);
                proc.setListeningToReference (rng.nextBool());
                proc.getReferencePlayer().setMode (rng.nextInt (coach::ReferencePlayer::numModes));
                proc.setReferenceMatch (rng.nextBool());
                proc.uiState.setProperty (ui::bassView, rng.nextInt (3), nullptr);
                proc.uiState.setProperty (ui::bassGear, rng.nextInt ((int) coach::gearList().size()), nullptr);
                if (i % 10 == 3)
                    proc.getReferencePlayer().unload();       // swap the track while the audio thread plays it
                if (i % 10 == 6)
                    proc.getReferencePlayer().load (abWav);
                if (i % 5 == 0)
                    editor->getDeltaPanel().holdCurrent();
                if (i % 8 == 0)
                    proc.requestReset();
                editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f); // paint everything
            }
            running = false;
            audio.join();
            std::printf ("concurrency stress: %d audio blocks processed while the editor ran 40 randomised UI cycles\n", blocks.load());
        }

        // ---- hover help, live: a real window, the pointer moved by the X server ----
        {
            openOnScreen (*editor);
            auto& mm = *juce::MessageManager::getInstance();
            auto pump = [&mm] (int ms) { mm.runDispatchLoopUntil (ms); };
            pump (600);

            auto& view = editor->getView();
            auto& bubble = view.getHelpBubble();
            auto& window = view.getHelpWindow();
            int failures = 0;

            // A test machine without a graphics card can need a quarter of a second for one picture (GitHub's
            // Intel Macs do, some days). What takes a moment gets eight times as long there.
            const auto clock = [] { return juce::Time::getMillisecondCounterHiRes(); };
            double pictureMs = clock();
            for (int i = 0; i < 10; ++i)
            {
                editor->repaint();
                pump (16);
            }
            pictureMs = 0.1 * (clock() - pictureMs);
            const bool slowMachine = pictureMs > 100.0;
            std::printf ("      this machine needs %.0f ms for a picture of the whole window%s\n", pictureMs, slowMachine ? ": more patience" : "");
            auto until = [&pump, clock, slowMachine] (int ms, auto&& happened)
            {
                const double end = clock() + (slowMachine ? 8 * ms : ms);
                while (! happened() && clock() < end)
                    pump (10);
                return happened();
            };
            auto expect = [&failures] (bool ok, const char* what)
            {
                std::printf ("%s  live help: %s\n", verdict (ok), what);
                failures += ok ? 0 : 1;
            };
            auto findTagged = [&view] (const char* id)
            {
                juce::Component* found = nullptr;
                std::function<void (juce::Component&)> search = [&] (juce::Component& c)
                {
                    if (! c.isVisible())
                        return;
                    if (found == nullptr && c.getProperties()["help"].toString() == id)
                        found = &c;
                    for (auto* child : c.getChildren())
                        search (*child);
                };
                search (view);
                return found;
            };
            // mouse events go in through the window's peer, exactly as the OS layer feeds them; the
            // OS pointer is moved along so live position queries agree
            double pointerMoved = 0.0; // when the real one was
            auto mouseEvent = [&editor, &pump, &pointerMoved, clock] (juce::Point<int> screen, juce::ModifierKeys mods)
            {
               #if JUCE_WINDOWS || JUCE_MAC
                // moving the real pointer makes Windows and macOS send a move without the button,
                // which ends a drag made of injected events (a real drag holds the button): move it
                // only when no button is held, and give that event the time to arrive before the button goes down
                if (mods.isAnyMouseButtonDown())
                {
                    if (const double since = clock() - pointerMoved; since < 100.0)
                    {
                        const auto keys = juce::ModifierKeys::currentModifiers;
                        pump ((int) (101.0 - since));
                        juce::ModifierKeys::currentModifiers = keys;
                        pointerMoved = 0.0;
                    }
                }
                else
               #endif
                {
                    juce::Desktop::setMousePosition (screen);
                    pointerMoved = clock();
                }
                if (auto* peer = editor->getPeer())
                    peer->handleMouseEvent (juce::MouseInputSource::InputSourceType::mouse, peer->globalToLocal (screen.toFloat()), mods,
                                            juce::MouseInputSource::defaultPressure, juce::MouseInputSource::defaultOrientation,
                                            juce::Time::currentTimeMillis());
            };
            auto moveTo = [&] (juce::Point<int> screen) { mouseEvent (screen, juce::ModifierKeys()); };
            auto clickAt = [&] (juce::Point<int> screen, int heldMs = 40)
            {
                mouseEvent (screen, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier));
                pump (heldMs);
                mouseEvent (screen, juce::ModifierKeys());
            };
            auto screenCentre = [] (juce::Component& c) { return c.localPointToGlobal (c.getLocalBounds().getCentre()); };

            proc.uiState.setProperty (ui::page, 0, nullptr);
            pump (300);
            if (auto* trig = findTagged ("scope.trigger"))
            {
                moveTo (view.localPointToGlobal (juce::Point<int> (80, 22))); // the logo first: no control, no bubble
                pump (1200);
                moveTo (screenCentre (*trig));
                const auto rested = juce::Time::getMillisecondCounterHiRes();
                pump (200);
                // (a busy test machine can take longer over those 200 ms than the 550 ms the bubble waits)
                expect (! bubble.isVisible() || juce::Time::getMillisecondCounterHiRes() - rested > 500.0,
                        "no bubble before the mouse has rested");
                until (700, [&] { return bubble.isVisible(); });
                expect (bubble.isVisible() && bubble.getText().contains ("zero crossings"), "bubble on TRIGGER after a short rest");
                expect (bubble.getEntry() != nullptr && juce::String (bubble.getEntry()->id) == "scope.trigger", "it links the trigger explanation");

                // travel onto the bubble: it stays
                const auto onBubble = bubble.localPointToGlobal (bubble.getLocalBounds().getCentre());
                moveTo ((screenCentre (*trig) + onBubble) / 2);
                pump (120);
                moveTo (onBubble);
                pump (500);
                expect (bubble.isVisible(), "bubble stays while the mouse is on it");

                // click on it: the detailed window
                clickAt (onBubble);
                until (100, [&] { return window.isOpen() && ! bubble.isVisible(); });
                expect (window.isOpen() && window.getEntry() != nullptr && juce::String (window.getEntry()->id) == "scope.trigger",
                        "a click opens HOW IT WORKS for that control");
                expect (! bubble.isVisible(), "the bubble hides behind the window");
                window.keyPressed (juce::KeyPress (juce::KeyPress::escapeKey));
                until (100, [&] { return ! window.isOpen(); });
                expect (! window.isOpen(), "Esc closes the window");
                view.openHelp ("lufs");
                pump (100);
                clickAt (view.localPointToGlobal (juce::Point<int> (30, 30)));
                until (100, [&] { return ! window.isOpen(); });
                expect (! window.isOpen(), "a click outside the card closes the window");

                // away from every control: the bubble goes
                moveTo (view.localPointToGlobal (juce::Point<int> (470, 24)));
                pump (150);
                moveTo (view.localPointToGlobal (juce::Point<int> (80, 22))); // the logo: no control there
                pump (150);
                until (850, [&] { return ! bubble.isVisible(); });
                expect (! bubble.isVisible(), "bubble gone once the mouse leaves");

                moveTo (screenCentre (*trig));
                until (900, [&] { return bubble.isVisible(); });
                expect (bubble.isVisible(), "bubble back on TRIGGER");

                // a slow click counts, too (JUCE calls everything over 0.3 s a long press, not a click)
                const auto onBubbleAgain = bubble.localPointToGlobal (bubble.getLocalBounds().getCentre());
                moveTo ((screenCentre (*trig) + onBubbleAgain) / 2);
                pump (120);
                moveTo (onBubbleAgain);
                pump (300);
                clickAt (onBubbleAgain, 500);
                until (100, [&] { return window.isOpen(); });
                expect (window.isOpen(), "a slow click on the bubble opens HOW IT WORKS as well");
                window.close();
                if (auto* chain = findTagged ("chain"))
                {
                    moveTo (screenCentre (*chain));
                    pump (50);
                    clickAt (screenCentre (*chain), 500);
                    until (200, [&] { return (int) proc.uiState.getProperty (ui::page, 0) == 1; });
                    expect ((int) proc.uiState.getProperty (ui::page, 0) == 1, "a slow click on SIGNAL CHAIN opens the Utility page");
                    proc.uiState.setProperty (ui::page, 0, nullptr);
                    pump (300);
                }
                moveTo (view.localPointToGlobal (juce::Point<int> (80, 22)));
                pump (900);
                moveTo (screenCentre (*trig));
                until (900, [&] { return bubble.isVisible(); });

                // clicking a control hides it until the mouse moves on
                auto* trigButton = dynamic_cast<juce::Button*> (trig);
                const bool triggerWas = trigButton != nullptr && trigButton->getToggleState();
                clickAt (screenCentre (*trig));
                pump (400);
                until (100, [&] { return ! bubble.isVisible() && trigButton != nullptr && trigButton->getToggleState() != triggerWas; });
                expect (! bubble.isVisible(), "a click on the control hides the bubble");
                expect (trigButton != nullptr && trigButton->getToggleState() != triggerWas, "the click still reaches the control");
                clickAt (screenCentre (*trig)); // back as it was
                pump (100);
            }

            // a readout inside a panel: the panel says which explanation
            juce::Component* loudnessPanel = nullptr;
            std::function<void (juce::Component&)> findLoudness = [&] (juce::Component& c)
            {
                if (dynamic_cast<LoudnessPanel*> (&c) != nullptr && c.isVisible())
                    loudnessPanel = &c;
                for (auto* child : c.getChildren())
                    findLoudness (*child);
            };
            findLoudness (view);
            if (auto* src = dynamic_cast<help::Source*> (loudnessPanel))
            {
                juce::Point<int> lraPoint, corrPoint;
                for (int y = 0; y < loudnessPanel->getHeight(); y += 2)
                {
                    const auto id = src->getHelpId ({ loudnessPanel->getWidth() / 2, y });
                    if (id == "lra" && lraPoint.isOrigin())
                        lraPoint = { loudnessPanel->getWidth() / 2, y + 4 };
                    if (id == "correlation" && corrPoint.isOrigin())
                        corrPoint = { loudnessPanel->getWidth() / 2, y + 8 };
                }
                moveTo (loudnessPanel->localPointToGlobal (lraPoint));
                pump (300);
                moveTo (loudnessPanel->localPointToGlobal (lraPoint) + juce::Point<int> (3, 0));
                auto explains = [&bubble] (const char* id)
                {
                    return bubble.isVisible() && bubble.getEntry() != nullptr && juce::String (bubble.getEntry()->id) == id;
                };
                expect (until (900, [&] { return explains ("lra"); }), "the LRA readout explains LRA");
                moveTo (loudnessPanel->localPointToGlobal (corrPoint));
                expect (until (900, [&] { return explains ("correlation"); }), "moving to the correlation meter switches the explanation");
            }
            moveTo ({ 2000, 2000 });
            pump (800);
            bool slowDisplay = slowMachine;
            // ---- crossover drags, live: no lag, knobs stay put, glides land without overshoot ----
            {
                auto findType = [&view] (auto* typeTag)
                {
                    using T = std::remove_pointer_t<decltype (typeTag)>;
                    T* found = nullptr;
                    std::function<void (juce::Component&)> search = [&] (juce::Component& c)
                    {
                        if (auto* t = dynamic_cast<T*> (&c); t != nullptr && c.isShowing())
                            found = t;
                        for (auto* child : c.getChildren())
                            search (*child);
                    };
                    search (view);
                    return found;
                };
                auto dragTest = [&] (juce::Component& panel, std::function<juce::Point<float> (int)> lineAt, const juce::String& id,
                                     const char* name, std::function<std::vector<juce::Rectangle<int>>()> knobBounds)
                {
                    // (the page has just changed: on a slow machine its lines are still gliding into place)
                    float settling = lineAt (1).x;
                    for (int wait = 0; wait < 20; ++wait)
                    {
                        pump (250);
                        if (std::abs (lineAt (1).x - settling) < 0.01f)
                            break;
                        settling = lineAt (1).x;
                    }
                    const auto knobsBefore = knobBounds();
                    const auto start = lineAt (1);
                    const auto startScreen = panel.localPointToGlobal (start.roundToInt());
                    moveTo (startScreen);
                    pump (60);
                    {
                        auto* under = editor->getComponentAt (editor->getLocalPoint (nullptr, startScreen));
                        std::printf ("      %s: line at (%.1f, %.1f) local, screen (%d, %d), under the pointer: %s\n", name, start.x, start.y,
                                     startScreen.x, startScreen.y,
                                     under == nullptr ? "nothing" : (under == &panel ? "the panel" : typeid (*under).name()));
                    }
                    auto draggingNow = [&panel]
                    {
                        if (auto* w = dynamic_cast<WidthPanel*> (&panel)) return w->getDraggingForTesting();
                        if (auto* v = dynamic_cast<SpectrumView*> (&panel)) return v->getDraggingForTesting();
                        return -2;
                    };
                    auto* param = proc.apvts.getParameter (id);
                    const float parked = param->getValue();
                    float worstLag = 0.0f;
                    // 120 px to the right, a frame at a time (in the panel's own pixels: further, and the line
                    // stops at its neighbour)
                    const float zoom = (float) editor->getWidth() / (float) view.getWidth();
                    auto pointerAt = [&] (int step) { return startScreen + juce::Point<int> (juce::roundToInt ((float) step * 5.0f * zoom), 0); };
                    for (int round = 0; round < 4; ++round)
                    {
                        for (int attempt = 0; attempt < 5; ++attempt)
                        {
                            mouseEvent (startScreen, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier));
                            pump (30);
                            if (draggingNow() >= 0)
                                break;
                            // a late mouse event of the OS's own (no button held) has ended the press, or a slow
                            // window server doesn't know the window yet
                            mouseEvent (startScreen, juce::ModifierKeys());
                            pump (200);
                        }
                        std::printf ("      %s: after the press, dragging line %d\n", name, draggingNow());
                        bool lost = false;
                        worstLag = 0.0f;
                        for (int step = 1; step <= 24; ++step)
                        {
                            const auto p = pointerAt (step);
                            mouseEvent (p, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier));
                            pump (17);
                            const float shown = panel.localPointToGlobal (lineAt (1)).x;
                            worstLag = juce::jmax (worstLag, std::abs (shown - (float) p.x));
                            lost = lost || draggingNow() < 0;
                            if (step == 1 || step == 24)
                                std::printf ("      %s step %d: pointer %d, line %.1f, dragging %d\n", name, step, p.x, shown, draggingNow());
                        }
                        mouseEvent (pointerAt (24), juce::ModifierKeys());
                        pump (60);
                        if (! lost)
                            break;
                        // that late event came in the middle of the drag and let the line go: once more
                        std::printf ("      %s: the system's own mouse event ended the drag, again\n", name);
                        param->setValueNotifyingHost (parked);
                        pump (600);
                    }
                    std::printf ("      %s drag: worst distance line - pointer %.2f px\n", name, worstLag);
                    expect (worstLag <= 1.0f, (juce::String (name) + ": the dragged line follows the pointer exactly").toRawUTF8());
                    expect (knobBounds() == knobsBefore, (juce::String (name) + ": no knob moves while a crossover is dragged").toRawUTF8());

                    // automation-style jump: a smooth glide, no overshoot, settled in a quarter second
                    const float before = lineAt (1).x;
                    param->setValueNotifyingHost (param->convertTo0to1 (param->convertFrom0to1 (param->getValue()) * 2.0f));
                    float last = before, target = 0.0f;
                    bool monotonic = true;
                    std::vector<float> xs;
                    int refreshes = 0; // of the display meanwhile
                    double lookEvery = clock();
                    {
                        const juce::VBlankAttachment count (&panel, [&refreshes] { ++refreshes; });
                        for (int f = 0; f < 18; ++f)
                        {
                            pump (16);
                            xs.push_back (lineAt (1).x);
                        }
                    }
                    lookEvery = (clock() - lookEvery) / 18.0;
                    target = xs.back();
                    for (auto x : xs)
                    {
                        monotonic = monotonic && x >= last - 0.01f && x <= target + 0.01f;
                        last = x;
                    }
                    int frames = 0;
                    for (auto x : xs)
                        frames += std::abs (x - target) > 0.5f ? 1 : 0;
                    // the glide takes 0.15 s and advances on the display's frames: where the display delivers
                    // only a few, or looking 18 times takes seconds, it can't be seen frame by frame - only
                    // that it is monotonic and lands
                    const bool fewFrames = refreshes < 8 || lookEvery > 45.0;
                    slowDisplay = slowDisplay || fewFrames;
                    std::printf ("      %s glide: %.1f -> %.1f px, %d frames to settle, %d refreshes of the display, a look every %.0f ms%s\n",
                                 name, before, target, frames, refreshes, lookEvery, fewFrames ? " (too slow to see the glide itself)" : "");
                    expect (monotonic && target > before + 10.0f && (frames >= 2 || fewFrames) && frames <= 15,
                            (juce::String (name) + ": a jump glides there smoothly, without overshoot").toRawUTF8());
                };

                // a known layout first (earlier sections leave random settings behind)
                auto setP = [&proc] (const juce::String& id, float v)
                {
                    if (auto* p = proc.apvts.getParameter (id))
                        p->setValueNotifyingHost (p->convertTo0to1 (v));
                };
                const float widthXo[] = { 120.0f, 600.0f, 3000.0f, 8000.0f, 14000.0f }, bandXo[] = { 60.0f, 200.0f, 800.0f, 3000.0f, 9000.0f };
                for (int k = 0; k < 5; ++k)
                {
                    setP (ParamIDs::widthXover (k), widthXo[k]);
                    setP (ParamIDs::xover (k), bandXo[k]);
                }
                setP (ParamIDs::widthBands, 4.0f);
                setP (ParamIDs::numBands, 6.0f);

                proc.uiState.setProperty (ui::page, 1, nullptr);
                pump (500);
                if (auto* width = findType ((WidthPanel*) nullptr))
                    dragTest (*width, [width] (int k) { return width->crossoverPointForTesting (k); }, ParamIDs::widthXover (1),
                              "WIDTH", [width]
                              {
                                  std::vector<juce::Rectangle<int>> r;
                                  for (auto* c : width->getChildren())
                                      if (dynamic_cast<juce::Slider*> (c) != nullptr && c->isVisible())
                                          r.push_back (c->getBounds());
                                  return r;
                              });
                else
                    expect (false, "width panel found");

                proc.uiState.setProperty (ui::page, 0, nullptr);
                pump (500);
                if (auto* spec = findType ((SpectrumView*) nullptr))
                    dragTest (*spec, [spec] (int k) { return spec->crossoverPointForTesting (k); }, ParamIDs::xover (1),
                              "SPECTRUM", [] { return std::vector<juce::Rectangle<int>>(); });
                else
                    expect (false, "spectrum found");
            }

            // ---- the pitch: turned with the mouse, the wheel and a trackpad ----
            {
                auto raw = [&proc] (const juce::String& id) { return proc.apvts.getRawParameterValue (id)->load(); };
                auto set = [&proc] (const juce::String& id, float v)
                {
                    if (auto* p = proc.apvts.getParameter (id))
                        p->setValueNotifyingHost (p->convertTo0to1 (v));
                };
                set (ParamIDs::pitch, 0.0f);
                set (ParamIDs::pitchCents, 0.0f);
                set (ParamIDs::pitchOn, 0.0f);
                set (ParamIDs::pitchMode, (float) ml::PitchShifter::modern);
                proc.uiState.setProperty (ui::page, 1, nullptr);
                pump (300);
                PitchKnob *knob = nullptr, *cents = nullptr;
                juce::Button* vocal = nullptr;
                std::function<void (juce::Component&)> search = [&] (juce::Component& c)
                {
                    if (auto* k = dynamic_cast<PitchKnob*> (&c); k != nullptr && c.isShowing())
                        (k->getMaximum() == 12.0 ? knob : cents) = k;
                    if (auto* b = dynamic_cast<juce::Button*> (&c); b != nullptr && c.isShowing() && b->getButtonText() == "VOCAL")
                        vocal = b;
                    for (auto* child : c.getChildren())
                        search (*child);
                };
                search (view);
                expect (knob != nullptr && cents != nullptr && vocal != nullptr, "pitch: semitones, cents and the algorithms are on the Utility page");
                if (knob != nullptr && cents != nullptr && vocal != nullptr)
                {
                    set (ParamIDs::pitch, 2.0f); // what automation does
                    pump (50);
                    expect (raw (ParamIDs::pitchOn) < 0.5f, "pitch: automation of the knob doesn't switch it on");
                    set (ParamIDs::pitch, 0.0f);
                    pump (50);

                    auto at = knob->localPointToGlobal (juce::Point<int> (knob->getWidth() / 2, (knob->getHeight() - 20) / 2));
                    auto drag = [&] (int up, int modifiers)
                    {
                        moveTo (at);
                        pump (30);
                        const juce::ModifierKeys held (juce::ModifierKeys::leftButtonModifier | modifiers);
                        juce::ModifierKeys::currentModifiers = held;
                        mouseEvent (at, held);
                        pump (20);
                        for (int i = 1; i <= 20; ++i)
                        {
                            juce::ModifierKeys::currentModifiers = held;
                            mouseEvent (at.translated (0, -up * i / 20), held);
                            pump (12);
                        }
                        mouseEvent (at.translated (0, -up), juce::ModifierKeys (modifiers));
                        juce::ModifierKeys::currentModifiers = juce::ModifierKeys();
                        pump (50);
                    };
                    drag (120, 0);
                    const float dragged = raw (ParamIDs::pitch);
                    std::printf ("      dragged up by 120 px: %+.2f st, switch %s, latency %d\n", (double) dragged, raw (ParamIDs::pitchOn) > 0.5f ? "on" : "off",
                                 proc.getLatencySamples());
                    expect (dragged >= 1.0f && dragged == std::round (dragged), "pitch: a drag goes in whole semitones");
                    expect (raw (ParamIDs::pitchOn) > 0.5f && proc.getLatencySamples() > 0, "pitch: turning the knob switches it on, and the host knows the delay");

                    auto wheel = [&] (float delta, int modifiers, int times = 1)
                    {
                        juce::ModifierKeys::currentModifiers = juce::ModifierKeys (modifiers);
                        juce::MouseWheelDetails d;
                        d.deltaX = 0.0f;
                        d.deltaY = delta;
                        d.isReversed = d.isInertial = false;
                        d.isSmooth = std::abs (delta) < 0.1f;
                        const auto now = juce::Time::currentTimeMillis();
                        if (auto* peer = editor->getPeer())
                            for (int i = 0; i < times; ++i)
                                peer->handleMouseWheel (juce::MouseInputSource::InputSourceType::mouse, peer->globalToLocal (at.toFloat()), now, d);
                        juce::ModifierKeys::currentModifiers = juce::ModifierKeys();
                        pump (15);
                    };
                    // one notch, as JUCE reports it on Windows and on Linux
                    constexpr float notchWindows = 60.0f / 256.0f, notchLinux = 50.0f / 256.0f;
                    set (ParamIDs::pitch, 0.0f);
                    moveTo (at);
                    pump (50);
                    juce::String notches;
                    bool everyNotch = true;
                    for (int i = 1; i <= 10; ++i)
                    {
                        wheel (notchWindows, 0);
                        everyNotch = everyNotch && raw (ParamIDs::pitch) == (float) i;
                        notches << raw (ParamIDs::pitch) << " ";
                    }
                    for (int i = 9; i >= 3; --i)
                    {
                        wheel (-notchLinux, 0);
                        everyNotch = everyNotch && raw (ParamIDs::pitch) == (float) i;
                        notches << raw (ParamIDs::pitch) << " ";
                    }
                    std::printf ("      wheel, notch by notch: %s\n", notches.toRawUTF8());
                    expect (everyNotch, "pitch: every notch of the wheel is a semitone, on Windows and on Linux");
                    set (ParamIDs::pitch, 3.0f);
                    pump (30);
                    wheel (notchWindows, 0, 2); // (some systems send an event twice)
                    const float up = raw (ParamIDs::pitch);
                    for (int i = 0; i < 9; ++i)
                        wheel (-0.02f, 0); // a trackpad: 0.9 of a notch
                    const float still = raw (ParamIDs::pitch);
                    for (int i = 0; i < 3; ++i)
                        wheel (-0.02f, 0);
                    const float down = raw (ParamIDs::pitch);
                    set (ParamIDs::pitch, 2.4f); // (typed, or left there by automation)
                    pump (30);
                    wheel (notchWindows, 0);
                    const float whole = raw (ParamIDs::pitch);
                    std::printf ("      wheel: 3 -> %.2f, trackpad %.2f then %.2f, from 2.4 to %.2f\n", (double) up, (double) still, (double) down, (double) whole);
                    expect (up == 4.0f && still == 4.0f && down == 3.0f, "pitch: an event that comes twice counts once, a trackpad's small steps add up");
                    expect (whole == 3.0f, "pitch: the wheel goes from 2.4 to 3, the next whole semitone");

                    // ---- cents ----
                    set (ParamIDs::pitch, 3.0f);
                    set (ParamIDs::pitchOn, 0.0f);
                    at = cents->localPointToGlobal (juce::Point<int> (cents->getWidth() / 2, (cents->getHeight() - 20) / 2));
                    moveTo (at);
                    pump (100);
                    for (int i = 0; i < 3; ++i)
                        wheel (notchWindows, 0);
                    const float three = raw (ParamIDs::pitchCents);
                    const bool switchedOn = raw (ParamIDs::pitchOn) > 0.5f;
                    wheel (-notchWindows, juce::ModifierKeys::shiftModifier);
                    wheel (-notchLinux, juce::ModifierKeys::shiftModifier);
                    const float tenths = raw (ParamIDs::pitchCents);
                    wheel (notchWindows, 0);
                    const float again = raw (ParamIDs::pitchCents);
                    std::printf ("      cents, wheel: 0 -> %.1f, twice down with Shift %.1f, up without %.1f\n", (double) three, (double) tenths, (double) again);
                    expect (three == 3.0f && std::abs (tenths - 2.8f) < 1.0e-4f && again == 3.0f, "pitch: a notch is a cent, with Shift a tenth of one");
                    expect (switchedOn, "pitch: the cents switch it on, too");
                    drag (60, 0);
                    const float turned = raw (ParamIDs::pitchCents);
                    drag (-60, juce::ModifierKeys::shiftModifier);
                    const float back = raw (ParamIDs::pitchCents);
                    std::printf ("      cents, dragged up by 60 px: 3 -> %.1f, down again with Shift: %.1f; together %.4f st\n", (double) turned, (double) back,
                                 (double) proc.getPitchSemitones());
                    expect (turned > 15.0f && turned < 40.0f && turned == std::round (turned), "pitch: a drag goes in whole cents");
                    expect (back < turned - 0.5f && back > turned - 5.0f, "pitch: ... with Shift in tenths, ten times finer");
                    expect (std::abs (proc.getPitchSemitones() - (3.0f + 0.01f * back)) < 1.0e-5f, "pitch: semitones and cents add up");
                    expect (cents->getTextFromValue (20.0) == "+20 ct" && cents->getTextFromValue (-7.5) == juce::String (juce::CharPointer_UTF8 ("\xe2\x88\x92" "7.5 ct"))
                            && cents->getValueFromText ("12,5") == 12.5 && std::abs (cents->getValueFromText ("-0.2 st") + 20.0) < 1.0e-9
                            && cents->getValueFromText ("250") == 100.0 && cents->getValueFromText ("a bit") == cents->getValue(),
                            "pitch: what the cents' box shows, and what can be typed into it");
                    cents->setValue (0.0, juce::sendNotificationSync);

                    clickAt (screenCentre (*vocal));
                    pump (100);
                    expect ((int) raw (ParamIDs::pitchMode) == ml::PitchShifter::vocal && vocal->getToggleState(), "pitch: a click picks the algorithm");
                    expect (knob->getTextFromValue (2.5) == "+2.50 st" && knob->getTextFromValue (-3.0) == juce::String (juce::CharPointer_UTF8 ("\xe2\x88\x92" "3 st"))
                            && knob->getValueFromText ("-2") == -2.0 && std::abs (knob->getValueFromText ("35 ct") - 0.35) < 1.0e-9 && knob->getValueFromText ("99") == 12.0,
                            "pitch: what the box shows, and what can be typed into it");

                    knob->setValue (0.0, juce::sendNotificationSync);
                    pump (50);
                    expect (raw (ParamIDs::pitchOn) > 0.5f, "pitch: back at 0 it stays on (the delay must not come and go with the knob)");
                    set (ParamIDs::pitchOn, 0.0f);
                    set (ParamIDs::pitchMode, (float) ml::PitchShifter::modern);
                    pump (100);
                    expect (proc.getLatencySamples() == 0, "pitch: switched off, the delay is gone");
                }

                // ---- Shift: ten times finer, on every knob and slider of the page ----
                std::vector<FineSlider*> sliders;
                std::function<void (juce::Component&)> collect = [&] (juce::Component& c)
                {
                    if (auto* f = dynamic_cast<FineSlider*> (&c); f != nullptr && c.isShowing() && c.isEnabled() && f != knob)
                        sliders.push_back (f);
                    for (auto* child : c.getChildren())
                        collect (*child);
                };
                collect (view);
                int asExpected = 0, wheelAsExpected = 0;
                for (auto* slider : sliders)
                {
                    const double before = slider->getValue(), middle = slider->proportionOfLengthToValue (0.5);
                    const bool rotary = slider->isRotary();
                    double moved[2] {}, turned[2] {};
                    bool good = false, goodWheel = false;
                    for (int attempt = 0; attempt < 3 && ! (good && goodWheel); ++attempt) // (the system's own mouse events can end a drag)
                    {
                        pump (attempt * 200);
                        for (int fine = 0; fine < 2; ++fine)
                        {
                            slider->setValue (middle, juce::sendNotificationSync);
                            pump (30);
                            // a knob is taken anywhere on it, a slider at its handle
                            const auto from = slider->localPointToGlobal (rotary ? juce::Point<int> (slider->getWidth() / 2, (slider->getHeight() - 20) / 2)
                                                                                 : juce::Point<int> (juce::roundToInt (slider->getPositionOfValue (middle)), slider->getHeight() / 2));
                            const juce::ModifierKeys held (juce::ModifierKeys::leftButtonModifier | (fine == 1 ? juce::ModifierKeys::shiftModifier : 0));
                            auto send = [&] (juce::Point<int> p, juce::ModifierKeys mods)
                            {
                                juce::ModifierKeys::currentModifiers = mods;
                                mouseEvent (p, mods);
                            };
                            send (from, juce::ModifierKeys());
                            pump (15);
                            send (from, held);
                            pump (15);
                            const double start = slider->valueToProportionOfLength (slider->getValue());
                            for (int i = 1; i <= 50; ++i) // slowly, a pixel at a time, like somebody who wants to be exact
                            {
                                if (slowDisplay && i % 10 != 0) // (minutes otherwise)
                                    continue;
                                send (from.translated (rotary ? 0 : i, rotary ? -i : 0), held);
                                pump (2);
                            }
                            moved[fine] = slider->valueToProportionOfLength (slider->getValue()) - start;
                            send (from.translated (rotary ? 0 : 50, rotary ? -50 : 0), juce::ModifierKeys());
                            pump (20);

                            // ... and the wheel, three notches
                            slider->setValue (middle, juce::sendNotificationSync);
                            pump (20);
                            const double wheelStart = slider->valueToProportionOfLength (slider->getValue());
                            for (int i = 0; i < 3; ++i)
                            {
                                juce::MouseWheelDetails d;
                                d.deltaX = 0.0f;
                                d.deltaY = 60.0f / 256.0f;
                                d.isReversed = d.isInertial = d.isSmooth = false;
                                juce::ModifierKeys::currentModifiers = juce::ModifierKeys (fine == 1 ? juce::ModifierKeys::shiftModifier : 0);
                                if (auto* peer = editor->getPeer())
                                    peer->handleMouseWheel (juce::MouseInputSource::InputSourceType::mouse, peer->globalToLocal (from.toFloat()), juce::Time::currentTimeMillis(), d);
                                juce::ModifierKeys::currentModifiers = juce::ModifierKeys();
                                pump (10);
                            }
                            turned[fine] = slider->valueToProportionOfLength (slider->getValue()) - wheelStart;
                        }
                        good = moved[0] > 0.03 && moved[1] > 0.05 * moved[0] && moved[1] < 0.15 * moved[0];
                        goodWheel = turned[0] > 0.01 && turned[1] > 0.05 * turned[0] && turned[1] < 0.2 * turned[0];
                    }
                    slider->setValue (before, juce::sendNotificationSync);
                    asExpected += good ? 1 : 0;
                    if (! good)
                        std::printf ("      %s slider from %g to %g: 50 px move it by %.1f %%, with Shift by %.2f %%\n", rotary ? "a round" : "a straight",
                                     slider->getMinimum(), slider->getMaximum(), 100.0 * moved[0], 100.0 * moved[1]);
                    wheelAsExpected += goodWheel ? 1 : 0;
                    if (! goodWheel)
                        std::printf ("      %s slider from %g to %g: three notches move it by %.1f %%, with Shift by %.2f %%\n", rotary ? "a round" : "a straight",
                                     slider->getMinimum(), slider->getMaximum(), 100.0 * turned[0], 100.0 * turned[1]);
                }
                expect (sliders.size() >= 9 && asExpected == (int) sliders.size(),
                        ("Shift moves every knob and slider of the page a tenth as far (" + juce::String (asExpected) + " of " + juce::String ((int) sliders.size()) + ")").toRawUTF8());
                expect (wheelAsExpected == (int) sliders.size(),
                        ("... with the wheel, too (" + juce::String (wheelAsExpected) + " of " + juce::String ((int) sliders.size()) + ")").toRawUTF8());
                proc.uiState.setProperty (ui::page, 0, nullptr);
                pump (200);
            }

            // ---- 1.5.2: the oscilloscope at its new defaults (2 s window, 240 Hz) ----
            {
                proc.uiState.setProperty (ui::page, 0, nullptr);
                proc.uiState.setProperty (ui::scopeWindowMs, 2000.0, nullptr);
                proc.uiState.setProperty (ui::scopeRefreshHz, 240.0, nullptr);
                proc.uiState.setProperty (ui::scopeFreeze, false, nullptr);
                proc.uiState.setProperty (ui::scopeZoom, 1.0, nullptr);
                proc.uiState.setProperty (ui::viewMode, 0, nullptr);
                moveTo (view.localPointToGlobal (juce::Point<int> (80, 22))); // the logo: no help bubble may fade in over the scope
                until (900, [&] { return ! bubble.isVisible(); });
                play (block * 8);
                pump (300);
                ScopeView* sc = nullptr;
                std::function<void (juce::Component&)> findScope = [&] (juce::Component& c)
                {
                    if (auto* t = dynamic_cast<ScopeView*> (&c); t != nullptr && c.isShowing())
                        sc = t;
                    for (auto* child : c.getChildren())
                        findScope (*child);
                };
                findScope (view);
                if (sc != nullptr)
                {
                    // nothing new arrives (a stopped transport, or the gaps between host blocks): the
                    // picture would not change, so it is not taken again and not redrawn (once a slow
                    // machine has painted what was still waiting)
                    for (int wait = 0, last = -1; wait < 20 && last != sc->getPaintsSoFar(); ++wait)
                    {
                        last = sc->getPaintsSoFar();
                        pump (150);
                    }
                    const int s0 = sc->getSnapshotsSoFar(), p0 = sc->getPaintsSoFar();
                    pump (400);
                    const int idleSnaps = sc->getSnapshotsSoFar() - s0, idlePaints = sc->getPaintsSoFar() - p0;
                    std::printf ("      no new audio for 0.4 s: %d snapshots, %d repaints%s\n", idleSnaps, idlePaints,
                                 slowDisplay ? " (on a display this slow macOS redraws it along with its neighbours)" : "");
                    expect (idleSnaps <= 1 && (idlePaints <= 2 || slowDisplay), "oscilloscope: no new audio, no new snapshots or repaints");

                    // audio arriving in host-sized blocks (512 at 48 kHz, ~94 per second): one picture per block
                    const int s1 = sc->getSnapshotsSoFar();
                    const double t0 = juce::Time::getMillisecondCounterHiRes();
                    int fedBlocks = 0;
                    while (juce::Time::getMillisecondCounterHiRes() - t0 < 500.0)
                    {
                        play (block);
                        ++fedBlocks;
                        pump (10);
                    }
                    const int fedSnaps = sc->getSnapshotsSoFar() - s1;
                    std::printf ("      %d blocks fed in 0.5 s: %d snapshots\n", fedBlocks, fedSnaps);
                    expect (fedSnaps >= fedBlocks * 2 / 3 && fedSnaps <= fedBlocks + 2, "oscilloscope: it follows the audio, one snapshot per new block");

                    // frozen: the picture stays, but zoom still applies at once
                    proc.uiState.setProperty (ui::scopeFreeze, true, nullptr);
                    pump (300);
                    const int p1 = sc->getPaintsSoFar();
                    proc.uiState.setProperty (ui::scopeZoom, 4.0, nullptr);
                    pump (300);
                    expect (sc->getPaintsSoFar() > p1, "frozen oscilloscope: changing the zoom redraws it");
                    const int s2 = sc->getSnapshotsSoFar();
                    play (block * 4);
                    pump (300);
                    expect (sc->getSnapshotsSoFar() == s2, "frozen oscilloscope: new audio does not replace the frozen picture");
                    proc.uiState.setProperty (ui::scopeZoom, 1.0, nullptr);
                    proc.uiState.setProperty (ui::scopeFreeze, false, nullptr);
                    pump (200);

                    // cost of one 2 s picture: snapshot, then paint (each frame gets 200 new samples = 1/240 s)
                    juce::Image img (juce::Image::ARGB, juce::jmax (1, sc->getWidth()), juce::jmax (1, sc->getHeight()), true);
                    double t = juce::Time::getMillisecondCounterHiRes() * 0.001 + 10.0;
                    auto measure = [&] (double ms, double& snapMs, double& paintMs)
                    {
                        proc.uiState.setProperty (ui::scopeWindowMs, ms, nullptr);
                        // (the median: on a busy machine some of them wait for their turn in between)
                        constexpr int frames = 61;
                        std::vector<double> snaps, paints;
                        for (int k = 0; k < frames; ++k)
                        {
                            play (200);
                            t += 1.0 / 240.0;
                            const double a = juce::Time::getMillisecondCounterHiRes();
                            sc->refresh (t);
                            const double b = juce::Time::getMillisecondCounterHiRes();
                            juce::Graphics g (img);
                            sc->paintEntireComponent (g, false);
                            const double c = juce::Time::getMillisecondCounterHiRes();
                            snaps.push_back (b - a);
                            paints.push_back (c - b);
                        }
                        std::sort (snaps.begin(), snaps.end());
                        std::sort (paints.begin(), paints.end());
                        snapMs = snaps[frames / 2];
                        paintMs = paints[frames / 2];
                    };
                    double snapMs = 0.0, paintMs = 0.0, snap40 = 0.0, paint40 = 0.0;
                    measure (40.0, snap40, paint40);
                    measure (2000.0, snapMs, paintMs);
                    std::printf ("      scope %dx%d, per picture: 2000 ms window: snapshot %.2f ms, paint %.2f ms"
                                 "  (40 ms window: %.2f / %.2f ms)\n", sc->getWidth(), sc->getHeight(), snapMs, paintMs, snap40, paint40);
#if defined (__SANITIZE_ADDRESS__) || defined (__SANITIZE_THREAD__)
                    constexpr bool timed = false; // a checker build runs several times slower: report the cost only
#else
                    constexpr bool timed = true;
#endif
                    expect (! timed || snapMs < 2.0, timed ? "oscilloscope: a 2 s snapshot takes under 2 ms (240 per second fit)"
                                                           : "oscilloscope: cost reported only (checker build, several times slower)");
                }
                else
                    expect (false, "oscilloscope found");
            }

            // ---- 1.5.2: clicking the last band's S (or M) when all the others have it cancels them all ----
            {
                auto buttonsWithTip = [&view] (const juce::String& tipStart)
                {
                    std::vector<juce::Button*> found;
                    std::function<void (juce::Component&)> search = [&] (juce::Component& c)
                    {
                        if (auto* b = dynamic_cast<juce::Button*> (&c); b != nullptr && b->getTooltip().startsWith (tipStart))
                            found.push_back (b);
                        for (auto* child : c.getChildren())
                            search (*child);
                    };
                    search (view);
                    return found;
                };
                auto clickAll = [&] (const std::vector<juce::Button*>& buttons, int count)
                {
                    for (int b = 0; b < count && b < (int) buttons.size(); ++b)
                    {
                        buttons[(size_t) b]->triggerClick();
                        pump (30);
                    }
                };
                auto anyOn = [&proc] (juce::String (*id) (int))
                {
                    for (int b = 0; b < ml::BandSplitter::maxBands; ++b)
                        if (proc.apvts.getRawParameterValue (id (b))->load() > 0.5f)
                            return true;
                    return false;
                };
                proc.uiState.setProperty (ui::page, 0, nullptr);
                if (auto* nb = proc.apvts.getParameter (ParamIDs::numBands))
                    nb->setValueNotifyingHost (nb->convertTo0to1 (4.0f));
                for (int b = 0; b < ml::BandSplitter::maxBands; ++b) // start clean (earlier states soloed band 2)
                    for (auto id : { ParamIDs::solo (b), ParamIDs::mute (b), ParamIDs::widthSolo (b), ParamIDs::widthMute (b) })
                        if (auto* prm = proc.apvts.getParameter (id))
                            prm->setValueNotifyingHost (0.0f);
                pump (120);
                const auto solos = buttonsWithTip ("Solo this band"), mutes = buttonsWithTip ("Mute this band");
                clickAll (solos, 3);
                const bool threeStay = anyOn (ParamIDs::solo);
                clickAll (std::vector<juce::Button*> (solos.begin() + 3, solos.end()), 1);
                expect (solos.size() >= 4 && threeStay && ! anyOn (ParamIDs::solo),
                        "spectrum bands: 3 of 4 soloed stay; soloing the 4th cancels every solo");
                clickAll (mutes, 4);
                expect (mutes.size() >= 4 && ! anyOn (ParamIDs::mute), "spectrum bands: muting all 4 cancels every mute");

                proc.uiState.setProperty (ui::page, 1, nullptr);
                if (auto* wb = proc.apvts.getParameter (ParamIDs::widthBands))
                    wb->setValueNotifyingHost (wb->convertTo0to1 (3.0f));
                pump (150);
                const auto wSolos = buttonsWithTip ("Solo band "), wMutes = buttonsWithTip ("Mute band ");
                clickAll (wSolos, 3);
                expect (wSolos.size() >= 3 && ! anyOn (ParamIDs::widthSolo), "width bands: soloing all 3 cancels every solo");
                clickAll (wMutes, 2);
                const bool twoMuted = anyOn (ParamIDs::widthMute);
                clickAll (std::vector<juce::Button*> (wMutes.begin() + 2, wMutes.end()), 1);
                expect (twoMuted && ! anyOn (ParamIDs::widthMute), "width bands: 2 of 3 muted stay; muting the 3rd cancels every mute");
                if (auto* wb = proc.apvts.getParameter (ParamIDs::widthBands))
                    wb->setValueNotifyingHost (wb->convertTo0to1 (4.0f));
            }

            // ---- typed values (1.5.2 review): a decimal comma, an empty box or a word must never
            //      jump a control to an extreme (1,5 dB read as 15 dB; an empty BITS box gave 1 bit) ----
            {
                auto sliderWithTip = [&view] (const juce::String& tipStart)
                {
                    juce::Slider* found = nullptr;
                    std::function<void (juce::Component&)> search = [&] (juce::Component& c)
                    {
                        if (auto* s = dynamic_cast<juce::Slider*> (&c); s != nullptr && found == nullptr
                                                                         && s->getTooltip().startsWith (tipStart))
                            found = s;
                        for (auto* child : c.getChildren())
                            search (*child);
                    };
                    search (view);
                    return found;
                };
                struct Typed { const char* tip; double start; const char* text; double want; const char* what; };
                const Typed cases[] = {
                    { "Output gain", -3.0, "1,5", 1.5, "output gain '1,5' = +1.5 dB (decimal comma)" },
                    { "Output gain", -3.0, "-0,5 dB", -0.5, "output gain '-0,5 dB' = -0.5 dB" },
                    { "Output gain", -3.0, "", -3.0, "output gain: an empty box keeps -3 dB" },
                    { "Input gain", 6.0, "loud", 6.0, "input gain: a word keeps +6 dB" },
                    { "DC offset", 0.0, "1,5", 1.5, "DC offset '1,5' = 1.5 % (not 15 %)" },
                    { "Phase offset", 45.0, "-90", 270.0, "phase '-90' = 270 deg" },
                    { "Phase offset", 45.0, "", 45.0, "phase: an empty box keeps 45 deg" },
                    { "Stereo width of band 1", 100.0, "120,5", 120.5, "width '120,5' = 120.5 %" },
                    { "Word length", 16.0, "", 16.0, "bit depth: an empty box keeps 16 bit (was 1 bit: full-scale noise)" },
                    { "Word length", 16.0, "13,5", 13.5, "bit depth '13,5' = 13.5 bit (was 32)" },
                    { "Word length", 16.0, "-8", 8.0, "bit depth '-8' = 8 bit" },
                    { "Target sample rate", 48000.0, "44,1 kHz", 44100.0, "rate '44,1 kHz' = 44.1 kHz (was 44 kHz)" },
                    { "Target sample rate", 48000.0, "44,100", 44100.0, "rate '44,100' = 44.1 kHz" },
                    { "Target sample rate", 48000.0, "?", 48000.0, "rate: a word keeps 48 kHz (was 1 Hz)" },
                    { "Upper edge of the bass", 120.0, "0,15k", 150.0, "bass cutoff '0,15k' = 150 Hz" },
                    { "Upper edge of the bass", 120.0, "", 120.0, "bass cutoff: an empty box keeps 120 Hz (was 20 Hz)" },
                };
                for (const auto& c : cases)
                {
                    proc.uiState.setProperty (ui::page, juce::String (c.tip).startsWith ("Upper edge") ? 0 : 1, nullptr);
                    pump (120);
                    if (auto* s = sliderWithTip (c.tip))
                    {
                        s->setValue (c.start, juce::sendNotificationSync);
                        const double got = s->getValueFromText (c.text);
                        const bool ok = std::abs (got - c.want) <= 1.0e-6 * juce::jmax (1.0, std::abs (c.want));
                        if (! ok)
                            std::printf ("      typed '%s': got %.4f, want %.4f\n", c.text, got, c.want);
                        expect (ok, c.what);
                    }
                    else
                        expect (false, (juce::String ("slider found: ") + c.tip).toRawUTF8());
                }
            }
            std::printf ("live help: %d failure(s)\n", failures);
            editor->removeFromDesktop();
        }

        guiFailures += btests::run (outDir);

        proc.getReferencePlayer().unload();
        abWav.deleteFile();
        std::printf ("Integrated %.2f LUFS, LRA %.2f LU, TP %.2f dBTP\n", proc.getLoudness().getIntegrated(),
                     proc.getLoudness().getLoudnessRange(), proc.getTruePeakMaxDb());

        editorBase.reset();
        std::printf ("interface tests: %d failure(s)\n", guiFailures);
        setApplicationReturnValue (guiFailures == 0 ? 0 : 1);
        quit();
    }

    void shutdown() override {}
};

START_JUCE_APPLICATION (SnapshotApp)
