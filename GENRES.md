# UTILITYZER genre library

**652 genres and subgenres in 54 groups and 8 families**, built into the Feedback panel. Pick one from the Feedback panel's target menu (**Genre library > family > group > genre**; big families like Hip-Hop and Electronic are split into sections, e.g. *Hip-Hop > Underground & internet rap > Plugg family*) or as the genre tag when you add a reference song. Each genre has loudness and low-end targets, a mastering note, and reference artists to capture as references.

> Every number here is an **informed estimate**, not a measurement of a song corpus: nobody publishes low-end statistics for niche genres. For exact targets, capture 3-5 real songs of the genre (see *Make references* below). UTILITYZER then judges your mix against their average and spread.

Contents: [How to master underground rap](#how-to-master-underground-rap) | [Make references](#make-references) | [How the targets are built](#how-the-targets-are-built) | [The genres](#the-genres) | [Sources](#sources)

## How to master underground rap

What holds across the scenes (rage, plugg, jerk, sigilkore, hexD, phonk, drill and their offshoots):

1. **Loudness is a style choice, not a rule.** Spotify, Apple Music, YouTube and TIDAL turn loud masters down to about -14 LUFS, so loudness by itself wins nothing; still, many trap masters are pushed louder on purpose for punch and density. Dense hip-hop, electronic and pop commonly lands around -9 to -7 LUFS integrated. Two professional lanes: *loud* (about -6 LUFS short-term at the loudest section) or *dynamic* (about -9 to -11 LUFS short-term).
2. **Choose where the distortion happens.** In rage, hyperpop, sigilkore and similar maximalist styles, distortion, clipping and loudness are features, not flaws. Put the clipping on the 808 / drum bus (a soft clipper at the end of the 808 chain raises its perceived loudness and stops the master limiter from breaking up) rather than letting the master limiter decide. Digital clipping stops working as loudness once the low bass pushes pitched parts (vocal, leads) into the clipper: that distortion isn't masked any more.
3. **The 808 is pitched.** Tune it to the key, give the kick and the 808 different lanes (kick punch slightly higher, 808 the deep sub), and saturate the 808 until you can hear it on a phone or laptop. Mastering check: on a phone the 808 fundamental disappears; if the groove still works, the kick and the 808's upper harmonics are doing their job. A wide -1 to -1.5 dB dip around 200-250 Hz cleans up kick and 808 overlap.
4. **Sliding 808s (drill, UK drill, drill phonk):** the slides sweep the sub and low mids and bury the words when they hit. Use a dynamic EQ keyed by the vocal, or automate the 808.
5. **Crushed styles (hexD, surge, crushed trap, krushclub, sigilkore):** bitcrushing is applied to single instruments or to the whole master, with bitcrush, sample-rate reduction, tape-warp and brickwall limiting stacked on purpose. Do it as an effect by ear, finish with a clean true-peak limiter, and check on a phone that crushed transients and vocals still cut. Sigilkore's DJ-style mixing and digital stereo effects over the vocals need a mono check.
6. **Soft styles (plugg, pluggnB, ambient plugg):** dreamy, minimal and spacious; the 808 must be present but not messy, and the top end shimmery. Don't flatten the space with heavy limiting.
7. **Harsh plugg (terror plugg):** clipped 808s sit in the upper mids next to tubular bells and choirs, which fights the vocal at 1-3 kHz: control it with a dynamic EQ before the limiter.
8. **Fast styles (tread runs at 160-190 BPM):** long 808 tails overlap the next hit; shorten or duck them so the low end doesn't smear, and keep everything below ~120 Hz mono.
9. **UK underground (UK Ug):** hazy, dance-like production with the lead vocal pushed back into atmospheric layers. Don't force the vocal forward in mastering; keep the haze.
10. **Phonk / drift phonk:** distorted 808 basslines, chopped vocals and 808 cowbells; mood over polish. Keep the cowbell from piercing at 2-4 kHz when it hits the limiter.
11. **True peak:** leave about -1 dBTP so the streaming encoder doesn't add its own distortion; for very loud masters (above -14 LUFS) Spotify recommends -2 dBTP.

UTILITYZER helps with each step: **Bass Compare** shows bass vs mix, bass impact and whether the bass eats the headroom; the **Utility** page's **delta** buttons let you hear exactly what a change does, and **Format preview** shows what the export (sample rate, bit depth, dither) does to it.

## Make references

1. Pick 3-5 songs per genre - the *Reference artists* column below is a starting point.
2. In the Feedback panel press **+ REFERENCE**:
   - **Streaming link**: paste a Spotify, Apple Music, TIDAL, YouTube Music, YouTube or SoundCloud link. **ANALYSE PREVIEW** measures the song's official 30-second preview (Spotify's own, or the same song on Deezer) in a second or two - nothing plays, nothing is saved; it is usually the hook as a lossy MP3, so it is a close target rather than an exact one. For the whole song press **MEASURE** (Windows), then **OPEN SONG** and play it: UTILITYZER measures a Windows output and keeps only statistics. Send the player to an output you don't listen to (Windows Volume mixer > the app > Output device, e.g. a spare output or a virtual cable) and pick it under **CAPTURE FROM** - the song is measured silently in the background. Turn the player's volume normalisation off and its volume to 100 %. YouTube's web player turns loud songs down and has no switch for it, so loudness from YouTube can read low; the balance numbers (bass vs mix, crest) are unaffected.
   - **Audio file**: drop a WAV / AIFF / FLAC / MP3 / OGG you own (any OS).
   - **This track (DAW)**: play the song through UTILITYZER in your session.
3. Set the **genre tag** (same tag = averaged into one target), name it and **SAVE REFERENCE**.
4. In the target menu choose *your N '<tag>' references*, press RESET, play your mix and read **FEEDBACK** and **COMPARE**. To compare by ear, load the song's audio file into **A/B** and switch between A (your master) and B (the reference) at matched loudness.

When you A/B by ear, match loudness first: the A/B strip's **MATCH** turns the reference to your master's loudness. The Bass Room's **GENRES** view shows where your bass sits against every genre below, in energy and in loudness.

## How the targets are built

Each genre starts from an **archetype** (a base profile for a family of styles) and moves it by up to three offsets: **L** shifts the integrated-loudness range (LU), **S** the sub / low-bass level (dB; the bass-vs-mix range moves by half), **C** the low-end crest (dB; negative = more squashed or distorted). That keeps related styles consistent - for example *Terror plugg* is *Plugg* +2 LU louder, +1 dB sub and 1.5 dB less crest.

Archetypes (band levels are per-octave dB relative to 500 Hz-2 kHz on the mid signal; bass = below 120 Hz):

| Archetype | Mix LUFS | Bass vs mix (LU) | Bass peak vs mix (dB) | Bass crest (dB) | Sub 30-60 Hz | Low bass 60-120 Hz |
|---|---|---|---|---|---|---|
| acoustic | -16 to -11 | -12 to -6 | -12 to -4 | 7 to 14 | -5 to 3 | 0 to 6 |
| afro | -9 to -6 | -5 to -2 | -3 to 1 | 3.5 to 8 | 4 to 11 | 3 to 10 |
| ambient | -20 to -12 | -12 to -5 | -10 to -2 | 6 to 14 | -2 to 7 | 0 to 6 |
| boombap | -11 to -8 | -7 to -3.5 | -5 to -1 | 5 to 10 | 1 to 8 | 3 to 9 |
| classical | -23 to -14 | -14 to -7 | -14 to -4 | 8 to 16 | -8 to 2 | -2 to 5 |
| cloud | -11 to -7 | -6 to -3 | -4 to 0.5 | 3.5 to 8 | 4 to 11 | 2 to 8 |
| crushed | -8 to -4 | -7 to -3 | -3 to 2 | 2.5 to 6 | 3 to 10 | 2 to 9 |
| digicore | -8 to -4.5 | -7 to -3 | -4 to 1.5 | 3 to 7 | 4 to 11 | 3 to 9 |
| dnb | -8 to -5 | -5 to -2 | -4 to 0.5 | 4 to 8.5 | 6 to 13 | 3 to 9 |
| drill | -8 to -5 | -4 to -1 | -2.5 to 1.5 | 3 to 7 | 8 to 15 | 3 to 10 |
| edm | -8 to -5 | -5 to -2 | -4 to 0.5 | 3.5 to 8 | 5 to 12 | 4 to 10 |
| funkbr | -6 to -3 | -5 to -1.5 | -2 to 2.5 | 2.5 to 6 | 6 to 13 | 4 to 11 |
| garage | -8 to -5 | -5 to -2 | -3 to 1 | 3.5 to 8 | 6 to 13 | 3 to 9 |
| harddance | -6 to -3 | -5 to -2 | -3 to 1 | 3.5 to 7 | 3 to 9 | 6 to 12 |
| house | -9 to -6 | -5.5 to -2.5 | -4 to 0 | 5 to 10 | 4 to 10 | 5 to 11 |
| hyper | -7 to -3 | -7 to -3 | -4 to 1.5 | 3 to 7 | 4 to 11 | 3 to 9 |
| jerk | -6 to -3 | -5 to -1.5 | -2 to 2.5 | 2.5 to 6 | 5 to 12 | 4 to 11 |
| latin | -8 to -5 | -5 to -2 | -3 to 1 | 3.5 to 8 | 5 to 12 | 3 to 10 |
| lofi | -14 to -10 | -8 to -4 | -7 to -1 | 5 to 10 | 1 to 8 | 2 to 8 |
| metal | -8 to -5.5 | -8 to -4.5 | -8 to -3 | 4.5 to 9 | 0 to 7 | 2 to 8 |
| phonk | -6 to -3 | -5 to -1.5 | -2 to 2.5 | 2.5 to 6 | 6 to 13 | 4 to 11 |
| plugg | -9 to -6 | -5 to -2 | -3 to 1 | 3.5 to 8 | 6 to 13 | 2 to 8 |
| pop | -10 to -7 | -7 to -3.5 | -6 to -1 | 4.5 to 9 | 3 to 9 | 3 to 9 |
| psybient | -14 to -9 | -8 to -3.5 | -6 to 0 | 5 to 11 | 2 to 9 | 1 to 7 |
| psycore | -8 to -5 | -6.5 to -3 | -4 to 0.5 | 5 to 9.5 | 4 to 10 | 4 to 10 |
| rage | -7 to -3.5 | -5.5 to -2 | -2.5 to 2 | 3 to 6.5 | 6 to 13 | 4 to 10 |
| reggae | -10 to -7 | -5 to -2 | -4 to 0 | 4 to 9 | 5 to 12 | 4 to 10 |
| rnb | -11 to -8 | -6.5 to -3 | -5 to -1 | 4.5 to 9 | 4 to 11 | 3 to 9 |
| rock | -10 to -7 | -9 to -5 | -9 to -3 | 6 to 12 | -1 to 6 | 2 to 8 |
| trance | -8 to -5 | -6 to -3 | -4 to 0.5 | 4 to 8.5 | 4 to 10 | 4 to 10 |
| trap | -9 to -6 | -4.5 to -1.5 | -3 to 1 | 3.5 to 7.5 | 7 to 14 | 3 to 10 |
| trapmetal | -7 to -3.5 | -6 to -2.5 | -2.5 to 2 | 3 to 6.5 | 4 to 12 | 3 to 10 |

The 13 original presets (EDM / Big Room / Future Bass, Hip-Hop / Trap, House / Techno, Drum & Bass / Dubstep, Pop, Rock / Metal, Acoustic / Jazz / Folk, Lo-fi / Chill, Rage, Digicore, Trap Metal, Psycore, Psybient) are archetypes too, and stay available under *Classic presets*. To change a genre, edit `Resources/Genres/genres_*.txt` and rebuild.

## The genres

| Family | Sections and groups |
|---|---|
| **Hip-Hop** (162) | *Underground & internet rap:* Rage & Opium · Plugg family · Jerk & UK underground · Sigilkore, hexD & crushed · Digicore & hyperpop · Cloud, emo & SoundCloud · Horrorcore, industrial & trap metal · Experimental & abstract · Global underground<br>*Trap, drill & phonk:* Trap styles & regional · Drill · Phonk<br>*Classic, regional & global:* Golden age & boom bap · West Coast · South · Midwest & East · Pop, melodic & party rap · Global hip-hop |
| **Electronic** (170) | *Bass music:* Dubstep & bass · Drum & bass, jungle & breaks<br>*House & techno:* House · Techno<br>*Trance, psy & hard dance:* Trance · Psytrance · Hard dance<br>*UK garage & club:* Garage, grime & club<br>*Downtempo, ambient & internet:* Downtempo & trip hop · Synthwave & retro · Vaporwave & internet · Ambient & experimental |
| **Pop, R&B & Soul** (53) | *Pop:* Pop · Asian pop<br>*R&B, soul & funk:* R&B · Soul & gospel · Funk & disco |
| **Rock / Metal** (88) | Rock · Metal · Punk & hardcore |
| **Latin & Caribbean** (56) | Reggaeton & Latin urban · Latin traditional & regional · Brazil · Caribbean |
| **World** (62) | *Africa:* West Africa · Southern & East Africa<br>*Asia, Middle East & Europe:* South Asia · Middle East & North Africa · East & Southeast Asia · Europe (regional) |
| **Jazz, Blues, Country & Folk** (43) | Jazz · Blues · Country · Folk |
| **Classical & Film** (18) | Classical · Film, games & media |

### Hip-Hop (162)

#### Underground & internet rap

**Rage & Opium**

| Genre | Mix LUFS | Bass vs mix (LU) | Mastering note | Reference artists |
|---|---|---|---|---|
| Rage | -7 to -3.5 | -5.5 to -2 | - | Playboi Carti (Whole Lotta Red), Trippie Redd, Yung Fazo, Mario Judah, Yeat |
| Opium sound | -7 to -3.5 | -5 to -1.5 | Darker, synth-stacked rage with heavily processed vocals: the 808 distortion is part of the tone, so shape it before the master and keep it mono. | Ken Carson, Destroy Lonely, Homixide Gang, Playboi Carti |
| Maximalist rage | -6 to -3.5 | -5 to -1.5 | Everything is blown out on purpose: choose what distorts first (usually the 808 / drum bus), keep the snare transient and the vocal intelligible, and check the master on earbuds for fatigue. | OsamaSon, Che, Yung Fazo |
| New jazz | -7 to -3.5 | -5.5 to -2 | Trap offshoot from the SoundCloud underground (a RateYourMusic tag); master it like rage. | - |

**Plugg family**

| Genre | Mix LUFS | Bass vs mix (LU) | Mastering note | Reference artists |
|---|---|---|---|---|
| Plugg | -9 to -6 | -5 to -2 | - | MexikoDro, StoopidXool, BeatPluggz |
| PluggnB | -10 to -7 | -5.5 to -2.5 | Plugg + R&B: jazzy electric-piano chords, soft vocals and bouncy 808s. Keep the 808 punchy but tidy and give the top a soft shimmer instead of hype. | Summrs, Kankan, Autumn!, Lil Shine, Izaya Tiji, Weiland, SoFaygo, Kashdami |
| Dark plugg (DMV, evil plugg) | -8 to -5 | -4.5 to -1.5 | Ominous, aggressive plugg born from the DMV trap scene, with stock piano melodies; heavier 808 and denser master than plugg. | XanGang, Orcery, Eddie Gianni, Slimesito, Glokk40Spaz, Smokingskul, elijxhwtf |
| Weightless plugg | -9 to -6 | -5 to -2 | Side-chained, floating offshoot of dark plugg: let the pads pump against the kick and 808, keep the sub steady and mono. | tdf, perc40 |
| Terror plugg (extremo, alarm plugg) | -7 to -4 | -4.5 to -1.5 | Harsh, noisy plugg: clipped 808s pushed into the upper mids, tubular bells, detuned choirs. That 808 distortion fights the vocal at 1-3 kHz, so tame it with a dynamic EQ before the limiter. | Squillo, tdf, marrgielaa, boolymon, Lazer Dim 700, twovrt |
| Ambient plugg | -11 to -8 | -5.5 to -2.5 | Atmospheric, meditative plugg - mood over lyrics. Keep the dynamics and long reverbs, mono the sub so the haze doesn't smear it. | wifi, Izaya Tiji, Shed Theory, Babyxsosa |
| Hyperplugg | -6 to -3.5 | -7 to -3 | Plugg + hyperpop: brighter, louder, pitched-up vocals. | Myspacemark |
| Diary plugg | -10 to -7 | -5.5 to -2.5 | Intimate, diary-like plugg. | kynlary |
| Asian rock (plugg) | -9 to -6 | -5 to -2 | Plugg subgenre named on Wikipedia's plugg page. | BenjiCold |
| Sleepy plugg | -11 to -8 | -5.5 to -2.5 | Slow, drowsy plugg. | CashCache |
| Dream plugg | -10 to -7 | -5 to -2 | Hazier, more melodic plugg tag. | Tony Shhnow |
| Vamp plugg | -8 to -5 | -5 to -2 | A darker, vampire-styled plugg. | - |
| #chugg (Mexico) | -9 to -6 | -4.5 to -1.5 | Scene-specific evolution of plugg from Mexico City's alternative reggaeton scene (La Obsession Factory collective). | Doony Graff, Ezya, GlobalBoy, Nokyya |

**Jerk & UK underground**

| Genre | Mix LUFS | Bass vs mix (LU) | Mastering note | Reference artists |
|---|---|---|---|---|
| Jerk | -6 to -3.5 | -5 to -1.5 | New York microgenre blending cloud rap, digicore, Milwaukee lowend and plugg. | Xaviersobased, 1c34, kashpaint, Nettspend, Yhapojj, Phreshboyswag |
| UK underground (UK Ug) | -7.5 to -4.5 | -5 to -1.5 | Hazy, dance-like production with the lead vocal pushed back into atmospheric layers, distorted 808s and futuristic synths. Don't force the vocal forward in mastering - keep the haze. | fakemink, EsDeeKid, Fimiguerrero, YT, Len, Feng, Rico Ace, Lancer |
| Vampjerk | -5 to -3.5 | -5 to -1.5 | Sigilkore-influenced jerk. | Islurwhenitalk, Subiibabii |
| Hoodtrap | -6 to -3.5 | -5 to -1.5 | Jerk-adjacent tag. | - |
| Jugg | -6 to -3.5 | -5 to -1.5 | Derivative of jerk (jugg rap, jugg edits). | - |
| 2k13 hood EDM | -5 to -3.5 | -5 to -1.5 | EDM-trap microgenre from the jerk orbit. | st47ic |
| Lowend (Milwaukee) | -6 to -3.5 | -4 to -0.5 | Heavy bass, slowed beats and fast claps - the Milwaukee scene that shaped jerk. | - |

**Sigilkore, hexD & crushed**

| Genre | Mix LUFS | Bass vs mix (LU) | Mastering note | Reference artists |
|---|---|---|---|---|
| Sigilkore | -7 to -3.5 | -7 to -3 | Trap and cloud rap with occult themes; complex DJ-style mixing and digital stereo effects layered over the vocals. Check the mono compatibility of those effects and keep the sub mono. | Luci4, Islurwhenitalk, Jewelxxet, Odetari, 6arelyhuman, siouxxie |
| Dutch sigilkore | -7 to -3.5 | -7 to -3 | Dutch strain of sigilkore (No Bells). | - |
| Maplekore | -8 to -4 | -7 to -3 | Micro-tag from the sigilkore / evil-plugg orbit (No Bells). | kaystrueno |
| Slung | -8 to -4 | -7 to -3 | Micro-tag from the sigilkore orbit (No Bells). | lungskull |
| HexD | -7 to -3.5 | -7 to -3 | Bitcrushing on single instruments or the whole master, sped-up and pitched-up vocals. Crush as an effect, not as your final limiter. | Yabujin, Fax Gang, ZBITO18, $pirit Gurlz, HelloKittyWaffenDivision, she_skin |
| Surge | -8 to -4 | -7 to -3 | Noisy internet rap named after Dismiss Yourself's Surge Compilation Vol. 1, between hyperpop / Drain Gang brightness and tread speed. | Nosgov, Reptilian Club Boyz, Eternity God |
| Crushed trap | -8 to -4 | -7 to -3 | Lo-bit, bitcrushed trap with spacy cloud-rap atmospheres and abnormal mixing and mastering, often as DJ-mix tapes. | - |
| Krushclub | -6 to -3.5 | -7 to -3 | Bitcrushed club: Jersey-club bounce + hexD distortion + EDM. Keep the kick pattern punchy through the crush; loud by design. | Lumi Athena, Jnhygs, Odetari, 6arelyhuman |
| Sextrance | -7 to -3.5 | -7 to -3 | HexD fused with trance: supersaw leads over crushed trap drums. | - |

**Digicore & hyperpop**

| Genre | Mix LUFS | Bass vs mix (LU) | Mastering note | Reference artists |
|---|---|---|---|---|
| Digicore | -8 to -4.5 | -7 to -3 | - | glaive, ericdoa, quinn, midwxst, d0llywood1, novagang, helix tears |
| Hyperpop | -7 to -3.5 | -7 to -3 | - | 100 gecs, SOPHIE, A. G. Cook, Charli XCX |
| Glitchcore | -6 to -3.5 | -7 to -3 | Stutter edits and extreme pitch effects. | - |
| Dariacore | -5 to -3.5 | -7 to -3 | Hyper-fast mashup and edit style. | leroy (Jane Remover) |
| Bubblegum bass | -7 to -3.5 | -7 to -3 | Candy-coated PC Music pop with a heavy low end. | A. G. Cook, SOPHIE, GFOTY |
| Sleazepop | -7 to -3.5 | -7 to -3 | 2025-26 tag for sleazy, electroclash-tinged hyperpop. | 2hollis, underscores, Ninajirachi |
| Hyperpop-adjacent (post-hyperpop) | -8 to -4 | -7 to -3 | Pitched vocals and digital textures in more emotional, genre-fluid pop. | Lucy Bedroque, Oklou |

**Cloud, emo & SoundCloud**

| Genre | Mix LUFS | Bass vs mix (LU) | Mastering note | Reference artists |
|---|---|---|---|---|
| Cloud rap | -11 to -7 | -6 to -3 | - | Lil B, Clams Casino, Yung Lean, A$AP Rocky (early) |
| Drain (Drain Gang) | -12 to -8 | -6 to -3 | Swedish cloud rap with bright, glassy synths and airy vocals; keep the top smooth. | Bladee, Ecco2k, Thaiboy Digital, Whitearmor |
| Emo rap | -11 to -7 | -6 to -3 | - | Bones, Black Kray, Lil Peep, XXXTentacion, Juice WRLD |
| SoundCloud rap | -8 to -5 | -4 to -1 | The blown-out, distorted 2016-18 SoundCloud sound. | Lil Pump, Smokepurpp, Ski Mask the Slump God |
| Ambient rap | -13 to -9 | -6.5 to -3.5 | Producer-driven ambient rap between idyllic electronica and glitch-hop. | cutspace, ian |

**Horrorcore, industrial & trap metal**

| Genre | Mix LUFS | Bass vs mix (LU) | Mastering note | Reference artists |
|---|---|---|---|---|
| Trap metal | -7 to -3.5 | -6 to -2.5 | - | Scarlxrd, Ghostemane, City Morgue |
| Horrorcore | -11 to -8 | -7 to -3.5 | Horror-themed rap: dark samples, heavy kicks. | Gravediggaz, Brotha Lynch Hung, Esham, Insane Clown Posse |
| Industrial hip-hop | -6 to -3.5 | -7 to -3 | Abrasive noise and harsh synths: decide what may clip and protect the vocal. | Death Grips, clipping., dälek |

**Experimental & abstract**

| Genre | Mix LUFS | Bass vs mix (LU) | Mastering note | Reference artists |
|---|---|---|---|---|
| Abstract hip-hop (sLUms, NY) | -13 to -10 | -7.5 to -4 | Dusty, loop-based and dynamic. | MIKE, Earl Sweatshirt, Navy Blue, Medhane |
| Drumless rap | -14 to -11 | -8.5 to -5 | Loops without drums: very dynamic, nothing to limit hard. | Ka, Roc Marciano, Mach-Hommy |
| Griselda-style grimy rap | -11 to -8 | -7 to -3.5 | - | Westside Gunn, Conway the Machine, Benny the Butcher |
| Experimental hip-hop | -8 to -4 | -7 to -3 | - | JPEGMAFIA, Danny Brown, billy woods, Injury Reserve |
| Nerdcore | -12 to -9 | -7.5 to -4 | - | MC Frontalot, MC Chris |

**Global underground**

| Genre | Mix LUFS | Bass vs mix (LU) | Mastering note | Reference artists |
|---|---|---|---|---|
| Grime | -8 to -5 | -5 to -2 | 140 BPM with sub bass and square-wave stabs: keep the sub clean and mono. | Wiley, Dizzee Rascal, Skepta, JME, Stormzy |
| UK road rap | -10 to -7 | -4.5 to -1.5 | - | Giggs, Nines, Potter Payper |
| Afroswing | -10 to -7 | -5 to -2 | - | J Hus, NSG, Not3s |
| French rap (cloud, trap) | -9 to -6 | -4.5 to -1.5 | - | PNL, Ninho, SCH |
| Deutschrap (trap) | -9 to -6 | -4.5 to -1.5 | - | Ufo361, Capital Bra, RAF Camora |
| Italian trap | -9 to -6 | -4.5 to -1.5 | - | Sfera Ebbasta, Lazza, Tedua |
| Spanish trap | -9 to -6 | -4.5 to -1.5 | - | Yung Beef |
| Russian underground rap | -11 to -7 | -6 to -3 | - | Pharaoh, Boulevard Depo, OG Buda |
| Polish rap | -9 to -6 | -4.5 to -1.5 | - | Taco Hemingway, Quebonafide |
| Brazilian trap | -9 to -6 | -4.5 to -1.5 | - | Matuê, Teto |
| Argentine trap & underground | -9 to -6 | -4.5 to -1.5 | - | Duki, Khea, SwaggerBoyz (AgusFortnite2008, Stiffy) |
| Chinese underground rap | -9 to -6 | -4.5 to -1.5 | - | Bloodz Boi, Billionhappy, Jackzebra, Higher Brothers |
| Thai underground rap | -9 to -6 | -4.5 to -1.5 | - | Illslick, Youngohm |
| Japanese underground rap | -11 to -7 | -6 to -3 | - | KOHH, Jin Dogg |
| Arabic trap | -9 to -6 | -4.5 to -1.5 | - | Wegz, Marwan Pablo, ElGrandeToto |
| Canadian underground rap | -9 to -6 | -4.5 to -1.5 | - | Eric Reprid |

#### Trap, drill & phonk

**Trap styles & regional**

| Genre | Mix LUFS | Bass vs mix (LU) | Mastering note | Reference artists |
|---|---|---|---|---|
| Trap (Atlanta) | -9 to -6 | -4.5 to -1.5 | - | T.I., Gucci Mane, Young Jeezy, Future, Migos |
| Melodic trap | -10 to -7 | -4.5 to -1.5 | - | Lil Baby, Gunna, Young Thug |
| Dark trap | -8 to -5 | -4 to -1 | - | $uicideboy$, Night Lovell |
| Atlanta new wave (2026) | -9 to -6 | -4.5 to -1.5 | A 2026 Atlanta class moving past the rage / drill years toward melodic, bouncy trap. | Sk8star, Tezzus, Zukenee, Oway |
| Tread | -8 to -5 | -4 to -1 | Philadelphia trap at 160-190 BPM: reverb-heavy synths, long 808s, phased open hats and heavily limited kicks. Watch 808 tails overlapping at that tempo. | Working on Dying, Sickboyrari, Five Finger Posse, CHXPO, Black Kray |
| DMV rap | -9 to -6 | -4.5 to -1.5 | DC / Maryland / Virginia: the go-go lineage drives quick flows over Southern trap and drill; newer artists add crank and 90s R&B. | Too Many Strikers (SJR2800, JaeyChino, JodyBoof), Nino Paid, Skino |
| Detroit street rap | -9 to -6 | -4.5 to -1.5 | Fast, punchline-dense flows over sparse beats - keep the vocal on top. | BabyTron, Sada Baby, Babyface Ray, Icewear Vezzo |
| Scam rap (Detroit) | -9 to -6 | -4.5 to -1.5 | - | Teejayx6, BabyTron |
| Flint rap | -9 to -6 | -4.5 to -1.5 | - | Rio Da Yung OG, YN Jay, RMC Mike |
| Memphis trap | -9 to -6 | -4 to -1 | - | Young Dolph, Key Glock, Pooh Shiesty, GloRilla |
| Louisiana trap (Baton Rouge) | -9 to -6 | -4.5 to -1.5 | - | NBA YoungBoy, Kevin Gates, Boosie Badazz |
| Florida trap | -9 to -6 | -4 to -1 | - | Kodak Black, YNW Melly |
| Houston underground | -9 to -6 | -4.5 to -1.5 | - | Maxo Kream, Sauce Walka |

**Drill**

| Genre | Mix LUFS | Bass vs mix (LU) | Mastering note | Reference artists |
|---|---|---|---|---|
| Chicago drill | -8 to -5 | -4 to -1 | Dark, raw trap-based drill. | Chief Keef, Lil Durk, King Von, G Herbo |
| UK drill | -8 to -5 | -3.5 to -0.5 | Sliding 808s, skippy hats, dark piano. | 67, Headie One, Digga D, Unknown T, Loski |
| Brooklyn drill | -8 to -5 | -3.5 to -0.5 | UK-style production with New York delivery. | Pop Smoke, Fivio Foreign, Sheff G, Sleepy Hallow |
| Bronx sample drill | -8 to -5 | -4 to -1 | Drill over flipped pop and R&B samples: watch the sample's low mids against the 808. | Kay Flock, B-Lovee, DThang, Dougie B |
| Jersey drill | -7 to -4 | -4 to -1 | Drill with Jersey-club bounce. | Bandmanrill |
| Sexy drill | -9 to -6 | -4 to -1 | Intimate, R&B-leaning drill from New York. | Cash Cobain, Chow Lee, Sk8star |
| Vamp drill | -7 to -4 | -4 to -1 | Opium / vamp-styled drill (No Bells). | - |
| Irish drill | -8 to -5 | -4 to -1 | - | A92, Offica |
| Australian drill | -8 to -5 | -4 to -1 | - | OneFour, Hooligan Hefs |
| French drill | -8 to -5 | -4 to -1 | - | Gazo, Ziak |
| Dutch drill | -8 to -5 | -4 to -1 | - | - |
| Canadian drill | -8 to -5 | -4 to -1 | - | - |
| Brazilian drill | -8 to -5 | -4 to -1 | - | - |
| Ghana drill (Asakaa) | -8 to -5 | -4 to -1 | - | Yaw Tog, O'Kenneth, Kwaku DMC |
| Kenyan drill | -8 to -5 | -4 to -1 | - | Buruklyn Boyz, Wakadinali |
| Afro drill | -8 to -5 | -4 to -1 | Drill with Afrobeats percussion. | - |

**Phonk**

| Genre | Mix LUFS | Bass vs mix (LU) | Mastering note | Reference artists |
|---|---|---|---|---|
| Phonk | -6 to -3.5 | -5 to -1.5 | - | SpaceGhostPurrp, DJ Smokey, Soudiere, Freddie Dredd |
| Drift phonk | -5 to -3.5 | -4.5 to -1 | 808 cowbell melodies over overdriven bass: keep the cowbell from piercing at 2-4 kHz when it hits the limiter. | Kordhell, DVRST, PlayaPhonk, Ghostface Playa, INTERWORLD |
| Brazilian phonk (funk automotivo) | -5 to -3.5 | -4.5 to -1 | Phonk cowbells over Brazilian funk drums. | - |
| Phonk house | -5 to -3.5 | -5 to -1.5 | Four-on-the-floor phonk. | - |
| Drill phonk | -6 to -3.5 | -4.5 to -1 | Drill drums and sliding 808s under phonk samples. | - |
| Rare phonk | -8 to -5 | -5 to -1.5 | Dusty phonk built on Memphis tape samples; keep it dynamic. | - |
| Cosmic phonk | -7 to -4 | -5 to -1.5 | Spacey, ambient-leaning phonk. | - |
| Wave phonk | -7 to -4 | -5 to -1.5 | Melodic phonk with wave-style pads. | - |
| Memphis house | -5 to -3.5 | -5 to -1.5 | Memphis vocal samples over house. | - |
| Hyper phonk | -5 to -3.5 | -5 to -1.5 | Faster, harder, louder phonk. | - |
| Jungle phonk | -6 to -3.5 | -5 to -1.5 | Phonk over jungle breaks. | - |
| Ambient phonk | -9 to -6 | -5.5 to -2 | - | - |
| Raw phonk | -5 to -3.5 | -5 to -1.5 | - | - |
| Dirt phonk | -6 to -3.5 | -5 to -1.5 | - | - |
| G-phonk | -7 to -4 | -5 to -1.5 | G-funk-flavoured phonk. | - |
| Dungeon rap | -7 to -4 | -5 to -1.5 | Dark, lo-fi proto-phonk from SpaceGhostPurrp's orbit. | SpaceGhostPurrp, Raider Klan |
| Memphis rap (90s) | -13 to -10 | -7 to -3.5 | Four-track tape grit, hiss and crunch: keep it dynamic and don't brighten the hiss. | Three 6 Mafia, DJ Spanish Fly, Tommy Wright III, Project Pat |

#### Classic, regional & global

**Golden age & boom bap**

| Genre | Mix LUFS | Bass vs mix (LU) | Mastering note | Reference artists |
|---|---|---|---|---|
| Boom bap | -11 to -8 | -7 to -3.5 | - | DJ Premier, Pete Rock, Gang Starr, Nas |
| Golden age hip-hop | -12 to -9 | -7 to -3.5 | - | Public Enemy, Eric B. & Rakim, A Tribe Called Quest |
| Old-school hip-hop | -14 to -11 | -8 to -4.5 | - | Grandmaster Flash, Sugarhill Gang, Kurtis Blow |
| East Coast hardcore | -11 to -8 | -7 to -3.5 | - | Mobb Deep, Wu-Tang Clan, M.O.P. |
| Jazz rap | -12 to -9 | -7.5 to -4 | - | A Tribe Called Quest, Digable Planets, Guru |
| Conscious hip-hop | -12 to -9 | -7 to -3.5 | - | Common, Mos Def, Talib Kweli |
| Alternative hip-hop | -12 to -9 | -7 to -3.5 | - | De La Soul, OutKast, The Pharcyde |
| Backpack rap | -12 to -9 | -7 to -3.5 | - | Black Star, Atmosphere, Aesop Rock |
| Political hip-hop | -11 to -8 | -7 to -3.5 | - | Public Enemy, dead prez, Run the Jewels |
| Turntablism | -12 to -9 | -7.5 to -4 | - | DJ Qbert, Invisibl Skratch Piklz |
| Instrumental hip-hop | -14 to -10 | -8 to -4 | - | J Dilla, Madlib, Nujabes |
| Lo-fi hip-hop | -14 to -10 | -8 to -4 | - | Nujabes, J Dilla, idealism |
| Chillhop | -14 to -10 | -8 to -4 | - | - |
| Christian hip-hop | -9 to -6 | -4.5 to -1.5 | - | Lecrae, NF |

**West Coast**

| Genre | Mix LUFS | Bass vs mix (LU) | Mastering note | Reference artists |
|---|---|---|---|---|
| G-funk | -11 to -8 | -6.5 to -3 | Synth leads, P-funk samples and rolling bass. | Dr. Dre, Snoop Dogg, Warren G, Nate Dogg |
| Gangsta rap | -11 to -8 | -7 to -3.5 | - | N.W.A, Ice Cube, Ice-T |
| Hyphy | -8 to -5 | -4 to -1 | Bay Area party rap: thumping and uptempo. | E-40, Mac Dre, Keak da Sneak, Too $hort |
| Mob music (Bay Area) | -9 to -6 | -4.5 to -1.5 | - | Mozzy, E-40 |
| Ratchet (LA) | -8 to -5 | -4 to -1 | Minimal, clap-heavy West Coast club rap. | DJ Mustard, YG, Ty Dolla $ign |
| Jerk rap (2000s LA) | -10 to -7 | -4.5 to -1.5 | Late-2000s LA jerkin' party rap: sparse, snap-accented beats and siren synths. | New Boyz, Audio Push |

**South**

| Genre | Mix LUFS | Bass vs mix (LU) | Mastering note | Reference artists |
|---|---|---|---|---|
| Southern hip-hop (dirty south) | -9 to -6 | -4.5 to -1.5 | - | OutKast, UGK, 8Ball & MJG |
| Crunk | -8 to -5 | -4 to -1 | - | Lil Jon, Ying Yang Twins, Three 6 Mafia |
| Snap | -9 to -6 | -4.5 to -1.5 | - | D4L, Dem Franchize Boyz, Soulja Boy |
| Chopped and screwed | -11 to -8 | -4.5 to -1.5 | Slowed and pitched down: the low end drops in pitch too, so check the sub after slowing. | DJ Screw, Swishahouse, OG Ron C |
| Houston rap | -9 to -6 | -4.5 to -1.5 | - | UGK, Z-Ro, Paul Wall, Slim Thug |
| New Orleans bounce | -8 to -5 | -4.5 to -1.5 | Triggerman beat and call-and-response chants. | Big Freedia, DJ Jubilee, Juvenile |
| Miami bass | -8 to -5 | -3.5 to -0.5 | Booming 808s at fast tempos: a huge sub that must stay clean. | 2 Live Crew, DJ Magic Mike |
| Trap (2000s) | -9 to -6 | -4.5 to -1.5 | - | T.I., Gucci Mane, Young Jeezy |

**Midwest & East**

| Genre | Mix LUFS | Bass vs mix (LU) | Mastering note | Reference artists |
|---|---|---|---|---|
| Chopper (fast rap) | -9 to -6 | -4.5 to -1.5 | - | Twista, Tech N9ne, Bone Thugs-n-Harmony |
| Detroit hip-hop (classic) | -11 to -8 | -7 to -3.5 | - | Slum Village, Royce da 5'9", Eminem |
| Chicago hip-hop | -11 to -8 | -7 to -3.5 | - | Common, Kanye West (early), Lupe Fiasco |

**Pop, melodic & party rap**

| Genre | Mix LUFS | Bass vs mix (LU) | Mastering note | Reference artists |
|---|---|---|---|---|
| Pop rap | -10 to -7 | -6.5 to -3 | - | Drake, Post Malone, Jack Harlow |
| Melodic rap | -10 to -7 | -4.5 to -1.5 | - | Juice WRLD, Polo G, Rod Wave |
| Club rap | -8 to -5 | -4 to -1 | - | - |
| Jersey club rap | -7 to -4 | -5 to -2 | Jersey club kick patterns and bed-squeak samples under rap. | DJ Sliink, Cookiee Kawaii |
| Baltimore club rap | -8 to -5 | -5 to -2 | Baltimore's syncopated club kicks paired with rap delivery. | Lor Mark |
| Ringtone rap | -9 to -6 | -4.5 to -1.5 | - | Soulja Boy |
| Hip house | -9 to -6 | -5.5 to -2.5 | - | Jungle Brothers, Tyree Cooper |

**Global hip-hop**

| Genre | Mix LUFS | Bass vs mix (LU) | Mastering note | Reference artists |
|---|---|---|---|---|
| K-hip-hop | -9 to -6 | -4.5 to -1.5 | - | Jay Park, Zico, Epik High |
| J-rap | -9 to -6 | -4.5 to -1.5 | - | Awich, BAD HOP |
| Desi hip-hop | -9 to -6 | -4.5 to -1.5 | - | DIVINE, Raftaar, Seedhe Maut |
| South African hip-hop | -9 to -6 | -4.5 to -1.5 | - | AKA, Nasty C, Cassper Nyovest |
| Nigerian rap | -8 to -5 | -4 to -1 | - | Odumodublvck, Olamide |
| Rap en español | -11 to -8 | -7 to -3.5 | - | Canserbero, Residente |
| Brazilian hip-hop | -11 to -8 | -7 to -3.5 | - | Racionais MC's, Emicida, Criolo |
| French rap (classic) | -11 to -8 | -7 to -3.5 | - | IAM, Suprême NTM, MC Solaar |
| UK hip-hop | -11 to -8 | -7 to -3.5 | - | Roots Manuva, Jehst |

Group notes (used when a genre has no note of its own) are in `Resources/Genres/`.

### Electronic (170)

#### Bass music

**Dubstep & bass**

| Genre | Mix LUFS | Bass vs mix (LU) | Mastering note | Reference artists |
|---|---|---|---|---|
| Dubstep (deep, UK) | -9 to -6 | -4 to -1 | Sub pressure first: keep the 40-60 Hz wobble clean and mono, leave space between hits. | Skream, Benga, Digital Mystikz, Kode9 |
| Brostep | -7 to -4 | -5 to -2 | - | Skrillex, Excision, Zomboy |
| Riddim | -7 to -4 | -4.5 to -1.5 | - | Subfiltronik |
| Tearout | -7 to -4 | -5 to -2 | - | Marauda, Kompany |
| Deathstep | -7 to -4 | -5 to -2 | - | - |
| Colour bass | -8 to -5 | -5 to -2 | - | Chime |
| Melodic dubstep | -8 to -5 | -5 to -2 | - | Seven Lions, Illenium, Said the Sky |
| Wave | -12 to -8 | -5.5 to -2.5 | Atmospheric half-time bass music with lush pads. | Skeler, Kareful |
| Midtempo bass | -8 to -5 | -5 to -2 | Dark, distorted bass around 100-110 BPM. | Rezz, 1788-L |
| Glitch hop | -9 to -6 | -5 to -2 | - | The Glitch Mob, KOAN Sound |
| Trap (EDM) | -8 to -5 | -4.5 to -1.5 | Festival trap: 808s and supersaws. | RL Grime, Baauer, Flosstradamus |
| Future bass | -8 to -5 | -5 to -2 | - | Flume, San Holo, Illenium |
| Hybrid trap | -7 to -4 | -5 to -2 | - | - |
| UK bass | -8 to -5 | -5 to -2 | - | Joy Orbison, Pearson Sound |

**Drum & bass, jungle & breaks**

| Genre | Mix LUFS | Bass vs mix (LU) | Mastering note | Reference artists |
|---|---|---|---|---|
| Drum & bass | -8 to -5 | -5 to -2 | - | Andy C, Sub Focus, Chase & Status, Pendulum |
| Liquid funk | -9 to -6 | -5.5 to -2.5 | - | High Contrast, Calibre, Netsky |
| Neurofunk | -7 to -4 | -5 to -2 | Dense, distorted reese basses: keep the sub sine-like and mono under the mid-bass growl. | Noisia, Phace, Mefjus, Black Sun Empire |
| Jump up | -7 to -4 | -4.5 to -1.5 | - | Hazard, Macky Gee, Kanine |
| Dancefloor drum & bass | -7 to -4 | -5 to -2 | Drops commonly sit around -5 to -4 LUFS short-term; pushing further mostly adds distortion. | Sub Focus, Wilkinson, Dimension |
| Techstep | -8 to -5 | -5 to -2 | - | Ed Rush & Optical, Bad Company |
| Darkstep | -7 to -4 | -5 to -2 | - | - |
| Halftime | -8 to -5 | -4.5 to -1.5 | Half-time feel at drum & bass tempo. | Ivy Lab, Alix Perez |
| Jungle | -9 to -6 | -4.5 to -1.5 | Chopped amen breaks and ragga basses: keep the break transients alive, don't over-limit. | Goldie, Congo Natty, Shy FX, Remarc |
| Ragga jungle | -9 to -6 | -4.5 to -1.5 | - | Congo Natty, Shy FX |
| Atmospheric drum & bass | -10 to -7 | -5.5 to -2.5 | - | LTJ Bukem, PFM |
| Drumfunk | -9 to -6 | -5 to -2 | - | Paradox, Seba |
| Sambass | -8 to -5 | -5 to -2 | - | DJ Marky, XRS |
| Crossbreed | -5 to -3.5 | -5 to -2 | Drum & bass crossed with hardcore. | - |
| Breakcore | -6 to -3.5 | -5 to -2 | Shredded amen breaks at extreme speed; loud and abrasive by design. | Venetian Snares, Sewerslvt |
| Footwork jungle (breakcore) | -7 to -4 | -5 to -2 | Fractured rave breakbeats fused with Chicago footwork and jungle bass. | Oyubi, Bønehead |
| Digital hardcore | -5 to -3.5 | -5 to -2 | - | Atari Teenage Riot, Alec Empire |
| Breakbeat | -9 to -6 | -5 to -2 | - | Plump DJs, Stanton Warriors |
| Big beat | -9 to -6 | -5 to -2 | - | The Chemical Brothers, Fatboy Slim, The Prodigy |
| Florida breaks | -8 to -5 | -5 to -2 | - | DJ Icey |
| Electro | -9 to -6 | -5.5 to -2.5 | - | Cybotron, Drexciya, Egyptian Lover |

#### House & techno

**House**

| Genre | Mix LUFS | Bass vs mix (LU) | Mastering note | Reference artists |
|---|---|---|---|---|
| House | -9 to -6 | -5.5 to -2.5 | - | Frankie Knuckles, Larry Heard, Kerri Chandler |
| Chicago house | -10 to -7 | -5.5 to -2.5 | - | Frankie Knuckles, Marshall Jefferson |
| Deep house | -11 to -8 | -6 to -3 | - | Larry Heard, Kerri Chandler, Moodymann |
| Tech house | -9 to -6 | -5.5 to -2.5 | - | Fisher, Chris Lake, Hot Since 82 |
| Progressive house | -9 to -6 | -5.5 to -2.5 | - | Eric Prydz, deadmau5, Sasha |
| Melodic house & techno | -9 to -6 | -5.5 to -2.5 | - | Tale Of Us, Anyma, Adriatique |
| Afro house | -9 to -6 | -5 to -2 | - | Black Coffee, Keinemusik |
| Organic house | -11 to -8 | -5.5 to -2.5 | - | - |
| Bass house | -8 to -5 | -5 to -2 | - | Jauz, Joyryde |
| Future house | -9 to -6 | -5.5 to -2.5 | - | Oliver Heldens, Tchami |
| Electro house | -8 to -5 | -5 to -2 | - | Wolfgang Gartner |
| Big room | -8 to -5 | -5 to -2 | - | Martin Garrix, Hardwell, Dimitri Vegas & Like Mike |
| Slap house | -8 to -5 | -5.5 to -2.5 | - | Imanbek, Alok |
| Acid house | -10 to -7 | -5.5 to -2.5 | - | Phuture, DJ Pierre |
| Garage house | -10 to -7 | -5.5 to -2.5 | - | Larry Levan, Masters at Work |
| French house | -9 to -6 | -5.5 to -2.5 | - | Daft Punk, Cassius, Stardust |
| Nu-disco | -10 to -7 | -5.5 to -2.5 | - | Purple Disco Machine, Todd Terje |
| Lo-fi house | -14 to -10 | -8 to -4 | - | DJ Seinfeld, Ross From Friends |
| Microhouse | -11 to -8 | -5.5 to -2.5 | - | Akufen |
| Neo-microhouse | -11 to -8 | -5.5 to -2.5 | Slow, loop-based house built on small, detailed textures. | Glob Deejay, Vitaline |
| Ghetto house | -8 to -5 | -5.5 to -2.5 | - | DJ Funk, DJ Deeon |
| Ballroom (vogue) | -9 to -6 | -5.5 to -2.5 | - | MikeQ |
| Tropical house | -9 to -6 | -5 to -2 | - | Kygo, Thomas Jack |
| Melbourne bounce | -7 to -4 | -5 to -2 | - | Will Sparks, TJR |
| Moombahton | -8 to -5 | -5 to -2 | - | Dave Nada, Diplo |
| Eurodance | -10 to -7 | -7 to -3.5 | - | 2 Unlimited, Haddaway, Culture Beat |
| Italo disco | -12 to -9 | -7 to -3.5 | - | - |
| Italo dance | -8 to -5 | -5 to -2 | - | Gigi D'Agostino, Eiffel 65 |
| Hands up | -7 to -4 | -5 to -2 | - | - |
| Hi-NRG | -10 to -7 | -7 to -3.5 | - | - |
| Eurobeat | -8 to -5 | -5 to -2 | - | - |

**Techno**

| Genre | Mix LUFS | Bass vs mix (LU) | Mastering note | Reference artists |
|---|---|---|---|---|
| Techno | -9 to -6 | -5.5 to -2.5 | - | Jeff Mills, Richie Hawtin, Adam Beyer |
| Detroit techno | -10 to -7 | -5.5 to -2.5 | - | Juan Atkins, Derrick May, Kevin Saunderson |
| Minimal techno | -11 to -8 | -5.5 to -2.5 | - | Richie Hawtin, Ricardo Villalobos |
| Dub techno | -12 to -9 | -5.5 to -2.5 | - | Basic Channel, Deepchord |
| Acid techno | -9 to -6 | -5.5 to -2.5 | - | - |
| Peak-time techno | -8 to -5 | -5.5 to -2.5 | - | Charlotte de Witte, Amelie Lens |
| Hypnotic techno | -10 to -7 | -5.5 to -2.5 | - | - |
| Melodic techno | -9 to -6 | -5.5 to -2.5 | - | Stephan Bodzin, Tale Of Us |
| Industrial techno | -8 to -5 | -5.5 to -2.5 | - | Surgeon, Ancient Methods, Perc |
| Hard techno | -6 to -3.5 | -5 to -2 | Tempos keep rising - more and more tracks sit above 180 BPM - with distorted kicks. | Cloudy, Fabitekk, Klangkuenstler |
| Schranz | -5 to -3.5 | -5 to -2 | Dark, distortion-heavy German hard techno. | DJ Rush |
| Hardgroove | -9 to -6 | -5.5 to -2.5 | - | Ben Sims |
| Ambient techno | -20 to -12 | -12 to -5 | - | Gas, The Orb |
| EBM | -8 to -5.5 | -8 to -4.5 | - | Front 242, DAF, Nitzer Ebb |
| Electroclash | -9 to -6 | -5.5 to -2.5 | - | Fischerspooner, Miss Kittin & The Hacker |

#### Trance, psy & hard dance

**Trance**

| Genre | Mix LUFS | Bass vs mix (LU) | Mastering note | Reference artists |
|---|---|---|---|---|
| Trance | -8 to -5 | -6 to -3 | - | Armin van Buuren, Paul van Dyk, Tiësto (early) |
| Uplifting trance | -8 to -5 | -6 to -3 | - | Aly & Fila, Ferry Corsten |
| Progressive trance | -9 to -6 | -6 to -3 | - | - |
| Vocal trance | -8 to -5 | -6 to -3 | - | - |
| Tech trance | -7 to -4 | -6 to -3 | - | - |
| Hard trance | -6 to -3.5 | -5 to -2 | - | - |
| Acid trance | -8 to -5 | -6 to -3 | - | - |
| New-era trance | -8 to -5 | -6 to -3 | 2020s trance revival from DJ-producers worldwide. | DJ HEARTSTRING |

**Psytrance**

| Genre | Mix LUFS | Bass vs mix (LU) | Mastering note | Reference artists |
|---|---|---|---|---|
| Goa trance | -9 to -6 | -6 to -3 | - | Astral Projection, Juno Reactor |
| Psytrance (full-on) | -7 to -4 | -6 to -3 | - | Infected Mushroom, Astrix, Vini Vici |
| Progressive psytrance | -8 to -5 | -6 to -3 | - | Ace Ventura, Liquid Soul |
| Dark psy | -8 to -5 | -6.5 to -3 | - | - |
| Forest psy | -9 to -6 | -6.5 to -3 | - | - |
| Hi-tech | -7 to -4 | -6.5 to -3 | - | - |
| Psycore | -8 to -5 | -6.5 to -3 | - | - |
| Suomisaundi | -9 to -6 | -6 to -3 | - | - |
| Psybient | -14 to -9 | -8 to -3.5 | - | Shpongle, Ott, Carbon Based Lifeforms |
| Psydub | -14 to -9 | -7.5 to -3 | - | - |

**Hard dance**

| Genre | Mix LUFS | Bass vs mix (LU) | Mastering note | Reference artists |
|---|---|---|---|---|
| Hardstyle | -6 to -3.5 | -5 to -2 | - | Headhunterz, Brennan Heart, Da Tweekaz |
| Euphoric hardstyle | -6 to -3.5 | -5 to -2 | - | - |
| Rawstyle | -5 to -3.5 | -5 to -2 | - | Radical Redemption, Warface, Rebelion |
| Gabber | -5 to -3.5 | -5.5 to -2.5 | Distorted 909 kicks at 160-200 BPM. | Angerfist, Neophyte |
| Happy hardcore | -6 to -3.5 | -5 to -2 | - | Scott Brown, Hixxy |
| UK hardcore | -6 to -3.5 | -5 to -2 | - | Gammer, Darren Styles |
| Frenchcore | -5 to -3.5 | -5 to -2 | - | Dr. Peacock, Sefa |
| Uptempo hardcore | -5 to -3.5 | -5 to -2 | - | - |
| Terrorcore | -5 to -3.5 | -5 to -2 | - | - |
| Speedcore | -5 to -3.5 | -5.5 to -2.5 | - | - |
| Extratone | -5 to -3.5 | -5.5 to -2.5 | - | - |
| Industrial hardcore | -5 to -3.5 | -5 to -2 | - | - |
| Hard house | -7 to -4 | -5 to -2 | - | - |
| Jumpstyle | -6 to -3.5 | -5 to -2 | - | - |
| Hardtekk | -5 to -3.5 | -5 to -2 | Hard, pitched-up rave techno. | Fabitekk |
| Makina | -6 to -3.5 | -5 to -2 | Spanish rave style. | - |
| Hardbass | -5 to -3.5 | -5 to -2 | - | - |
| Funkot | -5 to -3.5 | -5 to -2 | Indonesian funky house / hardcore. | - |

#### UK garage & club

**Garage, grime & club**

| Genre | Mix LUFS | Bass vs mix (LU) | Mastering note | Reference artists |
|---|---|---|---|---|
| UK garage | -8 to -5 | -5 to -2 | - | MJ Cole, Artful Dodger, Todd Edwards |
| 2-step | -8 to -5 | -5 to -2 | - | Artful Dodger, Craig David |
| Speed garage | -8 to -5 | -5 to -2 | - | - |
| Bassline | -7 to -4 | -4.5 to -1.5 | Wobbly, mid-heavy basslines over 4x4 garage. | T2, DJ Q |
| UK funky | -8 to -5 | -5 to -2 | - | Roska, Crazy Cousinz |
| Future garage | -10 to -7 | -5 to -2 | - | Burial |
| Post-dubstep | -9 to -6 | -5 to -2 | - | James Blake, Mount Kimbie |
| Jersey club | -7 to -4 | -5 to -2 | - | DJ Sliink, Cookiee Kawaii |
| Baltimore club | -8 to -5 | -5 to -2 | - | Rod Lee |
| Philly club | -8 to -5 | -5 to -2 | - | - |
| Footwork (juke) | -9 to -6 | -4 to -1 | 160 BPM, chopped vocals and 808 sub. | DJ Rashad, RP Boo, Traxman |
| Deconstructed club | -7 to -3.5 | -7 to -3 | Dance music taken apart into abstract, textural sound design. | Arca, Lotic |
| Asian diasporic club | -8 to -5 | -5 to -2 | Network of queer and working-class Asian club micro-genres. | Bootleg KTV |

#### Downtempo, ambient & internet

**Downtempo & trip hop**

| Genre | Mix LUFS | Bass vs mix (LU) | Mastering note | Reference artists |
|---|---|---|---|---|
| Downtempo | -14 to -10 | -8 to -4 | - | Bonobo, Thievery Corporation |
| Trip hop | -14 to -10 | -7.5 to -3.5 | - | Massive Attack, Portishead, Tricky |
| Chillout | -15 to -11 | -8 to -4 | - | - |
| Chillwave | -14 to -10 | -8 to -4 | - | Washed Out, Toro y Moi, Neon Indian |
| Witch house | -12 to -8 | -6 to -3 | Occult, slowed, reverb-drenched electronics. | Salem, oOoOO |
| Nu jazz | -14 to -10 | -8 to -4 | - | St Germain, The Cinematic Orchestra |
| Folktronica | -16 to -11 | -12 to -6 | - | Four Tet, Bibio |
| IDM | -10 to -7 | -5 to -2 | - | Aphex Twin, Autechre, Boards of Canada, Squarepusher |
| Glitch | -9 to -5 | -7 to -3 | - | Oval, Alva Noto |
| Wonky | -9 to -6 | -4.5 to -1.5 | - | Flying Lotus, Hudson Mohawke, Rustie |
| Electronica | -10 to -7 | -7 to -3.5 | - | - |
| Plunderphonics | -14 to -10 | -8 to -4 | - | The Avalanches, John Oswald |

**Synthwave & retro**

| Genre | Mix LUFS | Bass vs mix (LU) | Mastering note | Reference artists |
|---|---|---|---|---|
| Synthwave | -11 to -8 | -7 to -3.5 | - | The Midnight, Kavinsky, FM-84 |
| Darksynth | -8 to -5.5 | -8 to -4.5 | - | Perturbator, Carpenter Brut |
| Outrun | -10 to -7 | -7 to -3.5 | - | - |
| Future funk | -10 to -7 | -7 to -3.5 | - | Yung Bae, Saint Pepsi |

**Vaporwave & internet**

| Genre | Mix LUFS | Bass vs mix (LU) | Mastering note | Reference artists |
|---|---|---|---|---|
| Vaporwave | -16 to -12 | -8 to -4 | - | Macintosh Plus |
| Eccojams | -16 to -12 | -8 to -4 | - | - |
| Mallsoft | -17 to -13 | -8.5 to -4.5 | - | - |
| Slushwave | -17 to -13 | -8 to -4 | - | - |
| Signalwave (broken transmission) | -16 to -12 | -8 to -4 | - | - |
| Hardvapour | -6 to -3.5 | -7 to -3 | - | - |
| Simpsonwave | -16 to -12 | -8 to -4 | - | - |
| Late night lo-fi | -16 to -12 | -8 to -4 | - | - |
| VHS pop | -15 to -11 | -8 to -4 | - | - |
| Utopian virtual | -20 to -12 | -12 to -5 | - | - |
| Barber beats | -16 to -12 | -8 to -4 | - | - |
| Tänzelcore (Keller synth) | -10 to -7 | -7 to -3.5 | - | - |
| Nightcore | -6 to -3.5 | -7 to -3 | Sped-up, pitched-up remixes. | - |
| Sped up | -7 to -3.5 | -7 to -3 | - | - |
| Slowed + reverb | -15 to -11 | -8 to -4 | Slowed edits move the low end down in pitch: check the sub after slowing. | - |

**Ambient & experimental**

| Genre | Mix LUFS | Bass vs mix (LU) | Mastering note | Reference artists |
|---|---|---|---|---|
| Ambient | -20 to -12 | -12 to -5 | - | Brian Eno, Stars of the Lid |
| Dark ambient | -20 to -12 | -12 to -5 | - | Lustmord |
| Drone | -20 to -12 | -11.5 to -4.5 | - | Eliane Radigue |
| New age | -20 to -12 | -12 to -5 | - | - |
| Space ambient | -20 to -12 | -12 to -5 | - | - |
| Dungeon synth | -20 to -12 | -12 to -5 | Lo-fi synthesizer music with medieval-fantasy moods. | Mortiis, Erang |
| Noise | -7 to -3.5 | -7 to -3 | - | Merzbow, Wolf Eyes |
| Industrial | -8 to -5.5 | -8 to -4.5 | - | Throbbing Gristle, Nine Inch Nails, Ministry |
| Musique concrète | -23 to -14 | -14 to -7 | - | - |

Group notes (used when a genre has no note of its own) are in `Resources/Genres/`.

### Pop, R&B & Soul (53)

#### Pop

**Pop**

| Genre | Mix LUFS | Bass vs mix (LU) | Mastering note | Reference artists |
|---|---|---|---|---|
| Pop | -10 to -7 | -7 to -3.5 | - | Taylor Swift, Dua Lipa, The Weeknd |
| Dance-pop | -9 to -6 | -7 to -3.5 | - | Dua Lipa, Lady Gaga, Kylie Minogue |
| Electropop | -9 to -6 | -7 to -3.5 | - | Robyn, Charli XCX, CHVRCHES |
| Synth-pop | -11 to -8 | -7 to -3.5 | - | Depeche Mode, Pet Shop Boys, a-ha |
| Teen pop | -10 to -7 | -7 to -3.5 | - | - |
| Indie pop | -11 to -8 | -7.5 to -4 | - | Lorde, Carly Rae Jepsen |
| Bedroom pop | -14 to -10 | -8 to -4 | - | Clairo, Rex Orange County, beabadoobee |
| Dream pop | -12 to -9 | -8 to -4.5 | - | Beach House, Cocteau Twins |
| Art pop | -11 to -8 | -7 to -3.5 | - | Björk, Kate Bush, FKA twigs |
| Alt-pop | -10 to -7 | -7 to -3.5 | - | Billie Eilish, Lorde |
| Sophisti-pop | -12 to -9 | -7 to -3.5 | - | Sade, Prefab Sprout |
| Baroque pop | -12 to -9 | -8 to -4.5 | - | - |
| Chamber pop | -16 to -11 | -12 to -6 | - | - |
| Bubblegum pop | -10 to -7 | -7 to -3.5 | - | - |
| Adult contemporary | -12 to -9 | -7 to -3.5 | - | - |
| Europop | -10 to -7 | -7 to -3.5 | - | - |
| Schlager | -11 to -8 | -7 to -3.5 | - | - |
| Christian pop (CCM) | -11 to -8 | -7 to -3.5 | - | - |
| Eclectic new indie | -11 to -8 | -9 to -5 | Guitar-driven alternative blending pop-punk and bedroom acoustic with hip-hop trends such as jerk (SoundCloud 2026). | crayon, Bunii, aeter, yiru |

**Asian pop**

| Genre | Mix LUFS | Bass vs mix (LU) | Mastering note | Reference artists |
|---|---|---|---|---|
| K-pop | -9 to -6 | -7 to -3.5 | - | BTS, BLACKPINK, NewJeans, Stray Kids |
| J-pop | -10 to -7 | -7 to -3.5 | - | Utada Hikaru, YOASOBI, Kenshi Yonezu |
| City pop | -12 to -9 | -8 to -4.5 | - | Tatsuro Yamashita, Mariya Takeuchi, Anri |
| Anison (anime songs) | -9 to -6 | -7 to -3.5 | - | - |
| Vocaloid | -9 to -6 | -7 to -3.5 | - | - |
| Mandopop | -10 to -7 | -7 to -3.5 | - | Jay Chou, JJ Lin |
| Cantopop | -11 to -8 | -7 to -3.5 | - | - |
| T-pop | -10 to -7 | -7 to -3.5 | - | - |
| OPM | -10 to -7 | -7 to -3.5 | - | - |
| P-pop | -10 to -7 | -7 to -3.5 | - | - |
| V-pop | -10 to -7 | -7 to -3.5 | - | - |

#### R&B, soul & funk

**R&B**

| Genre | Mix LUFS | Bass vs mix (LU) | Mastering note | Reference artists |
|---|---|---|---|---|
| Contemporary R&B | -11 to -8 | -6.5 to -3 | - | Beyoncé, SZA, Usher |
| Alternative R&B | -12 to -9 | -6.5 to -3 | - | Frank Ocean, Kelela, The Weeknd (early) |
| Trap soul | -11 to -8 | -6 to -2.5 | - | Bryson Tiller, 6LACK, PARTYNEXTDOOR |
| Neo soul | -13 to -10 | -7 to -3.5 | - | Erykah Badu, D'Angelo, Jill Scott |
| New jack swing | -11 to -8 | -6.5 to -3 | - | Teddy Riley, Bobby Brown, Bell Biv DeVoe |
| Quiet storm | -13 to -10 | -6.5 to -3 | - | - |
| 90s R&B | -11 to -8 | -6.5 to -3 | - | TLC, Aaliyah, Brandy |
| UK R&B | -11 to -8 | -6.5 to -3 | - | Jorja Smith, Cleo Sol |
| Afro R&B | -10 to -7 | -5 to -2 | - | - |

**Soul & gospel**

| Genre | Mix LUFS | Bass vs mix (LU) | Mastering note | Reference artists |
|---|---|---|---|---|
| Soul | -14 to -11 | -7.5 to -4 | - | Aretha Franklin, Otis Redding, Marvin Gaye |
| Motown | -14 to -11 | -7.5 to -4 | - | The Supremes, Stevie Wonder |
| Northern soul | -14 to -11 | -7.5 to -4 | - | - |
| Southern soul | -14 to -11 | -7.5 to -4 | - | Al Green, Wilson Pickett |
| Psychedelic soul | -14 to -11 | -7 to -3.5 | - | Sly & the Family Stone |
| Gospel | -13 to -10 | -7 to -3.5 | - | Mahalia Jackson, Kirk Franklin |
| Contemporary gospel | -12 to -9 | -6.5 to -3 | - | Kirk Franklin, Tasha Cobbs |

**Funk & disco**

| Genre | Mix LUFS | Bass vs mix (LU) | Mastering note | Reference artists |
|---|---|---|---|---|
| Funk | -13 to -10 | -6.5 to -3 | - | James Brown, Parliament-Funkadelic |
| P-funk | -13 to -10 | -6.5 to -3 | - | Parliament-Funkadelic, Bootsy Collins |
| Boogie | -13 to -10 | -6.5 to -3 | - | - |
| Disco | -13 to -10 | -6.5 to -3 | - | Chic, Donna Summer, Bee Gees |
| Go-go | -12 to -9 | -6.5 to -3 | DC percussion-driven funk - the root of today's DMV flows. | Chuck Brown, Rare Essence |
| Electro-funk | -12 to -9 | -6.5 to -3 | - | Zapp & Roger |
| Modern funk | -12 to -9 | -6.5 to -3 | - | Dâm-Funk, Chromeo |

Group notes (used when a genre has no note of its own) are in `Resources/Genres/`.

### Rock / Metal (88)

**Rock**

| Genre | Mix LUFS | Bass vs mix (LU) | Mastering note | Reference artists |
|---|---|---|---|---|
| Rock | -10 to -7 | -9 to -5 | - | Led Zeppelin, Foo Fighters, Queens of the Stone Age |
| Classic rock | -12 to -9 | -9 to -5 | - | The Rolling Stones, Led Zeppelin, The Who |
| Hard rock | -10 to -7 | -9 to -5 | - | AC/DC, Guns N' Roses |
| Alternative rock | -10 to -7 | -9 to -5 | - | Radiohead, R.E.M., Pixies |
| Indie rock | -11 to -8 | -9 to -5 | - | Arctic Monkeys, The Strokes |
| Grunge | -10 to -7 | -9 to -5 | - | Nirvana, Soundgarden, Pearl Jam |
| Post-grunge | -9 to -6 | -9 to -5 | - | - |
| Garage rock | -11 to -8 | -9 to -5 | - | The Stooges, The White Stripes |
| Psychedelic rock | -12 to -9 | -9 to -5 | - | Pink Floyd (early), Tame Impala |
| Progressive rock | -12 to -9 | -9 to -5 | - | Pink Floyd, Yes, King Crimson |
| Blues rock | -12 to -9 | -9 to -5 | - | Cream, The Black Keys |
| Southern rock | -11 to -8 | -9 to -5 | - | Lynyrd Skynyrd |
| Stoner rock | -10 to -7 | -8.5 to -4.5 | - | Kyuss, Queens of the Stone Age |
| Shoegaze | -11 to -8 | -9 to -5 | Walls of guitar: watch the 200-500 Hz build-up. | My Bloody Valentine, Slowdive |
| Post-rock | -13 to -10 | -9 to -5 | - | Explosions in the Sky, Godspeed You! Black Emperor |
| Math rock | -12 to -9 | -9 to -5 | - | Battles, toe |
| Noise rock | -10 to -7 | -9 to -5 | - | Sonic Youth, Big Black |
| Post-punk | -11 to -8 | -9 to -5 | - | Joy Division, Fontaines D.C. |
| New wave | -12 to -9 | -9 to -5 | - | Talking Heads, Blondie |
| Britpop | -11 to -8 | -9 to -5 | - | Oasis, Blur, Pulp |
| Arena rock | -10 to -7 | -9 to -5 | - | - |
| Soft rock | -13 to -10 | -9.5 to -5.5 | - | Eagles |
| Yacht rock | -13 to -10 | -9.5 to -5.5 | - | - |
| Surf rock | -12 to -9 | -9.5 to -5.5 | - | - |
| Rockabilly | -13 to -10 | -10 to -6 | - | - |
| Glam rock | -12 to -9 | -9 to -5 | - | - |
| Art rock | -12 to -9 | -9 to -5 | - | - |
| Krautrock | -12 to -9 | -9 to -5 | - | Can, Neu! |
| Space rock | -11 to -8 | -9 to -5 | - | - |
| Jangle pop | -12 to -9 | -9.5 to -5.5 | - | - |
| Slowcore | -13 to -10 | -9.5 to -5.5 | - | - |
| Funk rock | -10 to -7 | -9 to -5 | - | Red Hot Chili Peppers |
| Rap rock | -9 to -6 | -8.5 to -4.5 | - | Beastie Boys |
| Pop rock | -9 to -6 | -9 to -5 | - | - |
| Power pop | -10 to -7 | -9 to -5 | - | - |
| Midwest emo | -11 to -8 | -9 to -5 | - | American Football, Cap'n Jazz |
| J-rock | -10 to -7 | -9 to -5 | - | - |
| Visual kei | -10 to -7 | -9 to -5 | - | - |
| Latin rock | -10 to -7 | -9 to -5 | - | Soda Stereo, Maná |

**Metal**

| Genre | Mix LUFS | Bass vs mix (LU) | Mastering note | Reference artists |
|---|---|---|---|---|
| Heavy metal | -9 to -6.5 | -8 to -4.5 | - | Black Sabbath, Iron Maiden, Judas Priest |
| Thrash metal | -8 to -5.5 | -8 to -4.5 | - | Metallica, Slayer, Megadeth |
| Speed metal | -9 to -6.5 | -8 to -4.5 | - | Motörhead |
| Groove metal | -8 to -5.5 | -8 to -4.5 | - | Pantera, Lamb of God |
| Death metal | -8 to -5.5 | -8 to -4.5 | - | Death, Morbid Angel, Cannibal Corpse |
| Technical death metal | -8 to -5.5 | -8 to -4.5 | - | - |
| Melodic death metal | -8 to -5.5 | -8 to -4.5 | - | In Flames, At the Gates |
| Black metal | -9 to -6.5 | -9 to -5.5 | Thin, cold and treble-heavy by tradition: don't force a modern sub into it. | Mayhem, Darkthrone, Emperor |
| Atmospheric black metal | -10 to -7.5 | -9 to -5.5 | - | - |
| Blackgaze | -9 to -6.5 | -8.5 to -5 | Black metal intensity over shoegaze haze. | Deafheaven, Alcest |
| Doom metal | -9 to -6.5 | -7.5 to -4 | - | Candlemass, Electric Wizard |
| Sludge metal | -7 to -4.5 | -7.5 to -4 | - | Eyehategod, Crowbar |
| Stoner metal | -8 to -5.5 | -7.5 to -4 | - | Sleep, Electric Wizard |
| Drone metal | -10 to -7.5 | -7.5 to -4 | - | Sunn O))) |
| Power metal | -8 to -5.5 | -8 to -4.5 | - | Helloween, Blind Guardian |
| Symphonic metal | -9 to -6.5 | -8 to -4.5 | - | Nightwish, Epica |
| Progressive metal | -9 to -6.5 | -8 to -4.5 | - | Dream Theater, Tool |
| Djent | -7 to -4.5 | -8 to -4.5 | - | Meshuggah, Periphery, Animals as Leaders |
| Metalcore | -7 to -4.5 | -8 to -4.5 | - | Killswitch Engage, Architects, Bring Me the Horizon |
| Deathcore | -7 to -4.5 | -7.5 to -4 | - | Whitechapel, Suicide Silence, Lorna Shore |
| Nu metal | -7 to -4.5 | -7.5 to -4 | - | Korn, Linkin Park, Slipknot |
| Rap metal | -8 to -5.5 | -7.5 to -4 | - | Rage Against the Machine, Body Count |
| Industrial metal | -7 to -4.5 | -8 to -4.5 | - | Rammstein, Ministry |
| Alternative metal | -8 to -5.5 | -8 to -4.5 | - | Deftones, System of a Down |
| Gothic metal | -8 to -5.5 | -8 to -4.5 | - | Type O Negative |
| Folk metal | -9 to -6.5 | -8 to -4.5 | - | Eluveitie, Korpiklaani |
| Grindcore | -7 to -4.5 | -8.5 to -5 | - | Napalm Death, Pig Destroyer |
| Mathcore | -8 to -5.5 | -8 to -4.5 | - | The Dillinger Escape Plan, Converge |
| Post-metal | -9 to -6.5 | -8 to -4.5 | - | Isis, Neurosis |
| Kawaii metal | -7 to -4.5 | -8 to -4.5 | - | BABYMETAL |

**Punk & hardcore**

| Genre | Mix LUFS | Bass vs mix (LU) | Mastering note | Reference artists |
|---|---|---|---|---|
| Punk rock | -9 to -6 | -9.5 to -5.5 | - | Ramones, Sex Pistols, The Clash |
| Hardcore punk | -9 to -6 | -9.5 to -5.5 | - | Black Flag, Minor Threat, Bad Brains |
| Pop punk | -9 to -6 | -9 to -5 | - | Blink-182, Green Day, Paramore |
| Skate punk | -9 to -6 | -9 to -5 | - | NOFX, Pennywise |
| Post-hardcore | -9 to -6 | -9 to -5 | - | Fugazi, At the Drive-In |
| Emo (2000s) | -9 to -6 | -9 to -5 | - | My Chemical Romance, Taking Back Sunday |
| Screamo | -9 to -6 | -9 to -5 | - | - |
| Melodic hardcore | -9 to -6 | -9 to -5 | - | - |
| Crust punk | -8 to -5.5 | -8 to -4.5 | - | - |
| D-beat | -8 to -5.5 | -8 to -4.5 | - | Discharge |
| Powerviolence | -7 to -4.5 | -8 to -4.5 | - | - |
| Oi! | -10 to -7 | -9 to -5 | - | Cock Sparrer, Sham 69 |
| Street punk | -10 to -7 | -9 to -5 | - | - |
| Ska punk | -10 to -7 | -9 to -5 | - | Sublime, Reel Big Fish, Streetlight Manifesto |
| Horror punk | -10 to -7 | -9 to -5 | - | Misfits |
| Garage punk | -10 to -7 | -9 to -5 | - | - |
| Riot grrrl | -10 to -7 | -9 to -5 | - | Bikini Kill, Sleater-Kinney |
| Anarcho-punk | -10 to -7 | -9 to -5 | - | Crass |
| Egg punk | -11 to -8 | -9.5 to -5.5 | Lo-fi, wiry 2020s punk. | Coneheads |

Group notes (used when a genre has no note of its own) are in `Resources/Genres/`.

### Latin & Caribbean (56)

**Reggaeton & Latin urban**

| Genre | Mix LUFS | Bass vs mix (LU) | Mastering note | Reference artists |
|---|---|---|---|---|
| Reggaeton | -8 to -5 | -5 to -2 | - | Daddy Yankee, Bad Bunny, J Balvin, Karol G |
| Latin trap | -9 to -6 | -4 to -1 | - | Bad Bunny (early), Anuel AA, Arcángel |
| Dembow (Dominican) | -7 to -4 | -5 to -2 | Faster, rawer Dominican dembow. | El Alfa, Rochy RD |
| Neoperreo | -9 to -6 | -5 to -2 | Experimental, diasporic reggaeton beyond traditional perreo. | Tomasa del Real, AKRIILA |
| Perreo (old school) | -9 to -6 | -5 to -2 | - | - |
| Mexican alt-reggaeton | -8 to -5 | -5 to -2 | 2026 SoundCloud scene fusing reggaeton, trap, plugg, alternative and jerk around La Obsession Factory. | Doony Graff, Ezya, Alanis Yuki, GlobalBoy, Nokyya |
| Corridos tumbados | -9 to -6 | -5.5 to -2.5 | Regional Mexican corridos fused with trap and hip-hop. | Natanael Cano, Peso Pluma, Junior H, Fuerza Regida, Eslabon Armado |
| Corridos bélicos | -9 to -6 | -5.5 to -2.5 | - | - |
| RKT (Argentina) | -7 to -4 | -5 to -2 | Argentine cumbia-reggaeton party style. | - |
| Cumbia 420 | -8 to -5 | -5 to -2 | - | L-Gante |
| Guaracha (aleteo) | -7 to -4 | -5 to -2 | - | - |
| Champeta | -8 to -5 | -5 to -2 | - | - |
| Mambo (Dominican urban) | -7 to -4 | -5 to -2 | - | - |
| Latin pop | -9 to -6 | -5 to -2 | - | Shakira, Enrique Iglesias |

**Latin traditional & regional**

| Genre | Mix LUFS | Bass vs mix (LU) | Mastering note | Reference artists |
|---|---|---|---|---|
| Salsa | -11 to -8 | -6 to -3 | - | Héctor Lavoe, Celia Cruz, Marc Anthony |
| Bachata | -10 to -7 | -5.5 to -2.5 | - | Romeo Santos, Aventura |
| Merengue | -10 to -7 | -5.5 to -2.5 | - | Juan Luis Guerra |
| Cumbia | -10 to -7 | -5.5 to -2.5 | - | Los Ángeles Azules |
| Cumbia villera | -9 to -6 | -5 to -2 | - | - |
| Banda | -10 to -7 | -5.5 to -2.5 | - | Banda MS, Banda El Recodo |
| Norteño | -11 to -8 | -6 to -3 | - | Los Tigres del Norte |
| Sierreño | -11 to -8 | -6 to -3 | - | - |
| Mariachi | -16 to -11 | -12 to -6 | - | - |
| Vallenato | -11 to -8 | -6 to -3 | - | Carlos Vives |
| Tango | -16 to -11 | -12 to -6 | - | Astor Piazzolla, Carlos Gardel |
| Bolero | -16 to -11 | -12 to -6 | - | - |

**Brazil**

| Genre | Mix LUFS | Bass vs mix (LU) | Mastering note | Reference artists |
|---|---|---|---|---|
| Funk carioca (baile funk) | -6 to -3.5 | -5 to -1.5 | - | DJ Marlboro, Anitta |
| Funk mandelão | -5 to -3.5 | -4.5 to -1 | Ultra-loud São Paulo funk with the bass pushed into distortion on purpose. | - |
| Funk automotivo | -5 to -3.5 | -4.5 to -1 | - | - |
| Funk bruxaria | -5 to -3.5 | -5 to -1.5 | Dark, eerie São Paulo funk. | - |
| Brega funk | -6 to -3.5 | -5 to -1.5 | - | - |
| Sertanejo | -11 to -8 | -7 to -3.5 | - | Marília Mendonça, Jorge & Mateus |
| Pagode | -10 to -7 | -5.5 to -2.5 | - | - |
| Samba | -16 to -11 | -12 to -6 | - | - |
| Axé | -9 to -6 | -5 to -2 | - | - |
| Forró | -16 to -11 | -12 to -6 | - | - |
| Arrocha | -9 to -6 | -5 to -2 | - | - |
| Tecnobrega | -8 to -5 | -5 to -2 | - | - |
| MPB | -16 to -11 | -12 to -6 | - | Caetano Veloso, Gilberto Gil |
| Bossa nova | -17 to -12 | -12.5 to -6.5 | - | João Gilberto, Antônio Carlos Jobim |

**Caribbean**

| Genre | Mix LUFS | Bass vs mix (LU) | Mastering note | Reference artists |
|---|---|---|---|---|
| Reggae | -10 to -7 | -5 to -2 | - | Bob Marley, Peter Tosh |
| Roots reggae | -11 to -8 | -5 to -2 | - | - |
| Dub | -12 to -9 | -4.5 to -1.5 | Bass and space: big mono sub and long echoes - don't over-limit. | King Tubby, Lee "Scratch" Perry, Scientist |
| Dancehall | -9 to -6 | -5 to -2 | - | Vybz Kartel, Sean Paul, Popcaan |
| Ragga | -10 to -7 | -5 to -2 | - | - |
| Bashment | -10 to -7 | -5 to -2 | - | - |
| Lovers rock | -12 to -9 | -5.5 to -2.5 | - | - |
| Reggae fusion | -10 to -7 | -5 to -2 | - | - |
| Ska | -12 to -9 | -6 to -3 | - | The Skatalites |
| Rocksteady | -13 to -10 | -6 to -3 | - | - |
| Shatta | -9 to -6 | -5 to -2 | - | - |
| Soca | -7 to -4 | -5 to -2 | - | Machel Montano |
| Calypso | -16 to -11 | -12 to -6 | - | - |
| Kompa | -10 to -7 | -5.5 to -2.5 | - | - |
| Zouk | -10 to -7 | -5.5 to -2.5 | - | Kassav' |
| Bouyon | -7 to -4 | -5 to -2 | - | - |

Group notes (used when a genre has no note of its own) are in `Resources/Genres/`.

### World (62)

#### Africa

**West Africa**

| Genre | Mix LUFS | Bass vs mix (LU) | Mastering note | Reference artists |
|---|---|---|---|---|
| Afrobeats | -9 to -6 | -5 to -2 | - | Burna Boy, Wizkid, Davido, Rema |
| Afrobeat (Fela) | -12 to -9 | -6 to -3 | - | Fela Kuti, Tony Allen |
| Afro-fusion | -9 to -6 | -5 to -2 | - | Burna Boy |
| Alté | -10 to -7 | -5 to -2 | - | Odunsi (The Engine) |
| Naija street-pop | -8 to -5 | -5 to -2 | - | Olamide |
| Afropiano | -9 to -6 | -4.5 to -1.5 | Afrobeats carried by amapiano log drums. | - |
| Highlife | -12 to -9 | -6 to -3 | - | - |
| Hiplife | -9 to -6 | -5 to -2 | - | - |
| Azonto | -9 to -6 | -5 to -2 | - | - |
| Coupé-décalé | -9 to -6 | -5 to -2 | - | - |
| Afro trap | -9 to -6 | -4.5 to -1.5 | - | MHD |

**Southern & East Africa**

| Genre | Mix LUFS | Bass vs mix (LU) | Mastering note | Reference artists |
|---|---|---|---|---|
| Amapiano | -9 to -6 | -4 to -1 | Log-drum basslines are the hook: keep their pitch clear and mono, the percussion crisp, and don't over-limit. | Kabza De Small, DJ Maphorisa, Uncle Waffles, Tyler ICU |
| Private school amapiano | -10 to -7 | -4.5 to -1.5 | - | Kelvin Momo |
| Gqom | -8 to -5 | -4.5 to -1.5 | Dark, broken-beat Durban house. | DJ Lag, Babes Wodumo |
| Kwaito | -9 to -6 | -5 to -2 | - | - |
| 3-step | -9 to -6 | -5 to -2 | - | - |
| Sgubhu | -9 to -6 | -5 to -2 | - | - |
| Bacardi | -9 to -6 | -5 to -2 | - | - |
| Afro tech | -9 to -6 | -5 to -2 | - | - |
| Shangaan electro | -8 to -5 | -5 to -2 | - | - |
| Bongo flava | -9 to -6 | -5 to -2 | - | Diamond Platnumz |
| Singeli | -7 to -4 | -5 to -2 | Ultra-fast Tanzanian dance music. | - |
| Gengetone | -9 to -6 | -5 to -2 | - | - |
| Kuduro | -8 to -5 | -5 to -2 | - | - |
| Kizomba | -11 to -8 | -5.5 to -2.5 | - | - |
| Soukous | -11 to -8 | -5.5 to -2.5 | - | - |
| Ndombolo | -10 to -7 | -5 to -2 | - | - |
| Mbalax | -11 to -8 | -5.5 to -2.5 | - | - |
| Ethio-jazz | -16 to -11 | -12 to -6 | - | Mulatu Astatke |
| Desert blues | -16 to -11 | -12 to -6 | - | Tinariwen |

#### Asia, Middle East & Europe

**South Asia**

| Genre | Mix LUFS | Bass vs mix (LU) | Mastering note | Reference artists |
|---|---|---|---|---|
| Bollywood (filmi) | -10 to -7 | -7 to -3.5 | - | A. R. Rahman, Pritam |
| Bhangra | -8 to -5 | -4.5 to -1.5 | Dhol-driven Punjabi dance music. | Panjabi MC, Diljit Dosanjh |
| Punjabi pop | -10 to -7 | -6.5 to -3 | - | Diljit Dosanjh, AP Dhillon |
| Hindustani classical | -23 to -14 | -14 to -7 | - | - |
| Carnatic | -23 to -14 | -14 to -7 | - | - |
| Qawwali | -16 to -11 | -12 to -6 | - | Nusrat Fateh Ali Khan |

**Middle East & North Africa**

| Genre | Mix LUFS | Bass vs mix (LU) | Mastering note | Reference artists |
|---|---|---|---|---|
| Arabic pop | -10 to -7 | -7 to -3.5 | - | Amr Diab, Nancy Ajram |
| Mahraganat | -7 to -3.5 | -6.5 to -2.5 | Egyptian electro-shaabi: loud, auto-tuned and distorted. | - |
| Shaabi | -10 to -7 | -7 to -3.5 | - | - |
| Raï | -10 to -7 | -7 to -3.5 | - | Khaled, Cheb Mami |
| Khaleeji | -10 to -7 | -7 to -3.5 | - | - |
| Dabke | -8 to -5 | -5 to -2 | - | - |
| Turkish pop | -10 to -7 | -7 to -3.5 | - | Tarkan |
| Turkish rap | -9 to -6 | -4.5 to -1.5 | - | Ezhel, Ceza |
| Arabesk | -16 to -11 | -12 to -6 | - | - |
| Persian pop | -10 to -7 | -7 to -3.5 | - | - |
| Mizrahi | -10 to -7 | -7 to -3.5 | - | - |

**East & Southeast Asia**

| Genre | Mix LUFS | Bass vs mix (LU) | Mastering note | Reference artists |
|---|---|---|---|---|
| Enka | -16 to -11 | -12 to -6 | - | - |
| Guofeng (Chinese style) | -16 to -11 | -12 to -6 | - | - |
| Dangdut | -11 to -8 | -7 to -3.5 | - | - |
| Dangdut koplo | -8 to -5 | -5 to -2 | - | - |

**Europe (regional)**

| Genre | Mix LUFS | Bass vs mix (LU) | Mastering note | Reference artists |
|---|---|---|---|---|
| Turbo-folk | -9 to -6 | -7 to -3.5 | - | - |
| Manele | -10 to -7 | -7 to -3.5 | - | - |
| Chalga | -10 to -7 | -7 to -3.5 | - | - |
| Laïko | -10 to -7 | -7 to -3.5 | - | - |
| Rebetiko | -16 to -11 | -12 to -6 | - | - |
| Fado | -16 to -11 | -12 to -6 | - | Amália Rodrigues |
| Flamenco | -16 to -11 | -12 to -6 | - | Paco de Lucía |
| Nuevo flamenco | -9 to -6 | -5 to -2 | - | Rosalía |
| Chanson | -16 to -11 | -12 to -6 | - | Édith Piaf, Jacques Brel |
| Klezmer | -16 to -11 | -12 to -6 | - | - |
| Polka | -16 to -11 | -12 to -6 | - | - |

Group notes (used when a genre has no note of its own) are in `Resources/Genres/`.

### Jazz, Blues, Country & Folk (43)

**Jazz**

| Genre | Mix LUFS | Bass vs mix (LU) | Mastering note | Reference artists |
|---|---|---|---|---|
| Jazz | -16 to -11 | -12 to -6 | - | Miles Davis, John Coltrane |
| Swing & big band | -16 to -11 | -12 to -6 | - | Duke Ellington, Count Basie |
| Bebop | -16 to -11 | -12 to -6 | - | Charlie Parker, Dizzy Gillespie |
| Cool jazz | -16 to -11 | -12 to -6 | - | Chet Baker, Dave Brubeck |
| Hard bop | -16 to -11 | -12 to -6 | - | Art Blakey, Horace Silver |
| Modal jazz | -16 to -11 | -12 to -6 | - | Miles Davis (Kind of Blue) |
| Free jazz | -16 to -11 | -12 to -6 | - | Ornette Coleman |
| Spiritual jazz | -16 to -11 | -12 to -6 | - | Alice Coltrane, Pharoah Sanders |
| Vocal jazz | -16 to -11 | -12 to -6 | - | Ella Fitzgerald, Billie Holiday |
| Latin jazz | -16 to -11 | -12 to -6 | - | Tito Puente |
| Gypsy jazz | -16 to -11 | -12 to -6 | - | Django Reinhardt |
| Jazz fusion | -14 to -9 | -11 to -5 | - | Weather Report, Herbie Hancock, Mahavishnu Orchestra |
| Smooth jazz | -13 to -10 | -6.5 to -3 | - | Kenny G, George Benson |
| Acid jazz | -12 to -9 | -6.5 to -3 | - | Jamiroquai, Incognito |
| UK jazz (new wave) | -14 to -9 | -11 to -5 | - | Shabaka Hutchings, Ezra Collective, Nubya Garcia |

**Blues**

| Genre | Mix LUFS | Bass vs mix (LU) | Mastering note | Reference artists |
|---|---|---|---|---|
| Delta blues | -16 to -11 | -12.5 to -6.5 | - | Robert Johnson |
| Chicago blues | -15 to -10 | -12 to -6 | - | Muddy Waters, Howlin' Wolf |
| Electric blues | -12 to -9 | -9 to -5 | - | B.B. King, Buddy Guy |
| Texas blues | -12 to -9 | -9 to -5 | - | Stevie Ray Vaughan |
| Soul blues | -13 to -10 | -6.5 to -3 | - | - |

**Country**

| Genre | Mix LUFS | Bass vs mix (LU) | Mastering note | Reference artists |
|---|---|---|---|---|
| Country | -11 to -8 | -8 to -4.5 | - | Johnny Cash, Dolly Parton, Chris Stapleton |
| Modern country | -10 to -7 | -7.5 to -4 | - | Morgan Wallen, Luke Combs |
| Country pop | -10 to -7 | -7.5 to -4 | - | Shania Twain |
| Bro-country | -9 to -6 | -7 to -3.5 | - | Florida Georgia Line |
| Outlaw country | -16 to -11 | -12 to -6 | - | Willie Nelson, Waylon Jennings |
| Alt-country | -12 to -9 | -9.5 to -5.5 | - | Wilco, Uncle Tupelo |
| Americana | -16 to -11 | -12 to -6 | - | Jason Isbell, Gillian Welch |
| Bluegrass | -16 to -11 | -12.5 to -6.5 | - | Bill Monroe, Billy Strings |
| Honky-tonk | -16 to -11 | -12 to -6 | - | Hank Williams |
| Western swing | -16 to -11 | -12 to -6 | - | - |
| Red dirt | -11 to -8 | -9 to -5 | - | - |
| Country rap | -10 to -7 | -5 to -2 | - | Jelly Roll, Upchurch, Colt Ford |

**Folk**

| Genre | Mix LUFS | Bass vs mix (LU) | Mastering note | Reference artists |
|---|---|---|---|---|
| Folk | -16 to -11 | -12 to -6 | - | - |
| Indie folk | -16 to -11 | -12 to -6 | - | Bon Iver, Fleet Foxes, Phoebe Bridgers |
| Folk rock | -12 to -9 | -9.5 to -5.5 | - | The Byrds |
| Singer-songwriter | -16 to -11 | -12 to -6 | - | Joni Mitchell, Ed Sheeran |
| Celtic | -16 to -11 | -12 to -6 | - | The Chieftains |
| Sea shanty | -16 to -11 | -12 to -6 | - | - |
| Anti-folk | -16 to -11 | -12 to -6 | - | - |
| Freak folk | -16 to -11 | -12 to -6 | - | Devendra Banhart |
| Neofolk | -16 to -11 | -12 to -6 | - | - |
| Nordic folk | -16 to -11 | -12 to -6 | - | - |
| Appalachian folk | -16 to -11 | -12 to -6 | - | - |

Group notes (used when a genre has no note of its own) are in `Resources/Genres/`.

### Classical & Film (18)

**Classical**

| Genre | Mix LUFS | Bass vs mix (LU) | Mastering note | Reference artists |
|---|---|---|---|---|
| Orchestral | -23 to -14 | -14 to -7 | - | - |
| Chamber music | -23 to -14 | -14 to -7 | - | - |
| Solo piano | -21 to -12 | -14 to -7 | - | - |
| Choral | -23 to -14 | -14 to -7 | - | - |
| Opera | -23 to -14 | -14 to -7 | - | - |
| Baroque | -23 to -14 | -14 to -7 | - | - |
| Minimalism | -23 to -14 | -14 to -7 | - | Steve Reich, Philip Glass |
| Contemporary classical | -23 to -14 | -14 to -7 | - | - |
| Neoclassical (modern) | -19 to -10 | -13 to -6 | - | Ólafur Arnalds, Nils Frahm, Max Richter |

**Film, games & media**

| Genre | Mix LUFS | Bass vs mix (LU) | Mastering note | Reference artists |
|---|---|---|---|---|
| Film score | -19 to -10 | -12.5 to -5.5 | - | Hans Zimmer, John Williams |
| Trailer music | -9 to -6 | -5 to -2 | Hybrid orchestra + synth hits: loud, with a huge low end on the impacts. | Two Steps from Hell, Audiomachine |
| Epic music | -10 to -7 | -5 to -2 | - | - |
| Video game music | -12 to -9 | -7 to -3.5 | - | - |
| Chiptune | -9 to -6 | -8 to -4.5 | Sound-chip square waves are loud and bright: tame 2-5 kHz. | Anamanaguchi, Chipzel |
| Musical theatre | -13 to -10 | -8 to -4.5 | - | - |
| Spoken word | -17 to -8 | -14 to -7 | - | - |
| Children's music | -12 to -9 | -7.5 to -4 | - | - |
| Meditation & sound healing | -22 to -14 | -12 to -5 | - | - |

Group notes (used when a genre has no note of its own) are in `Resources/Genres/`.

## Sources

Genre definitions, scenes and artists:
- Wikipedia: [Plugg](https://en.wikipedia.org/wiki/Plugg), [HexD](https://en.wikipedia.org/wiki/HexD), [List of Internet music genres](https://en.wikipedia.org/wiki/List_of_Internet_music_genres), [Underground hip-hop](https://www.wikiwand.com/en/articles/Underground_hip-hop), [Internet rap](https://www.wikiwand.com/en/articles/Internet_rap), [Sigilkore](https://www.wikiwand.com/en/articles/Sigilkore), Jerk (music genre)
- [No Bells: How microgenres are taking over SoundCloud](https://nobells.blog/soundcloud-microgenres/)
- SoundCloud Music Intelligence Report 2026: [Scenes to watch](https://soundcloud.com/company/music-intelligence-report-2026---scenes-to-watch), [Genre breaking](https://soundcloud.com/company/music-intelligence-report-2026---genre-breaking), [UK underground rap family tree](https://soundcloud.com/company/music-intelligence-report-2026---uk-underground-rap-family-tree)
- [OnesToWatch: 12 underground genres to explore in 2026](https://resources.onestowatch.com/best-underground-music-genres-2026/)
- [Pigeons & Planes: What does underground rap even mean in 2026?](https://www.pigeonsandplanes.com/read/underground-rap-2026-essay), [Atlanta rap is back on track](https://www.pigeonsandplanes.com/read/atlanta-rap-scene-tezzus-sk8star-zukenee-oway-interview)
- last.fm tag wikis: [tread](https://last.fm/tag/tread), [dark plugg](https://last.fm/tag/dark+plugg), [hexd](https://last.fm/tag/hexd), [crushed trap](https://last.fm/tag/crushed+trap), [krushclub](https://last.fm/tag/krushclub)
- [Passion of the Weiss: On the proliferation of tread music](https://passionweiss.com/2017/09/06/tread-music), [WPGU on surge](https://wpgu.com/?p=67253), [Aesthetics Wiki: Krushclub](https://aesthetics.fandom.com/wiki/Krushclub), [melodigging: terror plugg](https://www.melodigging.com/genre/terror-plugg)
- [Spotify newsroom (corridos tumbados)](https://newsroom.spotify.com/tag/trap), [Nina Protocol on ambient rap](https://ninaprotocol.com/articles/the-frenetic-frailty-of-ambient-rap), [Dazed on the UK underground](https://www.dazeddigital.com/music/article/70766/1/what-does-it-mean-to-be-underground-uk-ug-esdeekid-fake-mink)

Mastering and mixing:
- [Mastering The Mix: How loud should you master?](https://www.masteringthemix.com/pages/how-loud-should-you-master), [interview on drum & bass loudness](https://www.masteringthemix.com/blogs/learn/secrets-to-making-your-music-stand-out)
- [SampleFocus: 8 mastering mistakes](https://samplefocus.com/blog/8-mastering-mistakes-to-avoid-if-youre-doing-it-yourself.md), [Violet Recording: how to master hip hop](https://violetrecording.com/how-to-master-hip-hop/), [how to mix 808s](https://violetrecording.com/how-to-mix-808s/), [how to mix trap drums](https://violetrecording.com/how-to-mix-trap-drums/)
- [Dee Kei & Lu: How to mix hyperpop (podcast)](https://www.audible.co.uk/podcast/How-to-Mix-Hyperpop-Exaggerated-Mixing-for-Maximalist-Arrangements/B0FG83WHNT), [The Mix Review on digital clipping](https://themixreview.org/reviews/wow/), [Gearspace: 808 chains](https://gearspace.com/threads/808.1418769/latest), [Puremix: loud masters](https://www.puremix.com/blog/how-to-make-a-loud-master-without-destroying-your-mix)
- [Spotify for Artists: loudness normalization](https://support.spotify.com/us/artists/article/loudness-normalization/)
- [Native Instruments: phonk](https://www.native-instruments.com/blogs/blog/phonk-music), [pluggnB](https://www.native-instruments.com/blogs/blog/pluggnb-music), [Masterchannel: mastering the pluggnB sound](https://blog.masterchannel.ai/mastering-the-pluggnb-sound/), [mixing AI drill songs (808 slides vs vocal)](https://bchillmix.com/blogs/news/how-to-mix-ai-generated-drill-songs-so-the-vocal-stays-dark-and-clear)
- [melodigging: hexD workflow](https://www.melodigging.com/genre/hexd)
