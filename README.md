# UTILITYZER by AudioColor

**A free master-bus analyzer and utility for judging a mix you can't trust your room for.**
VST3 for Windows, macOS and Linux · version 1.0.0 · free software (GPLv3)

![UTILITYZER, analyzer page](docs/screenshots/analyzer.png)

Loudness (EBU R128 momentary / short-term / integrated, LRA, true peak), a spectrum analyzer
with six auditionable bands, an oscilloscope, stereo image and correlation, a key and scale
detector, and a **Bass Room** that tells you what your speakers and room can't: how the low end
compares with real songs of your genre. The second page is a mastering utility: input and output
gain with unity gain, **pitch** in semitones and cents with six stretching algorithms, polarity, phase
rotation, six-band stereo width, DC filter, sample-rate and bit-depth previews with dither, and a
**Δ** to hear exactly what an effect changes.

The look is hardware: raised panels with drop shadows, recessed displays, push buttons with an
LED inside, 3D knobs with LED rings, neon meters and the name in solid white with a thin rainbow
line around every letter. Two pages, switched with the tabs in the header: **ANALYZER** and **UTILITY**.

![UTILITYZER, utility page](docs/screenshots/utility.png)

## Download and install

Get the files from the [latest release](../../releases/latest). Put UTILITYZER **last on the
master bus** (after your limiter if you want to judge the final master).

### Windows 10 / 11 (64-bit)

- **`UTILITYZER-1.0.0-Windows-Setup.exe`** installs `UTILITYZER.vst3` into
  **`C:\Program Files\Common Files\VST3`**, the VST3 folder of Windows that every DAW scans
  (FL Studio, Ableton Live, Cubase, Studio One, REAPER, Bitwig Studio, Reason...). Writing there
  needs administrator rights, so Windows asks for permission when the installer starts - the
  standard prompt every plug-in installer shows. It adds an uninstaller to *Settings > Apps*, can
  install into another folder instead (the folder page), and replaces an older copy of the
  plug-in, including the pre-release `AudioColor.vst3` (if a DAW has it loaded, the installer asks
  you to close the DAW first). Silent install, as administrator:
  `UTILITYZER-1.0.0-Windows-Setup.exe /S` (add `/D=<folder>` as the last argument for another
  folder).
- **`UTILITYZER-1.0.0-Windows.zip`** is the plug-in alone, with nothing to run: copy
  `UTILITYZER.vst3` into `C:\Program Files\Common Files\VST3` yourself (or, without
  administrator rights, into any folder your DAW scans - e.g. `%LOCALAPPDATA%\Programs\Common\VST3`,
  which REAPER and Bitwig Studio look in, or a custom folder set in the DAW).

> **Windows may warn.** UTILITYZER isn't code-signed yet. For a new download, SmartScreen can
> show *"Windows protected your PC"* before the installer runs: click **More info** > **Run
> anyway** (the zip has nothing to run, so SmartScreen doesn't come up there). On a Windows 11 PC
> with **Smart App Control** turned on, Windows blocks unsigned plug-ins from loading (*"Part of
> this app has been blocked"*) however they were installed; only a code-signed release avoids
> that. Each release lists the SHA-256 checksums of its files so you can check that what you
> downloaded is what was built.
>
> **If your antivirus names a virus**, for example *Trojan:Win32/Wacatac.B!ml*: names that end in
> *!ml* are guesses by a machine-learning scanner, which new, unsigned files get now and then. The
> finished Windows files are scanned with Microsoft Defender (newest signatures, cloud protection)
> in the public build, and a release is only drafted when it finds nothing. Compare the file's
> SHA-256 with the release page; if it differs, delete the file. If it matches, please
> [report the false positive to Microsoft](https://www.microsoft.com/wdsi/filesubmission) and open
> an issue with the name you were shown (*Windows Security > Virus & threat protection > Protection
> history*).

### macOS 10.13 or later (Apple silicon and Intel)

- **`UTILITYZER-1.0.0-macOS.pkg`** installs into **`/Library/Audio/Plug-Ins/VST3`**, the VST3
  folder every Mac DAW scans (the Installer asks for an administrator password, as for every
  plug-in installed there). It isn't notarized yet, so macOS stops it the first time: open
  *System Settings > Privacy & Security* and click **Open Anyway** (on macOS 14 or earlier,
  right-click the package > **Open** works too).
- **`UTILITYZER-1.0.0-macOS.zip`**: copy `UTILITYZER.vst3` into `/Library/Audio/Plug-Ins/VST3`
  (or `~/Library/Audio/Plug-Ins/VST3` for your user only), then clear the download flag so your
  DAW can load it:
  `xattr -dr com.apple.quarantine /Library/Audio/Plug-Ins/VST3/UTILITYZER.vst3`

### Linux (x86-64: Ubuntu 22.04, Linux Mint 21, Debian 12, Fedora 36 or newer)

`UTILITYZER-1.0.0-Linux-x86_64.tar.gz`: unpack it and run `./install.sh` - it copies the plug-in
into `~/.vst3` (no root). `./install.sh --uninstall` removes it. Looking up reference songs
online uses libcurl (your distribution's `curl` package); everything else works without it.

### Where it has been tested

Every build installs the finished packages on these systems the way you would, and loads the
plug-in there like a DAW does: playing at several sample rates and block sizes, automating, saving
and opening sessions, with its window open (`AudioColorHostTest`), plus
[pluginval](https://github.com/Tracktion/pluginval) at its strictest level on Windows and macOS.

| | Tested on | Needs at least |
|---|---|---|
| **Windows** | Windows Server 2022 and 2025 (the server editions of the Windows generation around 10 / 11, builds 20348 and 26100), Windows 11 on ARM (build 26200; for DAWs that run as x64, in emulation) | Windows 10 version 1607, 64-bit |
| **macOS** | macOS 26 and 15, both on Apple silicon and on Intel | macOS 10.13 on Intel, 11 on Apple silicon |
| **Linux** | Ubuntu 22.04, 24.04 and 26.04, Debian 12 and 13, Fedora 45, Arch Linux, openSUSE Tumbleweed | x86-64, glibc 2.35 |

The right column is what the files themselves ask for, checked in every build; GitHub has no
machines with systems that old to try them on. In a real DAW: [Ardour](https://ardour.org) on Linux
records, automates, saves, opens and exports a song with the plug-in in it, in time to the sample.
Steinberg's own VST3 validator passes on all three systems. Other DAWs haven't been tried in these
tests: if something is off in yours, please open an issue.

### Coming from the AudioColor pre-release builds

UTILITYZER is the same plug-in under its final name (DAWs list it as *UTILITYZER* by *AudioColor*,
with the same plug-in ID), so your sessions load with all their settings. Remove the old
`AudioColor.vst3` from your VST3 folder so the DAW doesn't see two copies - the Windows installer
does that for you.

## Privacy and network use

UTILITYZER has no accounts, no telemetry, no analytics and no update checks. It only goes online
when you ask it to look up a reference song from a streaming link (**+ REFERENCE > ANALYSE
PREVIEW**), and then only to:

- read the song's title and artist from the service's public link-preview (oEmbed) or lookup
  service: `open.spotify.com`, `itunes.apple.com`, `oembed.tidal.com`, `www.youtube.com`,
  `soundcloud.com`;
- find the song's official 30-second preview: on Spotify's song page for Spotify links, otherwise
  in Deezer's public catalogue (`api.deezer.com`);
- download that preview (about half a megabyte) and analyse it in memory. Nothing is saved but
  the statistics you choose to keep in your reference library.

Every request goes over HTTPS and carries a user agent naming UTILITYZER, and nothing about you
or your project. Everything
else - analysis, references measured from files or from your DAW, the A/B player - stays on your
computer.

## Interface

- **Zoom:** drag the bottom-right corner to scale the whole window from 60 % to 600 % (fixed proportions). A window you haven't sized opens as large as the screen it appears on allows (92 % of it, the same on any resolution, aspect ratio or display scaling). Once you drag the corner, your size is saved with the session; it never opens larger than the screen it's on.
- **Hover help:** rest the mouse on any control or readout and a small translucent bubble explains it. **HOW IT WORKS** (or a click on the bubble) opens a large window with the detailed explanation: how the algorithm works and what it affects - from K-weighting and LRA gating to the elliptic filter of the sample-rate preview and the noise-shaper design. Esc, CLOSE or a click outside closes it. Panels explain each readout separately (true peak, LRA, PLR, correlation...).
- **Knobs and sliders:** knobs are heavy - more mouse travel per turn. Hold **Shift** (or Ctrl / Cmd) and the mouse and its wheel move any of them ten times finer, also in the middle of a drag (the semitone knob keeps to whole semitones). Double-click = default, click the number to type.
- **Correlation meters** (Loudness panel and Stereo image) are spring-loaded and fluid: the needle glides with a fading trail, the colour flows from green (+1) through yellow (0) to red, light runs along the bar, and once the channels go out of phase the meter turns red, pulses and glows.

## Analyzer page

| Area | What it does |
|---|---|
| **Loudness** | Momentary (400 ms), short-term (3 s) and integrated LUFS (ITU-R BS.1770-4 / EBU R128) with LED bars from green (quiet) to red (loud), loudness range (LRA), true peak (4x), sample peak, PLR, animated phase-correlation meter, 60 s history, target presets (-14, -16, -9, -23, -24). The plugin reports **0 samples latency** (120 ms while PITCH is on). |
| **Scale** | The key (e.g. *A minor*) and the closest of 12 scales - major, natural / harmonic / melodic minor, Dorian, Phrygian, Phrygian dominant, Lydian, Mixolydian, minor and major pentatonic, blues - with a match %, the runner-up when it is close, the notes spelled for the key (A Phrygian: A Bb C D E F G), a 12-note chart and the tuning in cents from A4 = 440 Hz. **SONG** = everything played since RESET, **LIVE** = the last few seconds. Chromagram from the FFT's peaks with a harmonic sieve, a separate bass chroma for the root, key profiles (Krumhansl-Kessler and Temperley), then the scale from the notes actually present. |
| **Spectrum** | Wide neon gradient analyzer (red = bass through orange, yellow and lime to green = treble), FFT 2048-32768, tilt 0/3/4.5/6 dB/oct, response time, range, peak hold, hover readout with note name. |
| **Oscilloscope** | Under the spectrum; the colour of the wave follows its spectral content. Opens on a **2 s window at 240 Hz**: up to **240 pictures per second** on its own timer, each taken only when new audio has arrived (HZ = the refresh setting, FPS = frames your monitor shows). Anti-aliased drawing that never alters the samples: min/max bands when samples outnumber pixels, the band-limited (windowed-sinc) curve through every sample when zoomed in. Window 1 ms-2 s, trigger, freeze (zoom still works while frozen), zoom x1-x32. |
| **View / Listen** | View: Stereo, Left, Right, Mid, Side, Mid+Side (what you *see*). Listen: Stereo, L, R, Mid, Side (what you *hear*; L and R play that channel alone on its own speaker, Mid and Side on both). |
| **6 bands** | 1-6 bands with Linkwitz-Riley 24 dB/oct crossovers (drag the crossover lines), Solo / Mute (soloing or muting the last band when all the others already are cancels them all), level and correlation per band. Bit-transparent unless you solo or mute. |
| **Bass Room** | Bass compartment up to a cutoff (20-800 Hz), slope 6-96 dB/oct or Brickwall (zero latency), LISTEN, and live bass LUFS / bass vs mix / bass peak / mono below 120 Hz. Three views: **SPECTRUM** (zoomed bass spectrum with note grid, dominant note + cents, triggered bass scope, and the range your monitoring can't reproduce shaded; **FFT** 1024-16384 at the ~3 kHz bass rate = 2.9 down to 0.18 Hz resolution, **RESP** 20 ms-3 s release), **GENRES** (how hard your bass is, in energy and in loudness, against all 652 genres - below) and **TIPS** (compensating for small speakers, headphones and untreated rooms - below). |
| **Feedback** | Plain-language feedback for untreated rooms: sub / low bass / upper bass / low-mid balance, mono compatibility, punch, consistency, rumble, standout notes - judged against a genre from the **genre library** (652 genres), your genre averages, or one reference song. Click the target to open the **genre browser** (below). Each genre adds a mastering note and reference artists. |
| **Compare** | Your bass vs the target: mix LUFS, bass LUFS, bass vs mix, **bass impact**, bass share, bass RMS, bass peak, bass peak vs mix peak, bass crest, true peak. |
| **References** | **+ REFERENCE** measures a song from a **Spotify / Apple Music / TIDAL / YouTube Music / YouTube / SoundCloud link** (its official 30-second preview instantly, or the whole song silently in the background), an **audio file**, or **the track playing in your DAW**, and saves its statistics under a genre tag. Compare against one song or the average of every song with that tag. |
| **Signal chain** | Shows what the utility and format preview are doing to the output; click to open the utility page. |
| **A/B** (both pages) | Plays a reference song inside UTILITYZER so you can flip between **A** (your master) and **B** (the reference), **loudness-matched** (below). |
| **i** (header) | System & security: version, the Windows security features UTILITYZER works with, and how this build is protected (below). |

## Utility page

| Area | What it does |
|---|---|
| **Gain** | **INPUT** (first in the chain) and **OUTPUT** (last), each -24 to +24 dB with its own **0 dB** button. **UNITY GAIN** keeps the output exactly as loud as what came in. The knobs **counter-move**: switching it on sets the output to minus the input, and turning either knob turns the other the opposite way (also under automation; the host records both). Both gains ramp alike, so they cancel exactly and never pump. Whatever width, phase, polarity and DC change is matched by K-weighted loudness (MATCH), so you judge the change and not the level. With UNITY GAIN off the knobs are independent and add up (NET). |
| **Pitch** | Two knobs: **SEMITONES** (-12 to +12, one at a time) and **CENTS** (-100 to +100, one at a time, with **Shift** a tenth of one), added up; tempo and timing stay. Type exact values (`-3`, `-31.8`). Turning a knob switches PITCH on. **Six algorithms** for voices, melodies, whole beats, drums, and two old-school sounds (below). While it is on the plug-in works 120 ms ahead of what you hear and tells the host, which keeps all tracks in sync; off, there is no delay, and on at 0 the output is the input, bit for bit. |
| **Polarity** | Flip left and/or right. |
| **Phase offset** | 0-360 degrees, rotating every frequency by the same angle (zero latency), on both channels, left only or right only; quick 0/90/180/270. It always turns the short way round, and DC passes the rotator untouched. Like every zero-latency phase rotator, it rotates an all-pass-filtered copy of the signal. Between channels this is exact: 180° on one channel cancels a mono signal in the mono sum. Against the input, the waveform also carries the all-pass's own phase, so for an exact polarity flip use **Ø**. |
| **DC** | **DC FILTER** (on the input: 4 Hz high-pass, removes offset and sub-sonic drift), **DC OFFSET** knob (added at the output, -25 % to +25 % of full scale, fine steps near zero), and DC meters for **IN** (what comes in) and **OUT** (what leaves) that ignore the music's own low end. |
| **Stereo width** | Up to 6 bands of width (0-200 %) on a Mid/Side spectrum (side in cyan-blue), draggable crossovers, measured correlation per band. **S / M** under each knob solo or mute that band (what you hear only - the output path is unchanged when none is pressed); all soloed or all muted cancels them all. |
| **Stereo image** | Vectorscope with phosphor trail, animated correlation meter, side/mid ratio and balance. |
| **Format preview** | Hear the export, on free sliders: **sample rate - any value from 1 Hz to 192 kHz**, **bit depth - any value from 1 to 32 bits** (fractions give the step sizes in between). Drag (Shift = fine), type a value, or pick a standard one from the ▾ menu. Converters: **Clean** - a real conversion: 15th-order elliptic anti-alias filter (0.01 dB ripple, 100 dB stopband) that follows the slider without resetting, so it sounds like a steep high cut (that is what a lower rate does); **Stepped** - the same clean sampling, but each sample is held and there is no output filter (images above the rate, the sound of early samplers); **Raw** - no filters at all, aliasing audible. The bit-depth slider spends its travel where the useful depths are (logarithmic) and a readout tells how loud the rounding error or dither hiss is against your music and whether it is audible. **7 dither algorithms** (below). Shows the peak after conversion and clipping. |
| **Delta (Δ)** | Every effect but the pitch has a **Δ** button: you then hear only what it changes (its output minus its input). The **DELTA** monitor boosts it by up to **+96 dB** (enough to hear 24-bit dither) behind a safety limiter at -6 dBFS, and shows the difference as a **spectrum** and an **oscilloscope** - with the theoretical noise curve of the chosen dither, an LSB-scaled scope, RMS / peak in dBFS and LSBs, **HOLD** to keep a curve as a ghost for comparison, and **FIT** to set the gain once. While a delta plays, the window is framed in magenta and the header shows which one. |

Processing order: pitch > input gain > DC filter > polarity > phase offset > width > unity gain > output gain > DC offset > sample-rate preview > bit-depth preview.

### Pitch algorithms

| Algorithm | For | How it works |
|---|---|---|
| **VOCAL** | A voice on its own | Spectral, 43 ms window. The formants (what makes a voice sound like that person) stay where they are, and the pulses of the vocal cords stay in step |
| **MELODY** | Chords, keys, pads, strings | Spectral, 100 ms window: tells neighbouring notes apart best, so they stay cleanest |
| **MODERN** (default) | Whole beats and finished masters | Spectral, 64 ms window |
| **CLASSIC** | Basses, single notes, punch | In the time domain: pieces of the sound joined where the waveforms fit, like the first digital pitch shifters |
| **BEATS** | Drum loops with 808s | Spectral in two layers: 64 ms below 254 Hz, 43 ms above |
| **SAMPLER** | An effect | Fixed 40 ms cycles, the gritty stretch of the early hardware samplers; too coarse to tune by cents |

What usually suffers from a pitch shift is the attack of a drum: it gets smeared over a whole window, or lands a few milliseconds early or late. Here a detector finds every hit ahead of time (that is what the 120 ms are for), and all algorithms but SAMPLER line their grains up so that the hit plays exactly at its own moment. What has to be repeated or left out is taken from between the hits. In the tests, hits stay in place to the sample, tones land within 0.2 cents and 0.02 dB of where they belong (VOCAL gives them the level the voice has there), a tenth of a cent on the CENTS knob moves them by a tenth of a cent, chords stay in tune note by note, and nothing of a hit is heard before it (20 dB down or more).

The window also decides how close two low notes may be. Less than about 35 Hz apart (a third below 130 Hz or so), MODERN and BEATS pull them off pitch, and VOCAL from 50 Hz on; MELODY keeps them apart down to 20 Hz, so low chords are its job.

Small moves sound best: up to about 3 semitones is hard to hear, an octave always leaves traces. A higher pitch can raise the peaks: check the true peak after it. The **SCALE** panel shows the key and the tuning you end up in (440 to 432 Hz is -31.8 cents), and **UNITY GAIN** takes the pitch into account. Both knobs can be automated: in DAWs that send automation together with the audio (the way VST3 means it) a change is heard exactly where you drew it; where automation comes with the audio that leaves the plug-in (in Ardour, for example) it is heard 120 ms later.

### Dither algorithms

Modelled on the dither modes of mastering limiters such as FabFilter Pro-L 2 (Basic, Optimized, Weighted) - designed here from those descriptions, not FabFilter's code. All use TPDF dither with error-feedback noise shaping (shaped modes) and run at the session's sample rate. Noise relative to flat TPDF at 44.1 kHz:

| Algorithm | 1-6 kHz (where the ear is most sensitive) | above 10 kHz | in total | Character |
|---|---|---|---|---|
| Flat TPDF | 0 dB | 0 dB | 0 dB | The safe standard: even, signal-independent noise. |
| RPDF | -1.8 dB | -1.8 dB | -1.8 dB | Lighter, but its noise level pumps with the music. |
| High-pass TPDF | -3.7 dB | +1.4 dB | 0 dB | TPDF leaning to the highs. |
| Basic | -4.4 dB | +3.0 dB | +1.2 dB | A few dB less audible noise, a little more above 6 kHz. |
| Optimized | -15.2 dB | +18.1 dB | +15.4 dB | Low noise in the audible band, pushed hard above 10 kHz. |
| Weighted | -19.7 dB | +18.8 dB | +16.2 dB | Follows the ear's sensitivity (designed for the session rate). |
| Weighted 9-tap | -18.1 dB | +21.0 dB | +18.4 dB | Classic psychoacoustic shaper (Wannamaker), fixed 44.1 kHz design. |

Dither is off until you press **DITHER**. To compare the algorithms: BIT DEPTH on (for example 16 bit), DITHER on, Δ on the bit-depth stage, DELTA GAIN +48 dB, then switch algorithms; HOLD keeps the previous one on screen.

## Bass hardness (Bass Room > GENRES)

How hard the bass hits, measured two ways (bass = below 120 Hz):

- **ENERGY** - the bass's share of the mix's raw power. This is what moves speaker cones, drives the limiter and uses up headroom.
- **LOUDNESS** - the same share K-weighted like LUFS: how much of the loudness you *hear* comes from the bass. K-weighting discounts the deep sub, so a sub-heavy song carries more of its energy than of its loudness in the bass (about 2 dB more for trap).

Both are shown on scales from -16 to 0 dB (0 = the bass is everything, -3 = half) with the spread of all 652 genres behind them, the Feedback target's range (violet), your mix (cyan) and the A/B reference (amber). Below: the share of genres your bass is harder than on each scale, the closest genres, and a word from *very light* to *extreme*. The values follow the Feedback mode: the whole song, or the last 3 s. The genres' loudness shares are their targets; their energy shares come from the same profiles through the K-weighting and the 120 Hz split (a spectral model that matches the meter to within 0.01 dB in the tests). Hover a scale to see which genres sit there.

## Room and gear tips (Bass Room > TIPS)

Pick what you listen on (5" or 8" monitors, monitors + sub, open or closed headphones, earbuds, laptop, phone, Bluetooth speaker, car). The bass spectrum then shades what that gear can't reproduce, and the TIPS view combines:

- **Tips from your measurements** - for example: sub far above the target on small speakers (overcompensation: you keep adding what you can't hear), sub missing, too much 100-250 Hz, bass heavier or lighter than the genre (often a room peak or null at your seat), bass peaks eating the headroom, a low end that isn't mono.
- **Techniques** - fix the seat first (ears about 38 % of the room length from the front wall as a starting point, speakers out of the corners, bass traps in the corners), A/B against references at matched loudness, headphones for the sub and a phone for the harmonics, listen in mono at one steady level, and correct the monitoring (not the mix) with measurement.

## A/B reference player

Drop an audio file on the A/B strip (or **LOAD**: any file, or a song you saved with + REFERENCE from a file), then press **A** / **B**:

- **MATCH** turns B to your master's loudness (integrated LUFS; short-term until there's enough song), so you compare tone and punch, not level. The dB shown is the gain applied to B. A safety limiter keeps a boosted reference from clipping.
- **FREE** - the reference plays on its own and continues where you left it. **CUE** - every press of B restarts it at the cue point. **SYNC** - B follows the DAW's playhead (project 0:00 plays the cue point), for comparing versions of the same song.
- Click the waveform to jump, right-click (or Alt-click) to set the cue point.
- **Exports always contain A:** an offline render holds your master even when B is still selected.
- While B plays, the window is framed in amber, the header shows **B REF**, the spectrum, scopes and Bass Room readouts show the reference, and the loudness meters, Feedback and Compare keep measuring **your master** (so B never pollutes your statistics). Deltas pause while B plays.
- Files are decoded into memory (up to 12 minutes) and converted to the session's sample rate with a windowed-sinc interpolator (distortion and aliasing about -100 dB in the tests). The file, mode, cue point and MATCH are saved with your session.

## Windows security: TPM 2.0 and Memory integrity

UTILITYZER works on Windows 11 PCs with **TPM 2.0** and **Memory integrity** (Core isolation / HVCI) turned on - there is nothing to install or enable:

- **Memory integrity** blocks kernel drivers that aren't compatible. UTILITYZER is a user-mode VST3 plug-in and ships **no drivers**, so it is never affected. If Windows says memory integrity can't be turned on, a driver is the cause; Windows Security > Device security > Core isolation details lists it.
- **TPM 2.0** is used by Windows itself (BitLocker, Windows Hello, Windows 11's requirements). UTILITYZER doesn't need it and keeps nothing in it.
- The plug-in is built with the user-mode exploit mitigations: ASLR (high-entropy, 64-bit) and DEP in every Windows build, plus **Control Flow Guard** and **CET shadow-stack compatibility** (hardware-enforced stack protection) in Visual Studio builds (`/guard:cf /CETCOMPAT /DYNAMICBASE /HIGHENTROPYVA /NXCOMPAT`, set in CMakeLists.txt).
- The **i** button lists all this, and **COPY REPORT** copies it with the version for a support request. UTILITYZER only states facts about itself: it doesn't look at your PC's TPM, its security settings or your DAW.

## Genre library

652 genres and subgenres in 8 families, each split into two to four big groups:

| Family | Groups |
|---|---|
| **Hip-Hop & Rap** (162) | Underground Rap (rage and Opium, the whole plugg family, jerk and the UK underground, sigilkore, hexD, digicore, cloud and emo rap, trap metal) - Trap, Drill & Phonk - Classic Hip-Hop - Rap Around the World |
| **Electronic & Dance** (170) | House - Techno, Trance & Hard Dance - Drum & Bass, Dubstep & Garage - Chill, Ambient & Synthwave |
| **Pop, R&B & Soul** (53) | Pop - K-Pop, J-Pop & Asian Pop - R&B, Soul & Funk |
| **Rock & Metal** (88) | Rock - Metal - Punk & Hardcore |
| **Latin & Caribbean** (56) | Reggaeton & Urban - Latin Classics - Brazil - Reggae & Caribbean |
| **Africa & World** (62) | Africa - Middle East & Asia - Europe |
| **Jazz, Blues & Country** (43) | Jazz & Blues - Country & Folk |
| **Classical & Soundtrack** (18) | Classical - Film, Games & Stage |

A click on the Feedback panel's target opens the **genre browser**: families on the left, groups as tabs, and every genre of a group on one page. The strip at the bottom shows who makes the genre under the mouse, its loudness and bass targets and how to master it. **Type to search** for a genre or an artist (*opium*, *playboi carti*), pick with the mouse or with the arrow keys and Enter; Page Up / Down turn to the next family, Esc closes it. Your own references are the first page. See **[GENRES.md](GENRES.md)** for the full list, a guide to mastering underground rap, how to make references, how the targets are built, and the sources.

![The genre browser](docs/screenshots/genres.png)

> **The genre targets are informed estimates, not measurements.** Nobody publishes bass statistics for niche genres. For exact targets, capture 3-5 real songs of the genre; UTILITYZER then judges your mix against their average and spread.

## How to use it

**Judge the low end against real songs**
1. In the Feedback panel press **+ REFERENCE**. Paste a streaming link (or drop an audio file, or play the song in your DAW), pick the genre tag, measure, and **SAVE REFERENCE**. Repeat for 2-4 more songs of the genre.
2. Choose *your N '<tag>' references* as the target, press **RESET**, play **your** mix from the start, and read **FEEDBACK**, **COMPARE** and the Bass Room's **GENRES** view.

**A/B by ear:** drop one of those songs on the A/B strip, keep MATCH on, and switch A / B while your mix plays.

Rows to watch first: **Bass vs mix**, **Bass impact** (LU of loudness the bass adds), **Bass peak vs mix** (above 0 dB means the bass waveform is being squared off by clipping) and **Bass crest** (punchy vs flattened).

**Streaming links - two ways, neither needs you to listen:**
- **ANALYSE PREVIEW (instant, any OS):** streaming services publish an official 30-second preview of every song. Spotify links use Spotify's own; other links are matched by title and artist to the same recording on Deezer's open catalogue (live versions, covers and remixes are skipped unless you asked for one). The MP3 is fetched and analysed in memory in a second or two - nothing plays, nothing is saved. A preview is usually the hook, as a lossy MP3: a close target for loudness and bass balance, not an exact one.
- **MEASURE (the whole song, Windows):** whole songs only come from the player itself - the services encrypt them (DRM) and their terms forbid downloading them, so UTILITYZER measures what a Windows output plays and keeps only statistics. To do it silently, send the player to an output you don't listen to (Windows Settings > System > Sound > Volume mixer > the app > Output device: a spare output, or a free virtual cable such as VB-CABLE), pick the same output under **CAPTURE FROM**, press **MEASURE** and play the song. It runs in the background - close the window and keep working; AUTO-STOP ends it 4 s after the music stops. The chosen output is remembered for every project.

Turn the player's volume normalisation off and its volume to 100 %. YouTube's web player turns loud songs down with no switch, so its loudness can read low (balance numbers are unaffected).

**Before you export:** the file gets what you hear, except the A/B reference (exports always contain A). Switch off LISTEN, solo / mute, the Bass Room's LISTEN, **Δ** and the format preview unless you want them in the file.

**Other workflows**
- **What does this do?** Hover it; HOW IT WORKS has the full explanation.
- **Untreated room or small speakers:** choose your gear in Bass Room > TIPS, read the FEEDBACK tab, check the note map for notes your room hides, and use MONO <120 in the Bass Room.
- **Hear what a setting does:** press its **Δ** and raise DELTA GAIN.
- **Compare dither:** see *Dither algorithms* above.
- **Format preview:** at or above the session's sample rate a conversion is transparent. *Clean* adds a constant 576-sample delay while on (12 ms at 48 kHz) down to 1/16 of the session rate and 2 samples below that; it isn't reported to the host, so the plugin stays at zero latency. Sessions from earlier versions keep their preview settings.

The reference library lives in `%APPDATA%\AudioColor\References.xml` (macOS: `~/Library/Application Support/AudioColor/References.xml`, Linux: `~/.config/AudioColor/References.xml`).

## Build from source

Requirements: CMake 3.22+, a C++17 compiler and git. JUCE 8.0.4 is downloaded on the first
configure, with one small fix applied from `patches/` (see *Notes*).

**Windows (Visual Studio 2022)**
```
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --target UTILITYZER_VST3
```

**macOS (Apple silicon + Intel)**
```
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" -DCMAKE_OSX_DEPLOYMENT_TARGET=10.13
cmake --build build --target UTILITYZER_VST3
```

**Linux**
```
sudo apt install ninja-build libasound2-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxcomposite-dev libfreetype-dev libfontconfig1-dev libcurl4-openssl-dev
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

The plug-in ends up in `build/UTILITYZER_artefacts/Release/VST3/UTILITYZER.vst3`. To use a local
JUCE checkout: `-DAUDIOCOLOR_JUCE_DIR=/path/to/JUCE` (the patch is applied to it too). Add
`-DAUDIOCOLOR_BUILD_TESTS=OFF` to build only the plug-in.

**Continuous integration:** `.github/workflows/build.yml` builds UTILITYZER on Windows (Visual
Studio), macOS (universal, tested on Apple Silicon and on an Intel Mac) and Linux (inside Ubuntu
22.04, so the binary runs on older distributions too) on every push, runs every test suite below
on all of them plus [pluginval](https://github.com/Tracktion/pluginval) at its strictest level,
scans the Windows files with Microsoft Defender and packages the installers. Then it installs the
finished packages on the systems listed under *Where it has been tested* and runs the plug-in there.
GitHub is short of Apple Silicon machines at times: a job that got none ends as "cancelled" and can
be run again. The Windows installer is made with NSIS from `packaging/windows/UTILITYZER.nsi`; the
macOS package with `packaging/macos/build_pkg.sh`; the Linux archive with `packaging/linux/`.

**Signing:** release binaries aren't code-signed yet. With a code-signing certificate, pass
`-DSIGN_COMMAND="..."` to `makensis` (the installer and its uninstaller are signed while
building) and sign `UTILITYZER.vst3` before packaging; on macOS, sign with a Developer ID and
notarize the package.

## Tests
- `AudioColorTests` - 291 checks: EBU Tech 3341/3342 loudness and LRA, K-weighting, true peak, crossovers, filter slopes, feedback analyzer, bass impact, sample-rate preview (the elliptic prototype's ripple, stopband and stability, free rates down to 1 Hz, retuning, constant delay), bit-depth preview (1 to 32 bits, fractional steps), every dither algorithm's noise spectrum against theory, delta signals (polarity, width, phase, DC, gain), DC filter and the IN / OUT DC meters, unity gain with the counter-moving gain knobs (exactly, also while they move), the phase offset's short-way turns, its hold at 0° and DC passing it untouched, the pitch shifter (on at 0 it is the delayed input bit for bit; tones from 55 Hz to 5 kHz, moved by up to 13 semitones, in pitch and level with every algorithm, and by a tenth of a cent; two and three notes at once, every one in tune; a sung vowel with VOCAL keeps its formants and its loudness; every hit found to the sample, as loud as before and with nothing ahead of it; the same result for every block size; the phase between left and right; no clicks when the knob, the algorithm, the bypass or the switch moves; automation where it was drawn; 8 to 384 kHz; NaN; its cost), the crossover animation (no overshoot, the same motion at 60 and 144 frames per second, a dragged line drawn exactly at the pointer), link parsing and metadata, the official-preview lookup (Spotify page and embed tags, the preview address found in one pass, Deezer matching by artist / title / version, accents) and the whole preview pipeline with the network answered locally (decoded in memory, same numbers as a file; set `AUDIOCOLOR_TEST_MP3=<file.mp3>` to run it on a real MP3), file analysis, the key and scale analyzer (progressions, noise, detuning, harmonic minor, Dorian, pentatonic riffs, spelling), the genre library (parses cleanly, 8 families of at most four groups, every genre listed once, every underground scene present, every target valid), the bass-hardness model against the meter, room / gear tips, the A/B player (44.1 -> 48 kHz level, pitch and distortion, FREE / CUE / SYNC, loading and ejecting, the length limit at 96 kHz, a rate change before the first play, rendering while another thread loads, ejects and seeks), typed values (decimal comma, thousands, units, empty entries), a stalled server (cancelled in under 2 s, nothing killed), audio files with impossible sample rates or headers that crash or hang JUCE's readers (refused before reading), damaged WAV / AIFF / FLAC / Ogg / MP3 data through every decoder (`AUDIOCOLOR_FUZZ_ROUNDS` sets how many per format; 300 by default), an unreadable reference library (kept, not overwritten) and what the security panel states. `--dump-genres <file.tsv>` exports the library (used to generate GENRES.md).
- `AudioColorHostTest <UTILITYZER.vst3>` - loads the VST3 like a DAW: zero latency, what it opens with (everything off, dither too), the tail it reports live and in an export, bit-transparency at 44.1/48/96/192 kHz and odd block sizes, 74 feature states including every listen mode, every pitch algorithm, delta and dither mode, all three converters at free rates down to 1 Hz / 1 bit, width solo / mute, input gain and the phase knob crossing 0°, mono in / out, state save/restore, every parameter's text typed back in, host bypass, zero-length blocks and blocks larger than announced, offline rendering, no denormal slowdown in silence, a block of NaN / infinity / 1e30 from upstream with 21 feature states (good audio again within a second), the latency it reports as PITCH goes on and off, four instances on four audio threads while editors open and close, the editor running while audio streams on another thread.
- `AudioColorSnapshot --processor-tests` - 66 checks on the processor itself: Listen L / R / Mid / Side matrices, bit-depth output on the exact grid with the error against theory (with and without dither), the three sample-rate converters (images, aliasing, band limit), width solo / mute, NaN / infinite / huge input, the phase APPLY TO switch (no click), the sample-rate delta (time-aligned: only what the conversion removes), switching the converter on and changing it while playing (no dip, burst or dropout), every step of the gain knobs (0 dB is exactly 0, also on Apple Silicon), the UNITY GAIN knob link (switching on, both directions, host gestures, jumps, restored sessions, both knobs moved from two threads at once without a deadlock), all-soloed / all-muted bands cancelling, every display setting surviving a save and reload, saving and loading on other threads than the window's, damaged sessions (junk, cut short, bit flips, NaN / infinite / empty values, another plug-in's session), NaN automation, random automation of every parameter at three sample rates, 22.05 to 384 kHz sessions with every filter on, dither off by default (and kept in older sessions that use it), an export with the A/B reference selected (it holds your master, bit for bit), a loaded state replacing everything (a reference that is missing, still loading or not there any more), and PITCH: the latency the host is told (at once, also when a session is loaded into a running plug-in), the host's bypass, the A/B reference in SYNC, broken input while bypassed.
- `AudioColorSnapshot <dir>` - renders the interface to PNG with a synthetic track (both pages, zoom levels, A/B, the Bass Room views, the security panel, hover help and the HOW IT WORKS window, the correlation meter in motion), checks that every control's help entry exists, drives the hover help through a real window (rest, travel to the bubble, click, Esc, click outside), drags crossover lines in the spectrum and width views with the mouse (the line stays exactly under the pointer, the width knobs don't move, a parameter jump glides without overshoot), migrates a pre-1.4 session, repairs a damaged one, opens the window at the size the screen allows (and keeps a size you chose), checks the oscilloscope's defaults, cost and redraws (none without new audio, zoom while frozen), types values into every kind of field, turns the pitch knobs with the mouse, the wheel (notch by notch, as Windows and Linux report it) and a trackpad, moves every knob and slider with and without Shift, clicks the last solo / mute of a band row, stresses the audio and GUI threads together, and goes through the genre browser with mouse and keyboard (every genre on its page exactly once, no overlaps, no scrolling, no name cut off, search by genre, artist and without accents, arrow keys, the references of another computer) and the menus and dialogs (their look, Esc, the keyboard going back to the DAW, a share text pasted, the question before songs are deleted) and what the host hears when a knob is grabbed and let go.
- `AudioColorSnapshot --genre-browser <dir>` runs that last part alone.
- `AudioColorSnapshot --monkey [events] [seed]` - random clicks, drags, wheel turns, keys, menu choices, dropped files, window sizes, reopened windows and reloaded sessions, while another thread streams audio, writes automation and changes the sample rate and block size: nothing may crash, hang or break the audio.
- `Tests/daw/ardour.sh <UTILITYZER.vst3>` - a real DAW, run without a screen: [Ardour](https://ardour.org) records a tone with a click every quarter of a second, puts the plug-in on the track, automates it, saves, opens the session in a new process and exports it. The same recording upside down on a second track has to cancel the result to nothing - with PITCH on at 0 as well, which takes a latency that is right to the sample. Then every pitch algorithm (tone and clicks where they belong), automation of the gain and of the pitch, and PITCH switched on and off while the song plays.
- `Tests/daw/validator.sh <UTILITYZER.vst3>` - builds Steinberg's own VST3 validator from their SDK and runs its extensive tests (537).

---

## Notes
- **Frame rates:** the oscilloscope takes up to 240 pictures per second, each only when new audio has arrived, so the host's block rate (about 94 blocks per second at 512 samples and 48 kHz) and your monitor (60, 144, 165, 240 Hz...) decide how many you see; its status line shows the setting and the frames shown.
- **Name:** DAWs list the plug-in as *UTILITYZER* by *AudioColor*. It keeps the plug-in ID of the pre-release builds (which were called AudioColor), so their sessions load unchanged.
- **JUCE patch:** `patches/juce-vst3-oversized-blocks.patch` makes JUCE's VST3 wrapper grow its buffer when a host sends more samples than it announced (outside the VST3 rules, but some hosts do) instead of overflowing it. CMake applies it automatically.
- **Windows binaries:** the release builds come from Visual Studio (the newest on GitHub's Windows runners) with JUCE 8 (GPU drawing), have the C++ runtime built in (no Visual C++ Redistributable needed; CI checks the DLL's imports) and carry ASLR (high-entropy), DEP, Control Flow Guard and the CET shadow-stack flag. A MinGW cross-build (JUCE 7.0.12) is supported too, mostly for testing under Wine; it has ASLR and DEP.
- **"Second window" = second page:** the utility opens in the same plugin window (UTILITY tab), so it works in every DAW without extra windows.
- **Bass definition:** in Compare, the Bass Room readouts and the GENRES scales, "bass" means below 120 Hz (Butterworth 24 dB/oct).
- **Tuning genres:** edit `Resources/Genres/genres_*.txt` (format explained at the top of the first file) and rebuild; archetypes are in `Source/coach/GenreTaxonomy.cpp`.
- **Look:** colours, panel geometry and the analyzer gradient live in `Source/gui/Theme.h`.
- **Fonts:** Chakra Petch (text) and Oxanium SemiBold (numbers), embedded, SIL Open Font License 1.1 (`Resources/Fonts`). Their vertical metrics are unified in the files (hhea = typo = win), so every platform draws them at the same size.

## Project layout
```
Source/
  PluginProcessor.*        audio path, parameters, delta routing, state
  PluginEditor.*           header, analyzer and utility pages
  dsp/                     LoudnessMeter, TruePeakMeter, StereoMeter, BandSplitter, ButterworthFilter, NumberText (typed numbers),
                           BassCoachAnalyzer, BassImpactMeter, KeyDetector (key + scale), FormatPreview (SRC + bit depth + dither),
                           EllipticDesign (elliptic anti-alias filters),
                           PitchShifter (hit finder, spectral and spliced engines), RealFft,
                           UtilityProcessor (pitch, DC, polarity, phase, width, gain, unity gain, deltas), SampleRing
  coach/                   GenreProfiles, GenreTaxonomy (genre library), BassCoach (feedback), References,
                           ReferenceLinks (links, metadata, previews), ReferenceAnalyzer,
                           ReferenceSession (preview / system-audio capture / file),
                           BassHardness (energy / loudness scales), RoomTips, ReferencePlayer (A/B)
  system/                  SystemSecurity (what the build supports and how it is protected)
  gui/                     Theme, AnalysisHub, SpectrumView, ScopeView, LoudnessPanel, BandStrip, BassPanel,
                           CoachPanel (Feedback / Compare), ReferenceDialog, ChainPanel, UtilityPanel, WidthPanel,
                           VectorScope, PreviewPanel, DeltaPanel, DeltaButton, GenreBrowser, ABPanel, SystemPanel, ScalePanel,
                           CorrelationMeter, CrossoverAnimator (crossover line motion), FineSlider (Shift = ten times finer),
                           HelpTexts (the explanations), HelpBubble (hover bubble + window)
Resources/Genres/          the genre library (plain text, embedded)
Resources/Fonts/           Chakra Petch, Oxanium (+ their licences)
Tests/                     DspTests, PitchTests, HostTest, RenderSnapshot, ProcessorTests, BrowserTests, MonkeyTest
packaging/                 Windows installer (NSIS), macOS package, Linux archive, installer artwork
patches/                   the JUCE fix applied at configure time
docs/screenshots/          the pictures in this README
```

## License

Copyright (C) 2026 AudioColor.

UTILITYZER is free software: you can redistribute it and/or modify it under the terms of the
**GNU General Public License** as published by the Free Software Foundation, either version 3 of
the License, or (at your option) any later version. It is distributed in the hope that it will be
useful, but **without any warranty**; without even the implied warranty of merchantability or
fitness for a particular purpose. See [LICENSE](LICENSE).

It is built with the [JUCE](https://juce.com) framework (used under its open-source licence) and
includes the VST 3 SDK, FLAC, Ogg Vorbis, zlib, libpng, libjpeg, HarfBuzz, SheenBidi and the
Chakra Petch and Oxanium fonts; their licences are in
[THIRD-PARTY-NOTICES.txt](THIRD-PARTY-NOTICES.txt). VST is a registered trademark of Steinberg
Media Technologies GmbH. Version history: [CHANGELOG.md](CHANGELOG.md).
