# Changelog

## 1.0.0 - first public release

UTILITYZER by AudioColor: the plug-in formerly developed as *AudioColor* (pre-release builds 1.1
to 1.5.2 below), now under its final name, for Windows, macOS and Linux.

- **Name:** DAWs list it as *UTILITYZER* by *AudioColor*; the file is `UTILITYZER.vst3`. The plug-in
  ID is unchanged, so sessions made with the pre-release builds load with all their settings.
- **Installers into the standard VST3 folders, where every DAW looks:** a Windows installer for
  `C:\Program Files\Common Files\VST3` (Windows asks for permission once, as for any plug-in
  there; another folder can be chosen, an older copy - also the pre-release `AudioColor.vst3` -
  is replaced, and if a DAW has the plug-in loaded it asks you to close the DAW instead of
  replacing half of it), a macOS package for `/Library/Audio/Plug-Ins/VST3`, and a
  Linux archive with an install script for `~/.vst3`. The Windows plug-in has the C++ runtime
  built in, so it doesn't need the Visual C++ Redistributable; the Linux build runs on Ubuntu
  22.04 / Debian 12 and newer and loads even where libcurl is missing (only the song lookups need
  it).
- **Bug fixes:**
  - A session file with a value that isn't a number (damaged or hand-edited) loaded it as NaN:
    the output became NaN for good and the crossover lines vanished. Such values now load as the
    default; a host sending NaN automation gets the same treatment.
  - A host sending more samples per block than it announced overflowed a buffer inside JUCE's
    VST3 wrapper (a crash). The buffer now grows (`patches/`).
  - With UNITY GAIN on, both gain knobs changing at the same moment from two threads (say,
    automation on one and the mouse on the other) could freeze the DAW: a lock-order deadlock
    found with ThreadSanitizer. The knob link now runs on the message thread, and the audio uses
    minus the input gain directly.
  - The window read the number of bands while the audio thread was changing it (a data race,
    also found with ThreadSanitizer). It now reads a value made for sharing between threads.
  - **Display settings reset on every reload:** reopening a session brought back the default FFT
    size, tilt, response, oscilloscope window / refresh / zoom, LUFS target, feedback mode and
    tab, page, Bass Room view / gear / FFT / response and A/B mode / cue. The range check added
    in 1.5.2 took the values a session hands back as text ("14") for damaged ones. They come back
    now; really damaged values are still reset.
  - **Saving on another thread:** hosts that save on another thread than the window's (autosave,
    undo history, duplicating a track) read the display settings while the window was changing
    them (a data race), and saving right after loading a session on another thread stored the
    previous settings. Sessions are now saved from a copy kept up to date on every change.
  - **Damaged audio files** used as a reference or for A/B (or a damaged preview download) could
    take the DAW down: an AIFF with samples under 8 bits (data before format) crashed JUCE's
    reader (a division by zero), a WAV claiming thousands of channels made it loop forever, and
    a header claiming a 2 GHz sample rate asked for gigabytes of memory. Such files are refused
    with the reason before any audio is read. 378,000 corrupted WAV / AIFF / FLAC / Ogg / MP3
    files went through the decoders under the memory checker: no crash, hang or memory error.
  - An unreadable reference library (`References.xml` broken by a hand edit) was replaced by the
    next song you added; it's now kept beside the new one.
  - Finding the preview address in a Spotify page read the text character by character from its
    start each time: a long page after the address took minutes on a thread nothing could cancel
    (closing the plug-in then had to kill it). It's one pass now (3 MB in 30 ms).
- **Security:** reference-song lookups always go over HTTPS (a link given as http:// is fetched
  encrypted).
- **macOS and Linux:** first releases; on macOS the reference library lives in
  `~/Library/Application Support/AudioColor`, on Linux in `~/.config/AudioColor`.
- **Tested** on real Windows, macOS and Linux machines by the CI workflow (every test suite plus
  pluginval at its strictest level), and with new checks: damaged sessions, NaN and random
  automation, 22.05-384 kHz, host bypass, zero-length and oversized blocks, offline rendering,
  denormals, four instances on four audio threads, every parameter's text round trip, NaN and
  infinite samples from upstream with every feature on, saving and loading on other threads, and
  damaged audio files.

# Pre-release builds (named AudioColor)

## 1.5.2

- **A window as big as your screen:** a window you haven't sized opens as large as the screen it appears on allows - 92 % of it, so it looks the same on any resolution, aspect ratio or display scaling (about 1480 x 910 on a 1920 x 1080 monitor with a taskbar, 2010 x 1240 on 2560 x 1440). Before, every window opened at the 60 % minimum (816 x 504) whatever was saved: setting the resize limits overwrote the saved size before it was read. Sessions from earlier versions open at the new size; a size you drag to is kept, from 60 % up to 600 %, and never opens larger than the screen.
- **Oscilloscope at 2 s and 240 Hz:** it opens on a 2000 ms window, and the refresh rate goes up to 240 Hz (was 185), which is the new default. Sessions still on the old defaults (40 ms, 185 Hz) move to the new ones; values you set yourself are kept. A new picture is taken only when new audio has arrived, so a stopped transport or the gap between two host blocks costs nothing, and zoom now works while the scope is frozen.
- **All soloed = none soloed:** soloing the last band when every other band is already soloed cancels the solo on all of them; the same for mute. This works on the spectrum's bands and on the stereo-width bands.
- **UNITY GAIN moves the other knob:** switching it on sets the output to minus the input, and from then on turning either gain knob turns the other the opposite way. This also works under automation and with the window closed, and the host records both. Before, the output knob stayed put while the input gain was undone out of sight. A 1.5.1 session saved with UNITY GAIN on opens with the output at minus the input, so an output trim made on top of unity in 1.5.1 is dropped; to trim the level now, switch UNITY GAIN off.
- **Side in cyan-blue:** the side curve is cyan-blue in the spectrum (M+S view), the stereo-width spectrum and the Bass Room.
- **Bug hunt:** the whole plug-in was built with memory, undefined-behaviour and thread-race checkers and run through every test, run through static analysis, and reviewed by hand. Each bug below has a test that failed before its fix:
  - **Typed values:** "1,5" was read as 15, an empty field jumped to the bottom of its range (1 bit, 1 Hz, 20 Hz), and -90° became +90°. Now a decimal comma works, "44,100" and "1.000.000" are read as thousands, "k" means kHz, typographic minus signs are understood, -90° is 270°, and an empty or unreadable entry no longer jumps to the bottom of the range.
  - **A NaN or infinite sample** from the host or from a plug-in before AudioColor poisoned the output and the meters for good (momentary loudness stuck at -200 LUFS). Input is now cleaned: NaN and infinity become 0, and absurd levels are clamped. Decoded reference files are cleaned the same way.
  - **Phase offset:** switching APPLY TO (BOTH / LEFT / RIGHT) while the phase was turned clicked: a 220 Hz sine at half scale jumped by 0.54 in one sample. It now crossfades over 20 ms.
  - **Sample-rate preview Δ:** the reference wasn't aligned with the converter's phase, so the Δ leaked the music itself: 1 kHz at -3 dB and 200 Hz at -17 dB. The dry signal now goes through the converter's matching all-pass, which puts those at -67 dB and -98 dB, so you hear only what the conversion removes.
  - **Sample-rate preview on / off:** switching it on gave a dip in the output and a burst in the Δ, and changing the converter gave a 12 ms dropout. The Δ now waits until the filters have settled, and the switch crossfades.
  - **Stalled server:** if a server hung, cancelling a preview or closing the plug-in during a link lookup froze for 6 s and then killed the thread, which aborts the whole process (your DAW). Requests are now cancelled at once (about 0.6 s).
  - **A/B:** the "too long" message gave the wrong length at 96 kHz. Also, if the session's sample rate changed after a reference was loaded but before it was played, it stayed converted for the old rate (wrong pitch and speed).
  - **Damaged or foreign sessions** could bring display settings out of range: a 0 dB range divided by zero, and an FFT size missing from the menu was re-allocated every frame. Such settings are now reset to their defaults.
  - **At 176.4 and 192 kHz** the scope's 2 s window showed only 1.5 s or 1.4 s while the time axis said 2000 ms. The analysis history is now twice as long.

## 1.5.1

- **Crossover lines move smoothly and sharply** (spectrum analyzer and stereo width): they're drawn once per screen refresh at your monitor's rate. The line you drag stays exactly under the pointer, with no smoothing lag. Other changes (automation, presets, a double-click reset) glide there in about 0.15 s without overshooting. Lines now follow the parameters, not the audio thread, so they also move while the DAW is stopped. Drawing is cheap: the spectrum curves are cached and only the lines and readouts are redrawn each frame.
- **Width knobs stay put:** they sit in fixed slots set by the number of bands. Dragging a crossover only moves the line, the band tint and the thin lead to the knob.
- **Input gain**, next to the output gain, each with its own 0 dB button. With **UNITY GAIN** on, the input gain is undone exactly at the output, together with whatever the processing changes.
- **Phase offset fixes:**
  - It always turns the short way round. Before, crossing the top of the knob (350° to 10°) swept through 180°, and so did going from 0 to 270°.
  - Passing through 0° no longer switches the all-pass out and back in.
  - A DC offset in the input no longer changes with the phase angle. Before, it was scaled by up to +3 dB or flipped.
- **DC meters for in and out:** OUT shows the DC offset knob's result right away (before, only the input was metered, so the knob seemed to do nothing). The DC filter works on the input and the offset is added at the output, which the tooltips now say.
- **Cleaner knobs** in the gain / phase / DC panel: one solid lit ring, no dark segment lines or ridges, with depth from light and shadow.

## 1.5.0

- **Scale analyzer** (Analyzer page, left): the song's key and scale, with the notes, a 12-note chart and the tuning.
- **Bass Room spectrum:** its own **FFT** size and **RESP** (response) controls.
- **Streaming references, without listening:** **ANALYSE PREVIEW** measures a song's official 30-second preview in a second or two, nothing plays; **MEASURE** captures the whole song from any Windows output - send the player to one you don't listen to and it runs silently in the background.
- **Width bands:** Solo and Mute on every band; heavier, solid crossover lines.
- **Listen L / R** now play that channel alone, on its own speaker (before, the channel played on both speakers).
- **Sample-rate preview:** a third converter, **STEPPED**, makes a low rate *audible* (see below for why CLEAN sounds like a high cut). **Bit depth:** a finer slider in the useful range and a readout of how audible the result is.
- **Genres** grouped into 8 broad families: underground rap is in **Hip-Hop**, punk and hardcore in **Rock / Metal**.
- **Look:** bigger default window and bigger text everywhere; numbers in **Oxanium** (squared, techno, easy to read); loudness meters from green at the bottom to red at the top. In the bundled Windows build the interface text was drawn about 28 % smaller than designed (the font file's Windows metrics differed from its other metrics) - fixed.

**About the sample rate and the bit depth.** Both previews are exact; what changed is how much of that you can hear and see.
*Sample rate:* a correctly converted lower rate keeps everything below half the rate and removes everything above it - nothing else changes. So a true conversion (CLEAN) does sound like a very steep high cut: that is what a lower rate is. The gritty "lo-fi" sound comes from converters without filters: STEPPED holds each sample (images above the rate, the sound of the rate itself) and RAW also lets frequencies fold back (aliasing).
*Bit depth:* the tests check every output sample against the grid of the chosen depth and the error against theory. The error rises 6 dB per bit removed: with dither it sits near -96 dBFS at 16 bits, near -48 dBFS at 8 bits (audible in quiet passages and fades, hidden under a loud master) and near -24 dBFS at 4 bits, where it is a large part of what you hear - distortion without dither, hiss with it. That is why nothing seems to change over most of the range and then the sound breaks up: that is what bit depth does. The readout under the slider shows the error level against your music and whether you can hear it.
