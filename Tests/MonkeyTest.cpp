// A monkey at the controls: thousands of random clicks, drags, wheel turns, keys, menu choices, dropped
// files, window sizes, reopened windows and reloaded sessions, while another thread streams audio and now
// and then changes the sample rate, the way a DAW does. Nothing may crash, hang or leave the audio broken.
// AudioColorSnapshot --monkey [events] [seed] [blocks between rate changes]; best run on a build with
// assertions (JUCE_FORCE_DEBUG=1) or a sanitizer.
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <atomic>
#include <thread>

namespace monkey
{
namespace
{
/** Buttons that leave the plug-in: file dialogs, the web browser, the file manager. */
bool leavesThePlugin (juce::Component& c)
{
    if (auto* b = dynamic_cast<juce::Button*> (&c))
        for (auto* text : { "LOAD", "CHOOSE FILE...", "OPEN SONG" })
            if (b->getButtonText() == text)
                return true;
    return false;
}

void collect (juce::Component& c, std::vector<juce::Component*>& out)
{
    if (! c.isVisible() || c.getWidth() < 2 || c.getHeight() < 2)
        return;
    if (c.isEnabled() && ! leavesThePlugin (c))
        out.push_back (&c);
    for (auto* child : c.getChildren())
        collect (*child, out);
}

juce::File writeSong (const juce::String& name, double fs, double seconds, int channels)
{
    const auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile (name);
    f.deleteFile();
    juce::AudioBuffer<float> b (channels, (int) (fs * seconds));
    for (int ch = 0; ch < channels; ++ch)
        for (int i = 0; i < b.getNumSamples(); ++i)
            b.setSample (ch, i, 0.3f * std::sin ((float) i * (0.02f + 0.01f * (float) ch)));
    juce::WavAudioFormat format;
    std::unique_ptr<juce::AudioFormatWriter> w (format.createWriterFor (new juce::FileOutputStream (f), fs, (unsigned) channels, 24, {}, 0));
    if (w != nullptr)
        w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
    return f;
}

/** Prints what JUCE logs, with the way there when one of its assertions fails (JUCE_LOG_ASSERTIONS=1). */
struct TracingLogger : juce::Logger
{
    TracingLogger()           { juce::Logger::setCurrentLogger (this); }
    ~TracingLogger() override { juce::Logger::setCurrentLogger (nullptr); }

    void logMessage (const juce::String& m) override
    {
        std::printf ("%s\n", m.toRawUTF8());
        if (m.contains ("Assertion"))
            std::printf ("%s\n", juce::SystemStats::getStackBacktrace().toRawUTF8());
        std::fflush (stdout);
    }
};
} // namespace

int run (int events, juce::int64 seed, int blocksPerRate)
{
    const TracingLogger logger;
    std::printf ("monkey: %d events, seed %lld\n", events, (long long) seed);
    std::fflush (stdout);
    juce::Random rng (seed);

    const auto temp = juce::File::getSpecialLocation (juce::File::tempDirectory);
    const auto libFile = temp.getChildFile ("audiocolor_monkey_references.xml");
    libFile.deleteFile();
    coach::ReferenceLibrary::fileOverride() = libFile;
    coach::ReferenceSession::fetchHookForTesting() = [] (const juce::String&, juce::MemoryBlock& body)
    {
        body.replaceAll ("<html>nothing here</html>", 25);
        return true;
    };
    const juce::File songs[] = { writeSong ("audiocolor_monkey_1.wav", 44100.0, 12.0, 2), writeSong ("audiocolor_monkey_2.wav", 96000.0, 9.0, 1),
                                 temp.getChildFile ("audiocolor_monkey_broken.wav") };
    songs[2].replaceWithText ("not audio");

    AudioColorProcessor proc;
    proc.setPlayConfigDetails (2, 2, 48000.0, 512);
    proc.prepareToPlay (48000.0, 512);

    // ---- the audio thread, with a DAW's habits ----
    std::atomic<bool> running { true };
    std::atomic<int> blocks { 0 }, broken { 0 };
    std::thread audio ([&]
    {
        juce::Random r (seed + 1);
        juce::AudioBuffer<float> b (2, 4096);
        juce::MidiBuffer midi;
        double phase = 0.0;
        int size = 512;
        while (running.load())
        {
            if (r.nextInt (blocksPerRate) == 0)
            {
                const double rates[] = { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 };
                const int sizes[] = { 32, 64, 256, 512, 1024, 2048 };
                size = sizes[r.nextInt (6)];
                proc.setNonRealtime (r.nextInt (6) == 0);
                proc.setPlayConfigDetails (2, 2, rates[r.nextInt (5)], size);
                proc.prepareToPlay (proc.getSampleRate(), size);
            }
            // automation lanes: a host writes them on the audio thread, now one knob, now many at once
            if (r.nextInt (12) == 0)
            {
                const auto& params = proc.getParameters();
                for (int k = r.nextInt (30) == 0 ? params.size() : 1; --k >= 0;)
                    if (auto* p = params[r.nextInt (params.size())]; p->isAutomatable())
                        p->setValueNotifyingHost (r.nextInt (6) == 0 ? p->getDefaultValue() : r.nextFloat());
            }
            const int n = 1 + r.nextInt (size);
            b.setSize (2, n, false, false, true);
            const bool silent = (blocks.load() / 600) % 4 == 3;
            for (int i = 0; i < n; ++i)
            {
                phase += 0.013 + 0.01 * std::sin (phase * 0.001);
                const float v = silent ? 0.0f : (float) (0.4 * std::sin (phase) + 0.1 * (r.nextDouble() - 0.5));
                b.setSample (0, i, v);
                b.setSample (1, i, 0.8f * v);
            }
            proc.processBlock (b, midi);
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < n; ++i)
                    if (! std::isfinite (b.getSample (ch, i)) || std::abs (b.getSample (ch, i)) > 100.0f)
                    {
                        ++broken;
                        break;
                    }
            ++blocks;
            std::this_thread::sleep_for (std::chrono::microseconds (1500));
        }
    });

    auto& desktop = juce::Desktop::getInstance();
    auto pump = [] (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); };
    std::unique_ptr<juce::AudioProcessorEditor> editor;
    auto openWindow = [&]
    {
        editor.reset (proc.createEditor());
        const float s = 0.6f + 0.55f * rng.nextFloat();
        editor->setSize (juce::roundToInt (1360 * s), juce::roundToInt (840 * s));
        editor->addToDesktop (juce::ComponentPeer::windowAppearsOnTaskbar);
        editor->setTopLeftPosition (0, 0);
        editor->setVisible (true);
        pump (30);
    };
    openWindow();
    std::vector<juce::MemoryBlock> sessions;

    juce::Point<float> last (100.0f, 100.0f);
    auto send = [] (juce::ComponentPeer& peer, juce::Point<float> pos, juce::ModifierKeys mods)
    {
        peer.handleMouseEvent (juce::MouseInputSource::InputSourceType::mouse, pos, mods, juce::MouseInputSource::defaultPressure,
                               juce::MouseInputSource::defaultOrientation, juce::Time::currentTimeMillis());
    };
    int menus = 0, windows = 1, loads = 0;
    const double t0 = juce::Time::getMillisecondCounterHiRes();

    for (int e = 0; e < events; ++e)
    {
        // usually the plug-in's window; when a menu or a message is open, mostly that
        juce::Component* top = editor.get();
        if (desktop.getNumComponents() > 1 && rng.nextInt (10) < 7)
        {
            auto* c = desktop.getComponent (desktop.getNumComponents() - 1);
            if (c != nullptr && c->isShowing() && c->getPeer() != nullptr)
            {
                top = c;
                ++menus;
            }
        }
        auto* peer = top->getPeer();
        if (peer == nullptr)
            continue;

        std::vector<juce::Component*> all;
        collect (*top, all);
        juce::Component* c = all.empty() ? top : all[(size_t) rng.nextInt ((int) all.size())];
        const auto local = juce::Point<int> (rng.nextInt (juce::jmax (1, c->getWidth())), rng.nextInt (juce::jmax (1, c->getHeight())));
        const auto at = top->getLocalPoint (c, local).toFloat();
        // what is really under that point may be a button that leaves the plug-in
        if (auto* under = top->getComponentAt (at.roundToInt()); under == nullptr || leavesThePlugin (*under))
            continue;

        const juce::ModifierKeys none, left (juce::ModifierKeys::leftButtonModifier), right (juce::ModifierKeys::rightButtonModifier),
            shiftLeft (juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::shiftModifier),
            altLeft (juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::altModifier);
        const int what = rng.nextInt (100);
        juce::Component::SafePointer<juce::Component> alive (top);
        auto sendIfAlive = [&] (juce::Point<float> p, juce::ModifierKeys m)
        {
            if (alive != nullptr && alive->getPeer() != nullptr)
                send (*alive->getPeer(), p, m);
        };
        if (what < 40) // click (sometimes with a modifier, sometimes twice)
        {
            const auto button = rng.nextInt (8) == 0 ? right : rng.nextInt (8) == 0 ? altLeft : rng.nextInt (8) == 0 ? shiftLeft : left;
            for (int k = rng.nextInt (6) == 0 ? 2 : 1; --k >= 0;)
            {
                sendIfAlive (at, none);
                sendIfAlive (at, button);
                pump (1);
                sendIfAlive (at, none);
            }
        }
        else if (what < 62) // drag
        {
            sendIfAlive (at, none);
            sendIfAlive (at, left);
            auto p = at;
            for (int k = 2 + rng.nextInt (8); --k >= 0;)
            {
                p += juce::Point<float> (80.0f * (rng.nextFloat() - 0.5f), 60.0f * (rng.nextFloat() - 0.5f));
                sendIfAlive (p, left);
                if (rng.nextInt (3) == 0)
                    pump (1);
                if (rng.nextInt (80) == 0) // the DAW closes the window in the middle of the drag
                {
                    openWindow();
                    ++windows;
                }
            }
            sendIfAlive (p, none);
        }
        else if (what < 72) // the wheel
        {
            juce::MouseWheelDetails w {};
            w.deltaY = rng.nextFloat() - 0.5f;
            w.isSmooth = rng.nextBool();
            peer->handleMouseWheel (juce::MouseInputSource::InputSourceType::mouse, at, juce::Time::currentTimeMillis(), w);
        }
        else if (what < 84) // keys
        {
            const int special[] = { juce::KeyPress::escapeKey, juce::KeyPress::returnKey, juce::KeyPress::tabKey, juce::KeyPress::upKey,
                                    juce::KeyPress::downKey, juce::KeyPress::leftKey, juce::KeyPress::rightKey, juce::KeyPress::pageUpKey,
                                    juce::KeyPress::pageDownKey, juce::KeyPress::homeKey, juce::KeyPress::endKey, juce::KeyPress::backspaceKey,
                                    juce::KeyPress::deleteKey, juce::KeyPress::spaceKey };
            for (int k = 1 + rng.nextInt (5); --k >= 0 && alive != nullptr && alive->getPeer() != nullptr;)
            {
                if (rng.nextBool())
                    alive->getPeer()->handleKeyPress (special[rng.nextInt (14)], 0);
                else
                {
                    const char* chars = "abcdefghijklmnopqrstuvwxyz0123456789.,- ";
                    const auto ch = (juce::juce_wchar) chars[rng.nextInt (40)];
                    alive->getPeer()->handleKeyPress ((int) ch, ch);
                }
            }
        }
        else if (what < 88)
        {
            sendIfAlive (at, none); // hover
            pump (rng.nextInt (30));
        }
        else if (what < 91) // a file dropped on the window
        {
            juce::ComponentPeer::DragInfo info;
            info.files.add (songs[rng.nextInt (3)].getFullPathName());
            info.position = at.roundToInt();
            if (auto* p = editor->getPeer())
            {
                p->handleDragMove (info);
                if (rng.nextInt (3) > 0)
                    p->handleDragDrop (info);
                else
                    p->handleDragExit (info);
            }
        }
        else if (what < 94)
        {
            const float s = 0.6f + 0.6f * rng.nextFloat();
            editor->setSize (juce::roundToInt (1360 * s), juce::roundToInt (840 * s));
        }
        else if (what < 95)
        {
            openWindow();
            ++windows;
        }
        else if (what < 97) // the session is saved, or an earlier one loaded
        {
            if (sessions.size() < 6 || rng.nextBool())
            {
                juce::MemoryBlock mb;
                proc.getStateInformation (mb);
                if (sessions.size() < 6)
                    sessions.push_back (mb);
                else
                    sessions[(size_t) rng.nextInt (6)] = mb;
            }
            else
            {
                const auto& mb = sessions[(size_t) rng.nextInt ((int) sessions.size())];
                proc.setStateInformation (mb.getData(), (int) mb.getSize());
                ++loads;
            }
        }
        else if (auto* ed = dynamic_cast<AudioColorEditor*> (editor.get())) // places a random click rarely reaches
        {
            switch (rng.nextInt (6))
            {
                case 0: ed->getCoachPanel().onAddReference ("Rage", { "Rage", "Plugg" }); break;
                case 1: ed->openSystemPanel(); break;
                case 2: proc.uiState.setProperty (ui::page, rng.nextInt (2), nullptr); break;
                case 3: proc.requestReset(); break;
                case 4: proc.setListeningToReference (rng.nextBool()); break;
                default: ed->getView().openHelp ("lufs"); break;
            }
        }
        if (rng.nextInt (3) == 0)
            pump (1 + rng.nextInt (12));
        if (e % 500 == 499)
        {
            std::printf ("  %d events, %.0f s, %d blocks, %d windows, %d sessions loaded, %d menu events\n", e + 1,
                         (juce::Time::getMillisecondCounterHiRes() - t0) * 0.001, blocks.load(), windows, loads, menus);
            std::fflush (stdout);
        }
    }

    // ---- afterwards: menus and messages go away, the window still answers, the audio is fine ----
    juce::ModalComponentManager::getInstance()->cancelAllModalComponents();
    juce::PopupMenu::dismissAllActiveMenus();
    pump (200);
    const int before = blocks.load();
    pump (300);
    const bool streaming = blocks.load() > before;
    editor.reset();
    running = false;
    audio.join();
    int bad = 0;
    for (auto* p : proc.getParameters())
        bad += std::isfinite (p->getValue()) && p->getValue() >= 0.0f && p->getValue() <= 1.0f ? 0 : 1;

    const bool ok = streaming && broken.load() == 0 && bad == 0;
    std::printf ("%s  monkey: %d events in %.0f s; %d audio blocks (%d broken), %d windows, %d sessions loaded, %d events in menus, %d bad parameters\n",
                 ok ? "PASS" : "FAIL", events, (juce::Time::getMillisecondCounterHiRes() - t0) * 0.001, blocks.load(), broken.load(), windows,
                 loads, menus, bad);
    proc.getReferencePlayer().unload();
    for (auto& f : songs)
        f.deleteFile();
    libFile.deleteFile();
    coach::ReferenceLibrary::fileOverride() = juce::File();
    coach::ReferenceSession::fetchHookForTesting() = nullptr;
    return ok ? 0 : 1;
}
} // namespace monkey
