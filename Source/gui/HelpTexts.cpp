#include "HelpTexts.h"

namespace help
{
namespace
{
const Entry entries[] = {
//==============================================================================
{ "lufs", "Loudness (LUFS)", R"(Loudness as the ear roughly hears it, measured the way broadcasters and streaming services do (ITU-R BS.1770-4 / EBU R128).

## How it is measured
Each channel first passes the K-weighting filter: a high shelf centred near 1.7 kHz that lifts the treble by about 4 dB (an acoustic model of the head) followed by a high-pass near 38 Hz (the ear's low sensitivity to deep bass). The mean square of the filtered channels is summed and converted: loudness = -0.691 + 10 log10(sum) LUFS.

MOMENTARY averages the last 400 ms, SHORT-TERM the last 3 s; both update every 100 ms. INTEGRATED covers the whole song since RESET: 400 ms blocks overlapping by 75 %, ignoring blocks below -70 LUFS (silence) and then blocks more than 10 LU below the average of the rest (quiet passages count less).

## What it affects
Streaming services turn songs down (or sometimes up) to a reference loudness. A master far louder than the reference just gets turned down - so extra loudness costs dynamics and gains nothing. Use the target menu to see how far your master is from a service's reference.

## Tips
Read integrated loudness over the whole song (RESET, then play it from the start). Momentary and short-term are for finding the loudest and quietest sections.)" },

{ "lra", "Loudness range (LRA)", R"(How much the loudness changes between the sections of a song, in LU (EBU Tech 3342).

## How it is measured
The 3-second short-term loudness is sampled every 100 ms through the whole song. Values below -70 LUFS and values more than 20 LU below the average are discarded; LRA is the distance between the 10th and the 95th percentile of what remains - so the quietest 10 % and the loudest 5 % (fades, one-off peaks) don't count.

## What it affects
LRA describes macro-dynamics: verse versus chorus, breakdown versus drop. It is not about transients (that is the crest factor / PLR). Dense club and rap masters often sit at 2-6 LU, pop at 4-8 LU, film and classical can exceed 15 LU. A very low LRA means every section hits equally hard - the drop loses its contrast.)" },

{ "truepeak", "True peak", R"(The highest level the analogue waveform reaches between the samples - what a DAC or a lossy decoder will actually produce.

## How it is measured
The signal is oversampled 4{x} with a Kaiser-windowed polyphase interpolator (the BS.1770-4 Annex 2 method) and the peak of the interpolated signal is taken. Sample-peak meters only look at the stored samples and can read 0 dBFS while the reconstructed wave goes above it ("inter-sample peaks").

## What it affects
Inter-sample peaks clip in DACs and, more importantly, in lossy encoders: AAC, MP3 and Opus rebuild the waveform and their overshoot adds to it. Keeping a master at or below -1 dBTP (about -2 dBTP for very loud masters) avoids that distortion after upload. Red above -1 dBTP, yellow above -2 dBTP.)" },

{ "plr", "PLR (peak to loudness ratio)", R"(True peak minus integrated loudness, in LU: how much headroom the song's peaks keep above its average loudness - the song-level crest factor.

## Reading it
A low PLR (5-7 LU) means the master is heavily limited or clipped: the peaks have been brought right up to the average. A high PLR (12-18 LU) means open, punchy transients. Since services turn loud songs down, a master with a higher PLR often sounds more powerful after normalisation than a squashed one at the same playback loudness.)" },

{ "correlation", "Phase correlation", R"(How similar the left and right channels are, from +1 to -1.

## How it is measured
The Pearson correlation of L and R: the average of L{x}R divided by {sqrt}(average L{2} {x} average R{2}), each average a running mean with a 300 ms time constant. +1 = identical channels (mono), 0 = unrelated channels (very wide or decorrelated sound), -1 = one channel is the other inverted.

## What it affects
Everything below zero partly cancels when the song is summed to mono - phone speakers, club systems, smart speakers, many Bluetooth speakers. Short dips from wide reverbs are normal; a song that sits below zero, or a low end that isn't close to +1, will lose energy and punch in mono.

## The meter
The indicator glides with the value and its colour follows it: green near +1, yellow around 0, red when the channels go out of phase - then the meter pulses red.)" },

{ "loudness.target", "Loudness target", R"(Shows how far the integrated loudness is from a reference: the LU number under LUFS is your loudness minus the target.

## What the targets mean
Streaming platforms normalise playback: a song louder than their reference is turned down by the difference (and some turn quiet songs up only as far as their peak headroom allows). Broadcast standards (EBU R128 -23 LUFS, ATSC A/85 -24 LKFS) are delivery requirements.

## Reading it
+3 LU against a -14 LUFS reference means the service will play your master about 3 dB quieter than you hear it here. That is not a problem by itself - but the dynamics you gave up to be louder do not come back. The readouts turn green within 1 LU of the target and yellow within 3 LU. The target only moves the reading; it never changes the audio.)" },

//==============================================================================
{ "spectrum", "Spectrum analyzer", R"(The frequency content of the signal right now: bass on the left, treble on the right, level in dB. Drag the crossover lines to move the band crossovers; double-click to clear the peak hold.

## How it works
The newest samples are multiplied by a Hann window and transformed with an FFT; the power of each bin is scaled so a full-scale sine reads 0 dB. Bins are smoothed in time (fast attack, the RESPONSE release), then drawn on a logarithmic frequency axis with the display tilt applied. The colour follows frequency: red bass, orange and yellow mids, green treble.

## Limits to know
An FFT trades frequency resolution against time resolution: at 48 kHz an 8192-point FFT has 5.9 Hz bins but looks at 170 ms of audio. The window spreads each pure tone over a few bins. What you see is a power spectrum of a short moment - for tonal balance, compare averages (longer response) against references.)" },

{ "fft.size", "FFT size", R"(How many samples each analysis looks at.

Bin spacing = sample rate / FFT size, and the window lasts FFT size / sample rate seconds. At 48 kHz: 2048 points = 23 Hz bins over 43 ms (fast, blurry bass), 8192 = 5.9 Hz over 171 ms (the default), 32768 = 1.5 Hz over 683 ms (resolves single bass notes, slow to react).

Use large sizes to tell bass notes and room modes apart, small sizes to watch transients.)" },

{ "tilt", "Display tilt", R"(Rotates the spectrum display around 1 kHz by 0, 3, 4.5 or 6 dB per octave. Display only - the audio is untouched.

Music naturally loses energy towards the treble (pink noise falls 3 dB per octave). With 4.5 dB/oct a well-balanced mix looks roughly flat, so humps and holes stand out instead of the general slope.)" },

{ "range", "Display range", R"(The vertical span of the spectrum: 60, 90 or 120 dB below full scale. A small range magnifies the top of the spectrum; a large one shows quiet details such as noise floors or dither. Display only.)" },

{ "response", "Response (release)", R"(How fast the spectrum falls back after a peak, in milliseconds. The curve rises almost immediately (attack time constant 12 ms) and decays with this time constant. Short values show the music moving; long values (1-3 s) average it into a tonal balance you can compare with a reference.)" },

{ "peakhold", "Peak hold", R"(Keeps the highest level each frequency has reached, as a thin curve over the live spectrum, and lets it sink slowly (12 dB per second) - useful for spotting the loudest bass note or a resonance that only flashes by. Double-click the spectrum to clear it.)" },

//==============================================================================
{ "scope", "Oscilloscope", R"(The waveform itself - what the speaker cone does - redrawn up to 240 times per second, smoothly and without altering a single sample.

## Speed
The scope looks for new audio up to 240 times per second (REFRESH) on its own timer, takes a new picture only when new audio has arrived (or a setting changed), and repaints only itself. The system shows each repaint at the monitor's next refresh, so the frames you actually see are capped by the display (60, 144, 165, 240 Hz...) and by how often the host delivers audio (512-sample blocks at 48 kHz = about 94 per second). The status line shows both: HZ = the refresh setting, FPS = frames shown.

## Anti-aliased drawing (the samples are never altered)
When there are more samples than pixels, each pixel column shows the minimum-to-maximum range of its samples (with a brighter RMS core), drawn as one smooth band - dense audio can't alias into false patterns. When there are fewer samples than pixels, the line between samples is the band-limited curve a DAC would produce (windowed-sinc interpolation, display only); it passes exactly through every sample, and the real sample points are marked once they are far enough apart.

## Colour and trigger
The colour follows the spectral content of each moment (four-band envelope split: red = bass ... green = treble). TRIGGER locks the start to a rising zero crossing of a low-passed copy, so periodic bass waves stand still.)" },

{ "scope.window", "Scope window", R"(How much time the oscilloscope shows, 1 ms to 2 s. A few milliseconds show single cycles of mids and highs; 20-60 ms show bass cycles (a 55 Hz wave lasts 18 ms); hundreds of milliseconds show the envelope of kicks and notes.)" },

{ "scope.refresh", "Scope refresh rate", R"(How often the oscilloscope looks for new audio and takes a new picture, 1 to 240 Hz (240 by default). Higher = less delay between the audio and the picture: at 240 Hz each frame is at most about 4 ms behind. Two things cap what you actually see: the monitor (shown as FPS), and the host, which delivers audio in blocks - a new picture is only taken when a new block has arrived (512 samples at 48 kHz = about 94 per second), so nothing is redrawn for nothing.)" },

{ "scope.zoom", "Scope zoom", R"(Vertical magnification, {x}1 to {x}32. Use it on quiet material, or to look at a delta signal or a fade-out in detail. Samples beyond the frame are clipped on screen only.)" },

{ "scope.trigger", "Trigger", R"(Starts each picture at a rising zero crossing (with hysteresis, so noise can't fire it) of a 180 Hz low-passed copy of the signal. Periodic waves - bass notes in particular - then stand still instead of scrolling. TRIG LOCK means a crossing was found; FREE RUN means it wasn't.)" },

{ "scope.freeze", "Freeze", R"(Holds the current picture so you can study it. The audio keeps playing.)" },

//==============================================================================
{ "bands", "Band split", R"(Divides the spectrum into up to 6 bands, each with its level, its correlation, SOLO and MUTE.

## How it works
Linkwitz-Riley crossovers (24 dB/octave, 4th order): at each crossover the two bands are -6 dB and in phase, so the bands add back to a flat magnitude response (an all-pass in phase). Drag the crossover lines on the spectrum to move the crossovers. With nothing soloed or muted, the plug-in output is untouched (bit-transparent).

## Use
Solo a band to hear what lives there - the 60-200 Hz band is where most low-end muddiness and room problems sit. The per-band correlation shows which range carries out-of-phase content.)" },

{ "view", "View", R"(What the displays show (not what you hear): STEREO, LEFT, RIGHT, MID = (L + R) / 2, SIDE = (L - R) / 2, or M+S (mid and side together). Mid is what survives in mono; side is the stereo difference that cancels in mono.)" },

{ "listen", "Listen", R"(What you hear: STEREO, L (the left channel on the left speaker only, the right speaker silent), R (the right channel on the right speaker only), MID (the mono sum, what a phone or club system keeps) or SIDE (only the difference - reverbs, wide synths, anything that would cancel in mono). Listening to SIDE is the fastest way to hear phase problems and stereo-widened bass.)" },

{ "reset", "Reset", R"(Clears all statistics: integrated loudness, LRA, maximum peaks, the feedback analysis and the bass statistics. Press it, then play your song from the start for whole-song readings.)" },

{ "chain", "Signal chain", R"(What the plug-in itself does to the audio, in order: pitch > input gain > DC filter > polarity > phase offset > multiband width > unity gain > output gain > DC offset > sample-rate preview > bit-depth preview. The meters read the output of the utility (before the format preview). NEUTRAL means bit-transparent.)" },

//==============================================================================
{ "bass.room", "Bass Room", R"(A magnifier for the low end, up to the cutoff (20-800 Hz).

SPECTRUM: a zoomed bass spectrum with a note grid, the dominant note and how far it is from equal-tempered tuning (cents), plus a triggered scope of the bass alone. GENRES: how hard your bass is compared with every genre in the library. TIPS: how to judge the bass on gear or in a room you can't trust.

The readouts under the views use bass = below 120 Hz (Butterworth, 24 dB/oct): BASS LUFS-S is the K-weighted short-term loudness of the bass alone, BASS VS MIX its distance from the whole mix's loudness, BASS PEAK its peak level, and MONO <120 the correlation of the low end (it should be close to +1).)" },

{ "bass.cutoff", "Bass cutoff and slope", R"(The upper edge of the bass compartment and how steeply it is cut.

The slopes are Butterworth low-pass filters of order 1 to 16 (6 to 96 dB per octave) - maximally flat in the pass band, -3 dB at the cutoff. Brickwall is a 32nd-order Butterworth (192 dB/oct): it keeps zero latency but rings longer near the cutoff (a minimum-phase filter can't be both that steep and short). The filter only feeds the Bass Room display and LISTEN; it never changes your output unless LISTEN is on.)" },

{ "bass.fft", "Bass Room FFT and response", R"(Resolution and speed of the Bass Room spectrum, separate from the main spectrum.

The Bass Room analyses a copy of the signal decimated to about 3 kHz, so its FFT sizes reach much finer frequency steps than the main spectrum: bin spacing = 3000 / FFT size. 1024 points = 2.9 Hz bins over 0.34 s (fast, follows each note), 4096 = 0.7 Hz over 1.4 s (the default: semitones apart even at 30 Hz), 16384 = 0.18 Hz over 5.5 s (resolves beating between a kick and an 808 a few hertz apart, very slow).

RESPONSE is how fast the curve falls back after a peak (release, 20 ms - 3 s); it rises within about 30 ms. Short values follow the bass line note by note, long values average it into the low-end balance you can compare with a reference.)" },

{ "bass.listen", "Bass listen", R"(Replaces the output with the bass compartment only (cutoff + slope). Use it to hear note lengths, overlaps between kick and 808, and whether the bass notes are equally loud - things a room can hide.)" },

{ "bass.genres", "How hard is the bass?", R"(Your bass is placed on two scales against every genre in the library.

## ENERGY
The bass's share (below 120 Hz) of the mix's raw, unweighted power: 10 log10(bass power / mix power). This is what moves speaker cones, drives the limiter and uses up headroom. 0 dB = the bass is everything; -3 dB = half of the power.

## LOUDNESS
The same share K-weighted like LUFS: how much of the loudness you hear comes from the bass. K-weighting discounts the deep sub (about -5 dB at 40 Hz), so this sits below the energy share - the more sub, the bigger the gap.

## The genres
Each genre's loudness range is its target. Its energy range is derived from the same profile: a band-by-band spectrum model is passed through the K-weighting and the 120 Hz split, which gives the energy-loudness gap (about +2 dB for trap). The tests check the model against the plug-in's own meter. The grey histogram is where the genres sit; violet is your Feedback target's range, cyan your mix, amber the A/B reference. HARDER gives the share of genres your bass beats on each scale.)" },

{ "bass.tips", "Monitoring tips", R"(Small speakers and untreated rooms lie about bass in predictable ways - choose what you listen on and the tips follow your measurements.

## Why rooms lie
Between parallel walls, sound reflects back on itself and forms standing waves at f = n {x} 343 / (2 {x} distance) Hz (a 4 m room: 43, 86, 129 Hz...). At some seats those frequencies add up (peaks of 10-15 dB), at others they cancel (nulls). Move your head 50 cm and the bass changes. Bass traps (thick porous absorbers in the corners) damp the modes; the seat matters even more - about 38 % of the room length from the front wall is a common starting point, never the exact middle.

## Why small speakers lie
A 5-inch monitor rolls off around 50-60 Hz, laptops below 150 Hz, phones below 300 Hz. Below that you hear only the harmonics, so the tendency is to keep adding sub you can't hear. The shaded part of the bass spectrum is what your gear can't reproduce - trust the meters there.)" },

{ "scale", "Scale analyzer", R"(The key and scale of the music: which note is home, major or minor, which scale fits best and how the song is tuned. SONG reads everything since RESET, LIVE the last few seconds.

## How it is measured
The mono sum is low-passed and decimated to about 11 kHz and analysed with a Hann-windowed 8192-point FFT every 0.18 s - 1.4 Hz resolution, fine enough to separate semitones even at 55 Hz. Every spectral peak between 28 Hz and 4.5 kHz is placed exactly (a parabola through the log magnitudes). A harmonic sieve takes out the overtones that would fake other notes - the 3rd, 5th and 7th harmonics of a note sound a fifth, a major third and a flat seventh above it - while a real note played there is louder than an overtone and keeps its weight. The peaks fill 12 pitch classes (a chromagram), weighted towards 80 Hz - 2 kHz where the tonal content lives, plus a separate bass chromagram below 200 Hz. It runs inside the plug-in, so whole songs are measured with the window closed.

## Tuning
Where the peaks sit between the equal-tempered semitones gives the tuning: the circular mean of their deviations, in cents from A = 440 Hz. Songs tuned to 432 Hz or a few cents sharp still map to the right notes.

## Key
The chroma is compared (Pearson correlation) with the 24 rotations of two published key profiles - Krumhansl and Kessler's listening tests and Temperley's corpus statistics - and the two are averaged. Relative keys share all their notes (A minor and C major), so the bass decides between them: each candidate gains in proportion to how much of the bass sits on its tonic. MATCH is that score; above about 80 % the key is clear.

## Scale
With the tonic fixed, every scale - major, natural, harmonic and melodic minor, Dorian, Phrygian, Phrygian dominant, Lydian, Mixolydian, the pentatonics and blues - is scored on the notes that are actually there: a note counts once it clearly rises above the chroma's floor, a scale earns its present notes and pays for present notes it lacks and for its own notes that are missing. When two scales fit almost equally, both are named. The bars show the 12 pitch classes: the tonic in yellow, the scale's notes lit.

## Limits
A key from a full mix is an estimate: modal music, key changes, atonal or very percussive passages and heavy distortion lower the MATCH. Use LIVE to follow a key change; for a whole song press RESET and play it from the start.)" },

{ "bass.gear", "Your monitoring", R"(What you listen on sets which part of the bass you can actually hear. The Bass Room spectrum shades the range below your gear's limit, and the TIPS view adjusts its advice (headphones get no room advice; speakers get the seat and bass-trap techniques).)" },

//==============================================================================
{ "feedback", "Feedback", R"(Plain-language findings about the low end, judged against a target.

## How it works
The analysis splits the signal into sub (30-60 Hz), low bass (60-120 Hz), upper bass (120-250 Hz) and low mids (250-500 Hz) and compares each band's level with the 500 Hz - 2 kHz reference region, so the balance is independent of how loud the song is. It also measures mono compatibility per band, punch (crest factor of the bass), consistency (how much the bass level moves between notes), rumble below 30 Hz and standout notes (from the note map).

Each value is compared with the target's range: a genre (informed estimates), the average of your reference songs with a tag (mean and spread), or one song. WHOLE SONG integrates since RESET; LAST SECONDS follows the music.

## Choosing the target
Click it to open the genre browser: families on the left, their groups as tabs, all genres of a group on one page, your own references first. Point at a genre to see who makes it, its targets and how to master it; type to search for a genre or an artist.

## Reading it
Problems first, then things to check, then what is fine. Every finding states the measured value, the target range and what typically causes it in an untreated room.)" },

{ "compare", "Compare", R"(Your bass statistics next to the target's, row by row: mix loudness, bass loudness, bass vs mix (LU), bass impact (how many LU the bass adds to the mix's loudness), bass share, bass RMS, bass peak, bass peak vs mix peak (above 0 dB the bass waveform is being squared off by clipping or limiting), bass crest (punchy vs flattened) and true peak.)" },

{ "reference.add", "Add a reference", R"(Measures a song and saves its statistics under a genre tag - from a streaming link, an audio file, or the track playing in your DAW. Three to five songs of a genre give UTILITYZER a real average and spread to judge your mix against.

STREAMING LINK - TWO WAYS
ANALYSE PREVIEW (instant): streaming services publish an official 30-second preview of every song. Spotify links use Spotify's own; other links are matched by title and artist to the same song in Deezer's open catalogue (live versions, covers and remixes are skipped unless you asked for one). The MP3 is fetched and analysed in memory in a second or two - nothing plays and nothing is saved. A preview is usually the hook, as a lossy MP3, so it is a close but not exact target: loudness and the bass/mix balance of the chorus, a true peak that includes MP3 overshoot.

MEASURE (the whole song, silently, in the background, Windows): the whole song can only come from the player itself - services encrypt full songs (DRM) and their terms forbid downloading them. So UTILITYZER measures what a Windows output plays (WASAPI loopback) and keeps only the statistics. To make it silent, send the player to an output you don't listen to: Windows Settings > System > Sound > Volume mixer > the app (Spotify, your browser) > Output device - a spare output, or a free virtual cable such as VB-CABLE. Pick the same output under CAPTURE FROM, press MEASURE, then play the song. It runs in the background: close the window and keep working; AUTO-STOP ends it 4 s after the music stops.

Turn the player's volume normalisation off and its volume to 100 %, otherwise you measure the player's level instead of the master's.)" },

//==============================================================================
{ "ab", "A/B reference player", R"(Plays a reference song inside UTILITYZER so you can switch between A (your master, through the whole chain) and B (the reference) instantly.

## How it works
The file is decoded into memory (up to 12 minutes) on a background thread, analysed (loudness, bass statistics) and converted to the session's sample rate with a windowed-sinc interpolator (Kaiser window, 512 phases; distortion and aliasing measure about -100 dB in the tests). Switching crossfades over 30 ms.

The reference replaces the signal after the meters: loudness, Feedback and Compare keep measuring your master, so B never pollutes your statistics. The spectrum, the scopes and the Bass Room readouts show what you hear. An export (offline render) always contains A, even with B still selected.

## Modes
FREE plays the reference on its own and continues where you left it. CUE restarts it at the cue point every time you press B. SYNC follows the DAW's playhead (project 0:00 plays the cue point) - for versions of the same song. Right-click the waveform to set the cue point.)" },

{ "ab.match", "Loudness match", R"(Turns the reference to your master's loudness before you hear it.

The gain is your master's integrated loudness (short-term until there's enough of it) minus the reference file's integrated loudness, limited to -30..+12 dB and smoothed; a fast peak limiter keeps a boosted reference from clipping.

Why: the ear judges louder as better - 1 dB louder already sounds fuller and brighter. Comparing at matched loudness is the only way to judge tone, bass weight and punch honestly. Turn it off to hear how much louder or quieter the reference really is.)" },

//==============================================================================
{ "utility.gain", "Input and output gain", R"(INPUT gain comes first in the chain, right after PITCH - before the DC filter, polarity, phase and width. OUTPUT gain is the last, after unity gain. Both go from -24 to +24 dB, smoothed so moves never click; each 0 dB button resets its own knob.

With UNITY GAIN on, the two knobs counter-move: turn the input up 6 dB and the output turns down 6 dB (and the other way round), so they always cancel and you see it on the knobs. With UNITY GAIN off they are independent and simply add up (NET). With nothing engaged the plug-in is bit-transparent at 0 dB.)" },

{ "utility.unity", "Unity gain", R"(Keeps the output exactly as loud as the signal that came in, whatever the utility does - the input gain included.

The gain knobs counter-move: switching it on sets the output to minus the input, and from then on turning either knob turns the other the opposite way - also under automation, with the window closed, and the host records both. Both gains ramp alike, so turning them never pumps. Everything else (pitch, width, phase, polarity, DC) is matched by loudness: the input with its input gain and the output are both K-weighted (like LUFS), their mean square is tracked, and the difference becomes a smoothed correction (MATCH). NET = MATCH (the knobs cancel). To trim the level, switch UNITY GAIN off.

Why: the ear prefers louder, so any change that makes things louder sounds "better". Unity gain removes that bias - you hear what width, phase or polarity really do.)" },

{ "utility.pitch", "Pitch", R"(Moves everything up or down by up to 12 semitones (an octave). Tempo, length and timing stay.

## Using it
Turn a knob: PITCH switches itself on. SEMITONES moves one semitone at a time, the way a key changes. CENTS adds hundredths of a semitone, up to a full one either way: one cent at a time, a tenth of one with Shift held. Type an exact value into either box (-3, or -31.8 for 432 Hz tuning). Double-click goes back to 0. The line above the knobs shows both together, and the SCALE panel on the analyzer page the key and the tuning you end up in.

## Which algorithm?
VOCAL is for a voice on its own. Its formants - the resonances of the mouth and throat that make a voice sound like that person - stay where they are, so there is no chipmunk and no monster, and it stays as loud as it was.
MELODY is for chords, keys, pads and strings: the cleanest notes.
MODERN is for a whole beat or a finished master, everything at once.
CLASSIC works the way the first digital pitch shifters did, with splices. Very punchy; best on basses and single notes, a little rough on chords.
BEATS is for drum loops with 808s.
SAMPLER repeats fixed 40 ms cycles like the hardware samplers of the 90s. Gritty on purpose, and too coarse to tune by cents.

## How it works
MODERN, MELODY, VOCAL and BEATS are phase vocoders. Short overlapping grains of the sound are taken apart into their partials, turned so that every partial runs on smoothly from the grain before, put back together and played at the new speed. A long window tells neighbouring notes apart better, a short one keeps drums tighter: MELODY uses 100 ms, MODERN 64 ms, VOCAL 43 ms, BEATS 64 ms below 254 Hz and 43 ms above. VOCAL also keeps the pulses of the vocal cords in step.

What usually suffers is the attack of a drum: spread over a whole window it turns soft. So a detector looks for every hit ahead of time, and around each one the grains are lined up to play it exactly at its own moment, untouched. Whatever has to be repeated or left out comes from between the hits.

## Latency
Seeing the hits ahead takes time: while PITCH is on, the plug-in is 120 ms behind its input - always the same, whatever the knobs and the algorithm say. Your DAW is told and shifts the other tracks to match, so an export is in sync to the sample; only live playing through the plug-in feels the delay. Switching PITCH on or off can make some DAWs hiccup once. With PITCH off there is no delay, and with it on and both knobs at 0 the sound is the input, bit for bit.

## Tips
Small moves sound best: up to about 3 semitones is close to invisible, an octave always leaves traces. A higher pitch can raise the peaks, so check the true peak after it.

Both knobs can be automated. DAWs that send automation together with the audio, the way VST3 means it, let you hear a change exactly where you drew it. A few send it when the audio comes out of the plug-in (Ardour does): there you hear it 120 ms later.)" },

{ "utility.polarity", "Polarity", R"(Multiplies a channel by -1: every sample keeps its size and changes sign.

This is not a phase shift (it is the same at every frequency and has no delay). Flipping one channel turns the mid into the side and vice versa: correlation +0.8 becomes -0.8, and the mono sum cancels. Use it to fix a channel recorded inverted, or to check how much of a mix is mono.)" },

{ "utility.phase", "Phase offset", R"(Rotates the phase of every frequency by the same angle (0-360{deg}), with zero latency.

## How it works
Rotating every frequency by the same angle can't be done without delay, so - like every zero-latency phase rotator - UTILITYZER rotates an all-pass-filtered copy of the signal. A pair of IIR all-pass chains (8 first-order sections each) forms a Hilbert transformer: two versions of the signal 90{deg} apart from 20 Hz to 20 kHz (within 0.35{deg}). The output is A cos(angle) - H(A) sin(angle).

Between channels the rotation is exact: LEFT or RIGHT offsets one channel against the other by exactly the angle, and 180{deg} on one channel of a mono signal cancels it completely in the mono sum. Against the input, the waveform also carries the all-pass's own phase (most of it in the low end) - for an exact polarity flip use the {phi} buttons.

## Turning the knob
The angle always glides the short way round (350{deg} to 10{deg} turns 20{deg}, not 340{deg}). Passing through 0{deg} while you turn changes nothing; the all-pass is switched out only once the knob has rested at 0{deg} for a quarter of a second, and then the plug-in is bit-transparent again. DC and sub-sonic drift (below about 1 Hz) go round the rotator untouched: a Hilbert pair can't rotate DC, and an offset should not change with the phase knob.

## What it affects
The magnitude spectrum is untouched, but the waveform's shape changes: asymmetric peaks (kicks, brass, voices) can become more symmetric, often lowering the peak level by 1-3 dB for the same loudness - more headroom before the limiter. Applied to one channel only, it changes the phase relationship between L and R (and therefore the mono sum).)" },

{ "utility.dc", "DC offset and DC filter", R"(DC is a constant offset: the waveform sits above or below zero. You can't hear it, but it costs headroom (it is added to every peak) and can click at edits.

DC FILTER removes it from the input: a first-order high-pass at 4 Hz (6 dB per octave) - it also clears sub-sonic drift, and leaves the audible range untouched. DC OFFSET adds a constant to the output, -25 % to +25 % of full scale (fine steps near zero): to cancel an offset by hand, or to test how processors and limiters react to one. The filter works on the input, so it does not remove what the knob adds.

## The meters
IN is the DC of what comes in, before anything. OUT is the DC of what leaves - after the filter, both gains and the offset - so the knob shows up there within a second. Each is the average of the signal through cascaded averagers (IN: two of 1.5 s, OUT: two of 0.35 s), so the music's own low end averages out and only a real offset remains.)" },

{ "utility.bypass", "Utility bypass", R"(Turns every utility stage off at once (the format preview is separate). Use it to compare the utility's result with the input. While PITCH is on its delay stays, so the two are in step.)" },

{ "width", "Multiband stereo width", R"(Sets the width of up to 6 bands independently.

## How it works
Each band is split into mid (L + R) / 2 and side (L - R) / 2 and only the side is scaled: 0 % = mono, 100 % = unchanged, 200 % = side doubled. The bands are Linkwitz-Riley crossovers, so at 100 % everywhere the output is unchanged. Each band shows its measured correlation.

## What it affects
Narrowing the low end (MONO up to about 120 Hz) makes the bass identical in both speakers - stronger in mono, more stable in clubs and on vinyl. Widening the top adds air but lowers the correlation; past about 150 % side content grows louder than the original and mono playback loses it.

## Solo and mute
S under a knob plays only that band (several can be soloed), M plays the mix without it. The output is split again with the same Linkwitz-Riley crossovers, so the soloed bands add back exactly to the full mix. This is monitoring: the displays show what you hear, but the loudness and Feedback statistics keep measuring the whole mix.)" },

{ "vectorscope", "Stereo image (goniometer)", R"(Each sample is drawn as a dot at x = L - R, y = L + R (rotated 45{deg}, the broadcast convention): mono content forms a vertical line, a wide mix a broad cloud, out-of-phase content a horizontal spread. A phosphor trail fades the dots like an analogue CRT, dots carry the frequency colour, and auto-gain keeps quiet passages visible (shown as AUTO). Side / mid gives the energy ratio in dB, balance the left-right level difference.)" },

//==============================================================================
{ "delta", "Delta listening", R"(Plays only what an effect changes: its output minus its input (time-aligned).

## How it works
Every effect with a {delta} button can be the delta stage. Its input is kept, lined up with the effect's output (delayed by the effect's latency; for the sample-rate preview also given the filters' phase), and subtracted from its output; the difference replaces the plug-in output. When the effect is switched on or off, the delta fades with it. DELTA GAIN boosts it by up to +96 dB - enough to hear 24-bit dither - and a safety limiter at -6 dBFS keeps a boosted delta from being louder than the song. FIT sets the gain once so the current difference plays at about -30 dBFS.

The monitor shows the delta's spectrum and waveform. For the bit-depth stage it adds the theoretical noise curve of the chosen dither and scales the scope in LSBs; HOLD keeps a curve as a ghost so you can compare algorithms.)" },

//==============================================================================
{ "src", "Sample-rate preview", R"(Hear your song at another sample rate, in real time: any rate from 1 Hz to 192 kHz, with three converters.

## What a lower sample rate really does
A sampled signal can only hold frequencies below half its rate (Nyquist). Converting down and playing back through a proper converter keeps everything below that limit exactly and removes everything above - nothing else changes. So a correct conversion sounds like a very steep high cut: a 22.05 kHz file played on a good DAC is the original minus everything above 11 kHz. That is CLEAN. The "lo-fi" sound people associate with low rates comes from converters without filters - STEPPED and RAW.

## CLEAN converter
The signal is genuinely converted to the target rate and back. A 15th-order elliptic low-pass removes everything above 0.4535 {x} the target rate (20 kHz at 44.1 kHz) with 0.01 dB passband ripple and 100 dB of attenuation from half the target rate. Its analogue prototype is designed once (Jacobi elliptic functions); for each rate a bilinear transform prewarped at the passband edge gives the exact digital filter, so the filter follows the slider without resetting. Like an analogue filter it is minimum-phase, so close to the cutoff it also shifts the phase a little; the SRC {delta} leaves that shift out (its dry signal goes through an all-pass with the same phase) and plays only what the conversion removes or adds.

Down to 1/16 of the session rate the target samples are taken with a 64-tap Kaiser-windowed sinc and interpolated back the same way, at a constant 576-sample delay (12 ms at 48 kHz) so the timing never jumps while the rate moves. Below that, the band-limited signal is sampled with cubic interpolation and held (zero-order hold, like a real converter's output), then filtered again.

## STEPPED converter
The same clean sampling (no aliasing), but each low-rate sample is held until the next one and there is no output filter - like early samplers and filterless DACs. The steps add mirror images of the music around every multiple of the target rate, shaped by the hold's sin(x)/x response (at 8 kHz a 1 kHz tone gets images at 7 and 9 kHz, 17 and 19 dB down). This is the sound of the rate itself: the lower it goes, the more metallic and gritty.

## RAW converter
No filters at all: sample-and-hold at the target rate. Everything above half the target rate also folds back as aliasing - the sound of cheap converters and downsampler effects. At 1 Hz you hear one value per second.

At or above the session rate nothing changes: there is nothing above half the session rate to lose.)" },

{ "bits", "Bit-depth preview", R"(Hear your song at another word length: any value from 1 to 32 bits.

## How it works
The signal is quantised to steps of 2^(1-N) of full scale (16 bits: 1/32768). Fractional N gives the step sizes in between (12.5 bits = steps 1.41{x} larger than 13 bits). At whole bit depths the levels and the clipping are exactly those of an integer file (16 bits: -32768..+32767); below 2 bits the levels are kept symmetric (1 bit = -1, 0, +1). The tests check that every output sample lands on the N-bit grid and that the added error matches theory to 0.1 dB.

## What a lower word length really does
It adds one thing: the rounding error, up to half a step per sample. With dither that error is a steady hiss; without dither it follows the music and becomes distortion. Each bit lowers the error by 6.02 dB: TPDF hiss sits at about -6 dB {x} N dBFS (8 bits: -48 dBFS, 16 bits: -96 dBFS).

On a loud master that error hides under the music for a long way down - the readout under the slider shows how far under the mix it sits. 24 and 16 bits are inaudible; around 8 bits the hiss shows in quiet parts and fades; below about 6 bits it is obvious. At 1-3 bits there are only 3-8 levels, so most of what you hear is the error itself - that is what audio at such word lengths is. The slider is logarithmic (1, 2, 4, 8, 16, 32 bits evenly spaced) so the range where things change gets most of its travel.

Use the {delta} button and DELTA GAIN to hear exactly what is added.)" },

{ "dither", "Dither", R"(Dither is a tiny random noise added before quantisation.

## Why
Without it, the rounding error follows the signal: it becomes harmonic distortion, and on fades it turns into gritty noise that pumps with the music. Adding noise of the right statistics before rounding makes the error independent of the signal: a constant, steady hiss instead of distortion.

TPDF (triangular, 2 LSB peak to peak - the sum of two uniform random values) makes both the average and the power of the error independent of the signal; this is the standard. RPDF (one uniform value) only fixes the average: lighter noise, but its level still modulates with the music.

## Noise shaping
The other algorithms feed the total error (dither + rounding) back through a filter, which moves the noise spectrum: less noise where the ear is most sensitive (1-6 kHz), more where it is least (above 10 kHz). The total noise power rises, the audible noise drops.)" },

{ "dither.shape", "Dither algorithms", R"(All use TPDF dither except RPDF; the shaping filters are designed for the session's sample rate.

FLAT TPDF: white noise, the reference.
RPDF: rectangular dither, 1.8 dB lighter, but its noise level modulates with the music.
HIGH-PASS TPDF: the difference of successive random values; the dither noise rises towards the treble.
BASIC: gentle error-feedback shaping - a few dB less noise below 6 kHz, a little more above.
OPTIMIZED: noise held low and flat up to about 10 kHz, then pushed steeply above.
WEIGHTED: the noise follows the shape of the ear's threshold of hearing (Terhardt's curve) - deepest dip at 3-4 kHz, where hearing is most sensitive.
WEIGHTED 9-TAP: Wannamaker's published 9-coefficient psychoacoustic filter, designed for 44.1 kHz.

## How the shapers are designed
An ear-sensitivity weighting W(f) is turned into an autocorrelation; the Levinson-Durbin recursion (linear prediction) fits a minimum-phase filter A(z) with |A|{2} {~} 1/W. The quantiser's error is fed back so the white rounding error leaves through A(z): least noise where the ear is most sensitive. The delta monitor draws the theoretical curve next to the measured one.

Modelled on the dither modes of mastering limiters such as FabFilter Pro-L 2 (Basic, Optimized, Weighted), designed here from those descriptions, not their code.)" },

//==============================================================================
{ "system", "System and security", R"(TPM 2.0 and Memory integrity are features of Windows, not of applications.

Memory integrity (Core isolation, HVCI) runs the kernel's code-integrity checks inside a virtualised environment and refuses kernel drivers that aren't compatible. UTILITYZER is a user-mode VST3 plug-in with no drivers, so it runs unchanged with it on. The TPM stores keys for BitLocker, Windows Hello and the like; UTILITYZER doesn't use it.

What a plug-in can carry are user-mode exploit mitigations: ASLR (random load address, high-entropy on 64-bit), DEP (data can't be executed), Control Flow Guard (indirect calls checked against valid targets) and CET shadow-stack compatibility (return addresses checked by the CPU). The released Windows builds have all of them; it is checked on the finished file before every release.

UTILITYZER states facts about itself only: it doesn't look at your PC's TPM, its security settings or your DAW.)" },
};
} // namespace

const Entry* find (const juce::String& id)
{
    if (id.isEmpty())
        return nullptr;
    for (const auto& e : entries)
        if (id == e.id)
            return &e;
    return nullptr;
}
} // namespace help
