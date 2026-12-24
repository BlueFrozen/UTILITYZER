// DSP verification: EBU Tech 3341 / 3342 loudness cases, true peak, crossover flatness,
// variable-slope filter response and stability, coach band analysis.
#include <juce_core/juce_core.h>
#include <juce_dsp/juce_dsp.h>

#include "dsp/LoudnessMeter.h"
#include "dsp/TruePeakMeter.h"
#include "dsp/BandSplitter.h"
#include "dsp/ButterworthFilter.h"
#include "dsp/BassCoachAnalyzer.h"
#include "dsp/StereoMeter.h"
#include "dsp/FormatPreview.h"
#include "dsp/BassImpactMeter.h"
#include "dsp/UtilityProcessor.h"
#include "dsp/KeyDetector.h"
#include "coach/ReferenceLinks.h"
#include "coach/ReferenceSession.h"
#include "coach/GenreTaxonomy.h"
#include "coach/References.h"
#include "gui/CrossoverAnimator.h"
#include "coach/BassHardness.h"
#include "coach/RoomTips.h"
#include "coach/ReferencePlayer.h"
#include "system/SystemSecurity.h"
#include "coach/AudioLimits.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <complex>

#include <cstdio>
#include <thread>
#include <atomic>
#include <cstdlib>
#include <cstring>
#include <vector>

/** A 0.25 s, 16 kHz, 16 kbit/s MP3 tone (ffmpeg / LAME, with its ID3 and Xing headers): the MP3 seed
    of the damaged-file tests (JUCE can read MP3 but not write it). */
static const unsigned char mp3Seed[] = {
    0x49, 0x44, 0x33, 0x04, 0x00, 0x00, 0x00, 0x00, 0x00, 0x23, 0x54, 0x53, 0x53, 0x45, 0x00, 0x00, 0x00, 0x0f, 0x00, 0x00, 0x03, 0x4c, 0x61, 0x76,
    0x66, 0x36, 0x30, 0x2e, 0x31, 0x36, 0x2e, 0x31, 0x30, 0x30, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xff, 0xf3, 0x58,
    0xc0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x49, 0x6e, 0x66, 0x6f, 0x00, 0x00, 0x00, 0x0f, 0x00, 0x00, 0x00, 0x09, 0x00, 0x00,
    0x03, 0x3c, 0x00, 0x4d, 0x4d, 0x4d, 0x4d, 0x4d, 0x4d, 0x4d, 0x4d, 0x4d, 0x4d, 0x4d, 0x64, 0x64, 0x64, 0x64, 0x64, 0x64, 0x64, 0x64, 0x64, 0x64,
    0x64, 0x7a, 0x7a, 0x7a, 0x7a, 0x7a, 0x7a, 0x7a, 0x7a, 0x7a, 0x7a, 0x7a, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0xa6,
    0xa6, 0xa6, 0xa6, 0xa6, 0xa6, 0xa6, 0xa6, 0xa6, 0xa6, 0xa6, 0xbd, 0xbd, 0xbd, 0xbd, 0xbd, 0xbd, 0xbd, 0xbd, 0xbd, 0xbd, 0xbd, 0xd3, 0xd3, 0xd3,
    0xd3, 0xd3, 0xd3, 0xd3, 0xd3, 0xd3, 0xd3, 0xd3, 0xe9, 0xe9, 0xe9, 0xe9, 0xe9, 0xe9, 0xe9, 0xe9, 0xe9, 0xe9, 0xe9, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x00, 0x00, 0x00, 0x00, 0x4c, 0x61, 0x76, 0x63, 0x36, 0x30, 0x2e, 0x33, 0x31, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x24, 0x02, 0x60, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03, 0x3c, 0x2e, 0x4a, 0x26, 0x5c, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xff, 0xf3, 0x28, 0xc4, 0x00, 0x0c, 0xd0, 0x5e, 0x90, 0x5f, 0x49, 0x18, 0x02, 0x05, 0x80,
    0x02, 0x48, 0x00, 0x9c, 0xe7, 0x39, 0xce, 0x73, 0x9c, 0x10, 0x20, 0x62, 0xc5, 0x60, 0x98, 0x26, 0x1b, 0x14, 0x0a, 0x09, 0x10, 0x30, 0x08, 0x1c,
    0x07, 0xc1, 0xf0, 0x7c, 0xfe, 0x50, 0xe7, 0xff, 0xff, 0xff, 0x94, 0xd4, 0x09, 0x9f, 0xc9, 0x82, 0x1a, 0x80, 0x67, 0xf4, 0x82, 0x1c, 0xbb, 0xfb,
    0xba, 0x55, 0x74, 0x98, 0x77, 0xff, 0xfa, 0x27, 0x32, 0xff, 0xf3, 0x28, 0xc4, 0x07, 0x0d, 0xe8, 0xb2, 0x80, 0x01, 0x9b, 0x78, 0x00, 0x1f, 0x82,
    0xfe, 0x32, 0x60, 0x43, 0xa6, 0xc0, 0x90, 0x16, 0x20, 0x36, 0x43, 0x90, 0xa8, 0x41, 0xc9, 0x85, 0x80, 0xf6, 0x1c, 0xa4, 0xe4, 0x24, 0xa9, 0x7d,
    0x00, 0xf0, 0xaa, 0xec, 0x4a, 0xe5, 0x74, 0x1f, 0xff, 0xff, 0xf7, 0xaf, 0x6d, 0x68, 0x5f, 0x05, 0x42, 0x40, 0xd7, 0xe2, 0x53, 0xa0, 0xd2, 0xff,
    0xff, 0xfb, 0x91, 0xa7, 0x0a, 0x6e, 0x40, 0x05, 0x00, 0xff, 0xf3, 0x28, 0xc4, 0x0a, 0x0e, 0x88, 0x72, 0x24, 0x01, 0xde, 0x10, 0x00, 0x03, 0x00,
    0xb0, 0x30, 0x30, 0x41, 0x00, 0x23, 0x04, 0x00, 0x6f, 0x30, 0xce, 0x22, 0xd3, 0x59, 0x21, 0xc0, 0x39, 0x1b, 0x25, 0x23, 0x19, 0x31, 0xaa, 0x31,
    0x0c, 0x0c, 0xb3, 0x0a, 0xa1, 0x4f, 0x0a, 0x84, 0x59, 0x81, 0xc0, 0x04, 0x97, 0xc5, 0xb1, 0x3a, 0xd4, 0xd3, 0x22, 0x8e, 0xff, 0xf4, 0x55, 0xff,
    0xff, 0xfd, 0x52, 0xbb, 0xcb, 0xb4, 0xbf, 0xa1, 0x50, 0xff, 0xf3, 0x28, 0xc4, 0x0a, 0x0b, 0xf8, 0x6e, 0x20, 0x00, 0xe7, 0xb6, 0x81, 0x20, 0x30,
    0x26, 0x60, 0x31, 0x71, 0x85, 0x8d, 0xe6, 0x59, 0xb7, 0x19, 0x35, 0x79, 0x41, 0xaa, 0x08, 0xf3, 0x18, 0x23, 0x02, 0xe9, 0x8e, 0x82, 0x1c, 0x35,
    0x99, 0x95, 0x9a, 0x82, 0x91, 0x91, 0x15, 0xa7, 0x45, 0x67, 0xaf, 0x52, 0xff, 0xff, 0xfc, 0xe3, 0x0e, 0x3b, 0x7a, 0xaa, 0x22, 0x00, 0x51, 0x81,
    0xc4, 0x26, 0x1c, 0x24, 0x19, 0x15, 0x3a, 0x6a, 0xce, 0xff, 0xf3, 0x28, 0xc4, 0x15, 0x10, 0xf0, 0x72, 0x18, 0x00, 0xe7, 0xf8, 0x80, 0xe1, 0x87,
    0x72, 0x97, 0x31, 0x8f, 0xe0, 0x14, 0x21, 0x81, 0xde, 0x06, 0x99, 0x9e, 0x4f, 0xa6, 0xc2, 0x94, 0x19, 0x0c, 0xa4, 0x63, 0x10, 0x08, 0x90, 0x01,
    0x93, 0xbf, 0x11, 0x79, 0x65, 0x21, 0xf7, 0xff, 0xe9, 0xff, 0xee, 0xe9, 0x5f, 0xff, 0xfd, 0xdf, 0xd5, 0xff, 0xff, 0xd7, 0xaa, 0xff, 0xff, 0xfb,
    0xb0, 0x63, 0x55, 0x64, 0x48, 0xe4, 0x44, 0x11, 0x1a, 0xff, 0xf3, 0x28, 0xc4, 0x0c, 0x0f, 0x10, 0x72, 0x18, 0x00, 0xe7, 0xb8, 0x80, 0x1b, 0x84,
    0x1c, 0x0c, 0xea, 0x03, 0x38, 0xc0, 0x68, 0xd8, 0x3c, 0x2e, 0x0f, 0x38, 0x81, 0x28, 0xc5, 0x14, 0x1b, 0xcc, 0xa6, 0x99, 0x30, 0xb7, 0x98, 0x2a,
    0x9e, 0x20, 0x0c, 0xa4, 0xf3, 0x45, 0x82, 0xa6, 0xea, 0x58, 0x35, 0xff, 0xd1, 0xfe, 0xef, 0xd3, 0xff, 0xff, 0xff, 0xff, 0xff, 0xfa, 0xea, 0xff,
    0xff, 0xfe, 0x4a, 0xdd, 0xb8, 0x79, 0x95, 0x16, 0xc0, 0xff, 0xf3, 0x28, 0xc4, 0x0a, 0x0d, 0xc0, 0x72, 0x30, 0x01, 0x5e, 0x08, 0x01, 0xc0, 0x20,
    0x03, 0x02, 0xa0, 0x72, 0x60, 0xc2, 0x11, 0xe6, 0x22, 0x23, 0xbe, 0x64, 0x3f, 0x06, 0x26, 0x91, 0x81, 0x18, 0x61, 0x3c, 0x0b, 0x06, 0x04, 0x80,
    0x98, 0x60, 0x40, 0x13, 0xc6, 0x01, 0xc0, 0x54, 0x60, 0x64, 0x02, 0x85, 0xac, 0x73, 0x1f, 0xf8, 0xdd, 0xb1, 0x8f, 0xc4, 0x80, 0x7f, 0xff, 0xd6,
    0x11, 0x74, 0x7c, 0x35, 0xf0, 0x5c, 0x50, 0xba, 0x81, 0xff, 0xf3, 0x28, 0xc4, 0x0e, 0x10, 0x40, 0xd6, 0x80, 0x29, 0x9b, 0x90, 0x00, 0x61, 0x13,
    0x88, 0x14, 0x11, 0x14, 0x1a, 0x01, 0xf9, 0x81, 0x16, 0x1b, 0xd8, 0x00, 0x0f, 0x91, 0xa2, 0xe1, 0x67, 0x45, 0x4d, 0x80, 0xb5, 0x06, 0xfe, 0x6f,
    0xfe, 0x32, 0xe3, 0x36, 0x6e, 0x4d, 0xff, 0xe4, 0x5c, 0xdc, 0xcc, 0xbe, 0x7f, 0xeb, 0x0f, 0x89, 0xdf, 0xfc, 0x3e, 0x5d, 0xff, 0xf0, 0xf9, 0x77,
    0x93, 0x09, 0xa5, 0xd8, 0x7f, 0x52, 0x59, 0x10, 0xa8, 0xff, 0xf3, 0x28, 0xc4, 0x08, 0x0d, 0x40, 0x76, 0x88, 0x59, 0xc9, 0x18, 0x01, 0x54, 0x2a,
    0x43, 0x84, 0x41, 0x60, 0x48, 0x34, 0xf1, 0x08, 0x22, 0x4d, 0xb1, 0x8c, 0x63, 0x14, 0x28, 0x40, 0x99, 0xf1, 0x41, 0x41, 0x9f, 0xf1, 0x41, 0x4e,
    0xfe, 0x82, 0x83, 0x1d, 0xf1, 0x41, 0x42, 0xbf, 0xc1, 0x41, 0x86, 0xff, 0x41, 0x42, 0xbf, 0xf1, 0x25, 0xff, 0xfd, 0x4c, 0x41, 0x4d, 0x45, 0x33,
    0x2e, 0x31, 0x30, 0x30, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa,
};

static int failures = 0, passes = 0;

static void check (bool ok, const char* name, double value, double expected, double tol)
{
    std::printf ("%s  %-58s got %10.4f  expected %10.4f (+/- %.3f)\n", ok ? "PASS" : "FAIL", name, value, expected, tol);
    ok ? ++passes : ++failures;
}

static void near (const char* name, double value, double expected, double tol)
{
    check (std::abs (value - expected) <= tol, name, value, expected, tol);
}

struct Segment { double dbfs, seconds; };

static std::unique_ptr<ml::LoudnessMeter> runSineSegments (const std::vector<Segment>& segs, double fs = 48000.0, double freq = 1000.0)
{
    auto meter = std::make_unique<ml::LoudnessMeter>();
    auto& m = *meter;
    m.prepare (fs);
    std::vector<float> l (4800), r (4800);
    double phase = 0.0;
    const double inc = 2.0 * ml::pi * freq / fs;

    for (auto& s : segs)
    {
        const double amp = std::pow (10.0, s.dbfs / 20.0);
        auto remaining = (int64_t) std::llround (s.seconds * fs);
        while (remaining > 0)
        {
            const int n = (int) std::min<int64_t> (remaining, (int64_t) l.size());
            for (int i = 0; i < n; ++i)
            {
                l[(size_t) i] = r[(size_t) i] = (float) (amp * std::sin (phase));
                phase += inc;
            }
            m.process (l.data(), r.data(), n);
            remaining -= n;
        }
    }
    return meter;
}

/** "--dump-genres <file>": writes the genre library as TSV (used to generate GENRES.md). */
static int dumpGenres (const juce::File& out)
{
    juce::StringArray rows;
    rows.add ("family\tgroup\tstyle\tname\tarchetype\tloud\tsub\tcrest\tmixLo\tmixHi\tb2mLo\tb2mHi\tsubLo\tsubHi\tnote\trefs\ttip");
    auto n = [] (double v) { return juce::String (v, 1); };
    for (auto& e : coach::GenreLibrary::get().entries())
    {
        const auto& p = e.profile;
        rows.add (juce::StringArray { e.family, e.group, e.style, e.name, e.archetype, n (e.loud), n (e.sub), n (e.crest),
                                      n (p.bass.mixLufs.lo), n (p.bass.mixLufs.hi), n (p.bass.bassToMix.lo), n (p.bass.bassToMix.hi),
                                      n (p.sub.lo), n (p.sub.hi), e.note, e.refs, p.tip }.joinIntoString ("\t"));
    }
    juce::StringArray arche;
    arche.add ("id\tsubLo\tsubHi\tlowLo\tlowHi\tmixLo\tmixHi\tb2mLo\tb2mHi\tpvmLo\tpvmHi\tcrestLo\tcrestHi\ttip");
    for (auto& id : coach::archetypeIds())
        if (auto* p = coach::archetypeProfile (id))
            arche.add (juce::StringArray { id, n (p->sub.lo), n (p->sub.hi), n (p->lowBass.lo), n (p->lowBass.hi),
                                           n (p->bass.mixLufs.lo), n (p->bass.mixLufs.hi), n (p->bass.bassToMix.lo), n (p->bass.bassToMix.hi),
                                           n (p->bass.peakVsMix.lo), n (p->bass.peakVsMix.hi), n (p->bass.crest.lo), n (p->bass.crest.hi),
                                           p->tip }.joinIntoString ("\t"));
    // dither algorithms: noise relative to flat TPDF where the ear is most sensitive, and in total
    juce::StringArray dith;
    dith.add ("shape\tfs\tmid1to6k\tbelow1k\tabove10k\ttotal");
    for (double fs : { 44100.0, 48000.0, 96000.0 })
    {
        ml::BitDepthPreview bp;
        bp.prepare (fs);
        for (int sh = 0; sh < ml::BitDepthPreview::numShapes; ++sh)
            dith.add (juce::StringArray { ml::BitDepthPreview::shapeName (sh), n (fs),
                                          n (bp.bandErrorDb (sh, 1000.0, 6000.0, true)), n (bp.bandErrorDb (sh, 20.0, 1000.0, true)),
                                          n (bp.bandErrorDb (sh, 10000.0, 0.5 * fs, true)), n (bp.bandErrorDb (sh, 0.0, 0.5 * fs, true)) }
                          .joinIntoString ("\t"));
    }
    out.getSiblingFile (out.getFileNameWithoutExtension() + "_dither.tsv").replaceWithText (dith.joinIntoString ("\n") + "\n");

    return out.replaceWithText (rows.joinIntoString ("\n") + "\n")
                   && out.getSiblingFile (out.getFileNameWithoutExtension() + "_archetypes.tsv").replaceWithText (arche.joinIntoString ("\n") + "\n")
               ? 0 : 1;
}

#include "PitchTests.h"

int main (int argc, char** argv)
{
    if (argc == 3 && juce::String (argv[1]) == "--dump-genres")
        return dumpGenres (juce::File (juce::String (argv[2])));

    // ---------- K-weighting coefficients vs BS.1770-4 table @ 48 kHz ----------
    {
        ml::LoudnessMeter m;
        m.prepare (48000.0);
        const auto& p = m.getPreFilter();
        const auto& r = m.getRlbFilter();
        near ("K pre b0 @48k", p.b0, 1.53512485958697, 1e-9);
        near ("K pre b1 @48k", p.b1, -2.69169618940638, 1e-9);
        near ("K pre b2 @48k", p.b2, 1.19839281085285, 1e-9);
        near ("K pre a1 @48k", p.a1, -1.69065929318241, 1e-9);
        near ("K pre a2 @48k", p.a2, 0.73248077421585, 1e-9);
        near ("K rlb a1 @48k", r.a1, -1.99004745483398, 1e-9);
        near ("K rlb a2 @48k", r.a2, 0.99007225036621, 1e-9);
    }

    // ---------- EBU Tech 3341 ----------
    {
        auto m = runSineSegments ({ { -23.0, 20.0 } });
        near ("3341 #1  -23 dBFS sine: momentary", m->getMomentary(), -23.0, 0.1);
        near ("3341 #1  -23 dBFS sine: short-term", m->getShortTerm(), -23.0, 0.1);
        near ("3341 #1  -23 dBFS sine: integrated", m->getIntegrated(), -23.0, 0.1);
    }
    {
        auto m = runSineSegments ({ { -33.0, 20.0 } });
        near ("3341 #2  -33 dBFS sine: integrated", m->getIntegrated(), -33.0, 0.1);
    }
    {
        auto m = runSineSegments ({ { -36.0, 10.0 }, { -23.0, 60.0 }, { -36.0, 10.0 } });
        near ("3341 #3  -36/-23/-36: integrated", m->getIntegrated(), -23.0, 0.1);
    }
    {
        auto m = runSineSegments ({ { -72.0, 10.0 }, { -36.0, 10.0 }, { -23.0, 60.0 }, { -36.0, 10.0 }, { -72.0, 10.0 } });
        near ("3341 #4  -72/-36/-23/-36/-72: integrated", m->getIntegrated(), -23.0, 0.1);
    }
    {
        auto m = runSineSegments ({ { -26.0, 20.0 }, { -20.0, 20.1 }, { -26.0, 20.0 } });
        near ("3341 #5  -26/-20/-26: integrated", m->getIntegrated(), -23.0, 0.1);
    }
    for (double fs : { 44100.0, 96000.0, 192000.0 })
    {
        auto m = runSineSegments ({ { -23.0, 10.0 } }, fs);
        char name[96];
        std::snprintf (name, sizeof (name), "-23 dBFS sine @ %.0f Hz: integrated", fs);
        near (name, m->getIntegrated(), -23.0, 0.1);
    }

    // ---------- EBU Tech 3342 (LRA) ----------
    {
        auto m = runSineSegments ({ { -20.0, 20.0 }, { -30.0, 20.0 } });
        near ("3342 #1  -20/-30: LRA", m->getLoudnessRange(), 10.0, 1.0);
    }
    {
        auto m = runSineSegments ({ { -20.0, 20.0 }, { -15.0, 20.0 } });
        near ("3342 #2  -20/-15: LRA", m->getLoudnessRange(), 5.0, 1.0);
    }
    {
        auto m = runSineSegments ({ { -40.0, 20.0 }, { -20.0, 20.0 } });
        near ("3342 #3  -40/-20: LRA", m->getLoudnessRange(), 20.0, 1.0);
    }
    {
        auto m = runSineSegments ({ { -50.0, 20.0 }, { -35.0, 20.0 }, { -20.0, 20.0 }, { -35.0, 20.0 }, { -50.0, 20.0 } });
        near ("3342 #4  -50/-35/-20/-35/-50: LRA", m->getLoudnessRange(), 15.0, 1.0);
    }

    // ---------- True peak ----------
    {
        const double fs = 48000.0;
        for (double phaseDeg : { 45.0, 22.5 })
        {
            ml::TruePeakMeter tp;
            std::vector<float> x (48000);
            const double ph = phaseDeg * ml::pi / 180.0;
            double samplePeak = 0.0;
            for (size_t i = 0; i < x.size(); ++i)
            {
                x[i] = (float) std::sin (2.0 * ml::pi * (fs / 4.0) * (double) i / fs + ph);
                samplePeak = std::max (samplePeak, (double) std::abs (x[i]));
            }
            tp.process (0, x.data(), 1000);   // settle the interpolator
            tp.resetMax();
            tp.process (0, x.data() + 1000, (int) x.size() - 1000);
            char name[96];
            std::snprintf (name, sizeof (name), "TP 0 dBFS sine @ fs/4, phase %.1f deg (sample pk %.2f dB)", phaseDeg, ml::gainToDb (samplePeak));
            near (name, tp.getMaxDb(), 0.0, 0.05);
        }
        {
            ml::TruePeakMeter tp;
            std::vector<float> x (48000);
            for (size_t i = 0; i < x.size(); ++i)
                x[i] = (float) (0.5 * std::sin (2.0 * ml::pi * 997.0 * (double) i / fs));
            tp.process (0, x.data(), (int) x.size());
            near ("TP -6.02 dBFS sine @ 997 Hz", tp.getMaxDb(), -6.02, 0.05);
        }
    }

    // ---------- Band splitter: phase-compensated sum must be flat ----------
    {
        const double fs = 48000.0;
        double worst = 0.0;
        for (double f : { 25.0, 59.0, 61.0, 120.0, 199.0, 450.0, 800.0, 1500.0, 3000.0, 6000.0, 9000.0, 15000.0 })
        {
            ml::BandSplitter bs;
            bs.prepare (fs, 512);
            const float xo[5] = { 60.0f, 200.0f, 800.0f, 3000.0f, 9000.0f };
            bs.setLayout (6, xo);

            std::vector<float> in (512);
            double sumSq = 0.0, inSq = 0.0;
            int64_t idx = 0;
            for (int blk = 0; blk < 300; ++blk)
            {
                for (int i = 0; i < 512; ++i, ++idx)
                    in[(size_t) i] = (float) std::sin (2.0 * ml::pi * f * (double) idx / fs);
                bs.process (in.data(), in.data(), 512);
                if (blk < 100) continue; // settle
                for (int i = 0; i < 512; ++i)
                {
                    double s = 0.0;
                    for (int b = 0; b < 6; ++b) s += bs.getBandL (b)[i];
                    sumSq += s * s;
                    inSq += (double) in[(size_t) i] * in[(size_t) i];
                }
            }
            worst = std::max (worst, std::abs (ml::powerToDb (sumSq / inSq)));
        }
        near ("6-band LR4 sum, worst deviation (dB)", worst, 0.0, 0.05);
    }

    // ---------- Butterworth slopes ----------
    {
        const double fs = 48000.0;
        for (int idx = 0; idx < ml::BassSlope::numChoices; ++idx)
        {
            ml::ButterworthLowpass<2> f;
            f.setup (fs, 100.0, ml::BassSlope::toOrder (idx));
            const double atFc = ml::gainToDb (f.magnitudeAt (100.0));
            const double atOct = ml::gainToDb (f.magnitudeAt (200.0));
            const int order = ml::BassSlope::toOrder (idx);
            const double expectedOct = -10.0 * std::log10 (1.0 + std::pow (2.0, 2.0 * order));
            char name[96];
            std::snprintf (name, sizeof (name), "%-10s @ cutoff (dB)", ml::BassSlope::name (idx));
            near (name, atFc, -3.0103, 0.02);
            std::snprintf (name, sizeof (name), "%-10s one octave above cutoff (dB)", ml::BassSlope::name (idx));
            near (name, std::max (atOct, -200.0), std::max (expectedOct, -200.0), 0.5 + 0.01 * std::abs (expectedOct));
        }

        // Stability: brickwall at 20 Hz, 192 kHz: impulse response must decay
        ml::ButterworthLowpass<2> f;
        f.setup (192000.0, 20.0, 32);
        double headEnergy = 0.0, tailEnergy = 0.0;
        bool finite = true;
        for (int i = 0; i < 192000 * 4; ++i)
        {
            const double y = f.processSample (0, i == 0 ? 1.0 : 0.0);
            finite = finite && std::isfinite (y);
            if (i < 192000) headEnergy += y * y;
            if (i > 192000 * 3) tailEnergy += y * y;
        }
        const double ratioDb = ml::powerToDb (tailEnergy) - ml::powerToDb (headEnergy);
        check (finite && ratioDb < -120.0, "Brickwall 20 Hz @ 192 kHz: impulse tail vs head (dB) < -120", ratioDb, -120.0, 0.0);
    }

    // ---------- Coach analyzer ----------
    {
        const double fs = 48000.0;
        ml::BassCoachAnalyzer c;
        c.prepare (fs, 480);
        std::vector<float> l (480), r (480);
        int64_t idx = 0;
        juce::Random rng (1);
        for (int blk = 0; blk < 1000; ++blk) // 10 s
        {
            for (int i = 0; i < 480; ++i, ++idx)
            {
                const float sub = (float) (0.5 * std::sin (2.0 * ml::pi * 45.0 * (double) idx / fs));
                const float hiss = 0.01f * (rng.nextFloat() * 2.0f - 1.0f);
                l[(size_t) i] = sub + hiss;
                r[(size_t) i] = sub - hiss; // hiss is pure side
            }
            c.process (l.data(), r.data(), 480, -10.0f, -10.0f);
        }
        const auto s = c.getSnapshot();
        const double subDb = ml::powerToDb (s.longMid[ml::CoachBands::sub]);
        const double expected = ml::powerToDb (0.125); // 0.5 amplitude sine
        near ("Coach: 45 Hz sine lands in sub band (dB)", subDb, expected, 0.8);
        double total = 0.0;
        for (auto e : s.longMid) total += e;
        near ("Coach: bands partition total mid power (dB)", ml::powerToDb (total), expected, 0.05);
        const double lowSideDb = ml::powerToDb (s.longSide[ml::CoachBands::sub] + s.longSide[ml::CoachBands::lowBass])
                               - ml::powerToDb (s.longMid[ml::CoachBands::sub] + s.longMid[ml::CoachBands::lowBass]);
        check (lowSideDb < -45.0, "Coach: low-end side/mid for mono bass (dB) < -45", lowSideDb, -45.0, 0.0);
        near ("Coach: crest of pure sine low band (dB)", s.longCrestDb, 3.01, 0.3);
        near ("Coach: analysed seconds", s.analysedSeconds, 10.0, 0.11);
    }

    // ---------- Stereo meter ----------
    {
        ml::StereoMeter sm;
        sm.prepare (48000.0);
        std::vector<float> l (48000), r (48000);
        for (size_t i = 0; i < l.size(); ++i)
        {
            l[i] = (float) std::sin (2.0 * ml::pi * 440.0 * (double) i / 48000.0);
            r[i] = -l[i];
        }
        sm.process (l.data(), r.data(), (int) l.size());
        near ("Correlation, polarity-inverted channels", sm.getCorrelation(), -1.0, 0.001);
        for (size_t i = 0; i < l.size(); ++i) r[i] = l[i];
        sm.reset();
        sm.process (l.data(), r.data(), (int) l.size());
        near ("Correlation, identical channels", sm.getCorrelation(), 1.0, 0.001);
    }

    // ---------- Sample-rate preview ----------
    {
        auto toneThrough = [] (double host, double targetHz, int mode, double freq, double seconds = 1.0)
        {
            auto src = std::make_unique<ml::SampleRatePreview>();
            src->prepare (host);
            src->configure (targetHz, mode);
            const int total = (int) (host * seconds), blk = 512;
            std::vector<float> l ((size_t) blk), r ((size_t) blk);
            double inSq = 0.0, outSq = 0.0;
            bool finite = true;
            for (int start = 0; start < total; start += blk)
            {
                for (int i = 0; i < blk; ++i)
                    l[(size_t) i] = r[(size_t) i] = (float) (0.5 * std::sin (2.0 * ml::pi * freq * (start + i) / host));
                std::vector<float> in (l);
                src->process (l.data(), r.data(), blk);
                if (start < total / 2) continue; // settle filters
                for (int i = 0; i < blk; ++i)
                {
                    inSq += (double) in[(size_t) i] * in[(size_t) i];
                    outSq += (double) l[(size_t) i] * l[(size_t) i];
                    finite = finite && std::isfinite (l[(size_t) i]);
                }
            }
            return finite ? ml::powerToDb (outSq) - ml::powerToDb (inSq) : 999.0;
        };
        // a zero-order hold (the low-rate path) droops like sin(x)/x
        auto zohDb = [] (double f, double target)
        {
            const double x = ml::pi * f / target;
            return x < 1.0e-9 ? 0.0 : 20.0 * std::log10 (std::abs (std::sin (x) / x));
        };

        // the elliptic prototype behind every rate
        {
            const auto& e = ml::SampleRatePreview::prototype();
            std::printf ("      elliptic prototype: order %d, %d sections, stopband from %.4f x passband edge\n",
                         e.getOrder(), e.getNumSections(), e.getSelectivity());
            double worstPass = 0.0, worstStop = -999.0;
            bool stable = true;
            for (double target : { 44100.0, 37123.0, 8000.0, 1000.0, 100.0, 1.0 })
            {
                ml::BiquadCoeffs c[ml::EllipticLowpass::maxSections];
                const int n = e.digital (0.4535 * target, 48000.0, c, ml::EllipticLowpass::maxSections);
                auto mag = [&] (double f) { double m = 1.0; for (int i = 0; i < n; ++i) m *= c[i].magnitudeAt (48000.0, f); return ml::gainToDb (m); };
                for (int i = 0; i <= 200; ++i)
                    worstPass = std::max (worstPass, std::abs (mag (0.4535 * target * i / 200.0)));
                for (int i = 0; i <= 400; ++i)
                {
                    const double f = 0.5 * target + (24000.0 - 0.5 * target) * i / 400.0;
                    if (f < 24000.0) worstStop = std::max (worstStop, mag (f));
                }
                for (int i = 0; i < n; ++i)
                    stable = stable && std::abs (c[i].a2) < 1.0 && std::abs (c[i].a1) < 1.0 + c[i].a2;
            }
            near ("SRC filter: passband ripple at 44.1k..1 Hz targets (dB)", worstPass, 0.0, 0.0101);
            check (worstStop < -99.9, "SRC filter: stopband from target/2 (dB) < -99.9", worstStop, -99.9, 0.0);
            check (stable, "SRC filter: stable at every target down to 1 Hz", stable ? 1 : 0, 1, 0);
        }

        near ("SRC clean 48k->44.1k->48k, 1 kHz level (dB)", toneThrough (48000, 44100, 0, 1000.0), 0.0, 0.02);
        near ("SRC clean 48k->44.1k->48k, 15 kHz level (dB)", toneThrough (48000, 44100, 0, 15000.0), 0.0, 0.02);
        near ("SRC clean 48k->44.1k->48k, 19.5 kHz level (dB)", toneThrough (48000, 44100, 0, 19500.0), 0.0, 0.05);
        check (toneThrough (48000, 44100, 0, 23000.0) < -95.0, "SRC clean 48k->44.1k, 23 kHz removed (dB) < -95",
               toneThrough (48000, 44100, 0, 23000.0), -95.0, 0.0);
        check (toneThrough (96000, 48000, 0, 30000.0) < -95.0, "SRC clean 96k->48k, 30 kHz removed (dB) < -95",
               toneThrough (96000, 48000, 0, 30000.0), -95.0, 0.0);
        near ("SRC target >= session rate is bit-transparent", toneThrough (44100, 48000, 0, 1000.0), 0.0, 1e-9);

        // free rates: standard ones and odd values, every session rate; the level must hold
        // (the low-rate path's zero-order hold droops as designed) and nothing may blow up
        double worst = 0.0;
        for (double host : { 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0 })
        {
            std::vector<double> targets (std::begin (ml::PreviewRates::standardHz), std::end (ml::PreviewRates::standardHz));
            for (double t : { 37123.0, 22222.2, 12345.0, 3001.0 })
                targets.push_back (t);
            for (double t : targets)
            {
                const double probe = std::min (1000.0, 0.2 * t);
                const auto path = ml::SampleRatePreview::pathFor (t, 0, host);
                const double expected = path == ml::SampleRatePreview::lowRatePath ? zohDb (probe, t) : 0.0;
                worst = std::max (worst, std::abs (toneThrough (host, t, 0, probe, 0.5) - expected));
            }
        }
        near ("SRC clean, free rates x session rates, worst level error (dB)", worst, 0.0, 0.05);

        // low rates: 1 kHz keeps 100 Hz (minus the hold's droop) and removes 700 Hz
        near ("SRC clean 48k->1 kHz, 100 Hz level = hold droop (dB)", toneThrough (48000, 1000.0, 0, 100.0, 2.0), zohDb (100.0, 1000.0), 0.05);
        check (toneThrough (48000, 1000.0, 0, 700.0, 2.0) < -90.0, "SRC clean 48k->1 kHz, 700 Hz removed (dB) < -90",
               toneThrough (48000, 1000.0, 0, 700.0, 2.0), -90.0, 0.0);
        {
            const double db = toneThrough (48000, 1.0, 0, 1000.0, 4.0);
            check (db < -100.0, "SRC clean at 1 Hz: a 1 kHz tone leaves nothing (dB) < -100, no blow-up", db, -100.0, 0.0);
        }

        // raw at 1 Hz: one new value per second, held
        {
            ml::SampleRatePreview src;
            src.prepare (48000.0);
            src.configure (1.0, ml::SampleRatePreview::raw);
            std::vector<float> l (48000 * 3);
            for (size_t i = 0; i < l.size(); ++i)
                l[i] = (float) (0.5 * std::sin (2.0 * ml::pi * 0.37 * (double) i / 48000.0 + 0.3));
            src.process (l.data(), nullptr, (int) l.size());
            int changes = 0;
            for (size_t i = 1; i < l.size(); ++i)
                changes += l[i] != l[i - 1] ? 1 : 0;
            near ("SRC raw at 1 Hz: the output changes once per second", changes, 2.0, 0.0);
        }

        // Raw mode must alias: 15 kHz at 48k through a 22.05 kHz sample-and-hold
        {
            ml::SampleRatePreview src;
            src.prepare (48000.0);
            src.configure (22050.0, ml::SampleRatePreview::raw);
            std::vector<float> l (48000);
            for (size_t i = 0; i < l.size(); ++i)
                l[i] = (float) (0.5 * std::sin (2.0 * ml::pi * 15000.0 * (double) i / 48000.0));
            src.process (l.data(), nullptr, (int) l.size());
            // Goertzel at the alias frequency 22050 - 15000 = 7050 Hz
            const double w = 2.0 * ml::pi * 7050.0 / 48000.0;
            double s1 = 0.0, s2 = 0.0;
            for (float x : l) { const double s0 = x + 2.0 * std::cos (w) * s1 - s2; s2 = s1; s1 = s0; }
            const double mag = std::sqrt (s1 * s1 + s2 * s2 - 2.0 * std::cos (w) * s1 * s2) * 2.0 / (double) l.size();
            check (ml::gainToDb (mag) > -20.0, "SRC raw 48k->22.05k: 15 kHz aliases to 7.05 kHz (dBFS) > -20",
                   ml::gainToDb (mag), -20.0, 0.0);
        }

        // the slider moving while it plays: retune without a reset, level right after settling
        {
            ml::SampleRatePreview src;
            src.prepare (48000.0);
            src.configure (44100.0, 0);
            const int blk = 480;
            std::vector<float> l ((size_t) blk);
            double inSq = 0.0, outSq = 0.0;
            bool finite = true;
            int64_t n = 0;
            for (int b = 0; b < 400; ++b)
            {
                const double target = b < 200 ? 44100.0 - 100.0 * b : 24100.0; // glide 44.1 -> 24.1 kHz over 2 s
                if (src.canRetune (target, 0))
                    src.retune (target);
                std::vector<float> in ((size_t) blk);
                for (int i = 0; i < blk; ++i)
                    in[(size_t) i] = l[(size_t) i] = (float) (0.5 * std::sin (2.0 * ml::pi * 1000.0 * (double) (n + i) / 48000.0));
                src.process (l.data(), nullptr, blk);
                n += blk;
                for (int i = 0; i < blk; ++i)
                    finite = finite && std::isfinite (l[(size_t) i]) && std::abs (l[(size_t) i]) < 1.0f;
                if (b >= 300)
                    for (int i = 0; i < blk; ++i)
                    {
                        inSq += (double) in[(size_t) i] * in[(size_t) i];
                        outSq += (double) l[(size_t) i] * l[(size_t) i];
                    }
            }
            check (finite, "SRC: a gliding rate stays finite and bounded", finite ? 1 : 0, 1, 0);
            near ("SRC: after gliding 44.1 -> 24.1 kHz, 1 kHz level (dB)", ml::powerToDb (outSq) - ml::powerToDb (inSq), 0.0, 0.05);
        }
        {
            ml::SampleRatePreview src;
            src.prepare (48000.0);
            src.configure (44100.0, 0);
            near ("SRC clean delay, constant on the sinc path (samples)", src.getDelaySamples(), ml::SampleRatePreview::sincDelay, 0.0);
            std::printf ("      (elliptic anti-alias filter: %d sections)\n", src.getFilterSections());
        }
    }

    // ---------- Bit-depth preview ----------
    {
        // free word length: 1 bit = -1, 0, +1; fractional lengths have the step in between
        {
            ml::BitDepthPreview q;
            q.setBits (1.0);
            q.setDither (false);
            std::vector<float> x (4800);
            for (size_t i = 0; i < x.size(); ++i)
                x[i] = (float) (0.8 * std::sin (2.0 * ml::pi * 100.0 * (double) i / 48000.0));
            q.process (x.data(), (int) x.size(), 0);
            bool levels = true;
            for (float v : x)
                levels = levels && (v == -1.0f || v == 0.0f || v == 1.0f);
            check (levels, "1-bit: every sample is -1, 0 or +1", levels ? 1 : 0, 1, 0);

            ml::BitDepthPreview f;
            f.setBits (12.5);
            f.setDither (true);
            std::vector<float> s (96000, 0.0f);
            f.process (s.data(), (int) s.size(), 0);
            double sq = 0.0;
            for (float v : s) sq += (double) v * v;
            near ("12.5-bit TPDF dither noise floor on silence (dBFS rms)", ml::powerToDb (sq / (double) s.size()),
                  ml::BitDepthPreview::noiseFloorDb (12.5, true) - 3.0103, 0.25);
        }

        for (int bits : { 8, 16, 24 })
        {
            ml::BitDepthPreview q;
            q.setBits (bits);
            q.setDither (true);
            std::vector<float> x (96000, 0.0f);
            q.process (x.data(), (int) x.size(), 0);
            double sq = 0.0;
            for (float v : x) sq += (double) v * v;
            const double rmsDb = ml::powerToDb (sq / (double) x.size());
            const double expected = ml::BitDepthPreview::noiseFloorDb (bits, true) - 3.0103; // re 1.0 instead of FS sine
            char name[96];
            std::snprintf (name, sizeof (name), "%d-bit TPDF dither noise floor on silence (dBFS rms)", bits);
            near (name, rmsDb, expected, 0.25);
        }
        {
            ml::BitDepthPreview q;
            q.setBits (8);
            q.setDither (false);
            std::vector<float> x (48000), ref (48000);
            for (size_t i = 0; i < x.size(); ++i)
                ref[i] = x[i] = (float) (0.5 * std::sin (2.0 * ml::pi * 997.0 * (double) i / 48000.0));
            q.process (x.data(), (int) x.size(), 0);
            double err = 0.0;
            for (size_t i = 0; i < x.size(); ++i) err += (double) (x[i] - ref[i]) * (x[i] - ref[i]);
            near ("8-bit undithered quantisation error (dBFS rms)", ml::powerToDb (err / (double) x.size()),
                  ml::powerToDb (std::pow (1.0 / 128.0, 2.0) / 12.0), 1.0);
        }
        {
            ml::BitDepthPreview q;
            q.setBits (16);
            q.setDither (false);
            float x[2] = { 1.2f, -1.3f };
            const bool clipped = q.process (x, 2, 0);
            check (clipped && x[0] < 1.0f && x[1] >= -1.0f, "16-bit preview clips at full scale like an integer file", x[0], 32767.0 / 32768.0, 0.0);
        }
    }

    // ---------- Bass impact meter ----------
    {
        struct Tone { double hz, dbfs; };
        auto runImpact = [] (std::vector<Tone> tones, double silenceFirst, double seconds, bool mono,
                             ml::LoudnessMeter* lm = nullptr)
        {
            auto meter = std::make_unique<ml::BassImpactMeter>();
            meter->prepare (48000.0);
            if (lm != nullptr) lm->prepare (48000.0);
            std::vector<float> l (480), r (480);
            int64_t idx = 0;
            const int total = (int) ((silenceFirst + seconds) * 100.0);
            for (int blk = 0; blk < total; ++blk)
            {
                for (int i = 0; i < 480; ++i, ++idx)
                {
                    double v = 0.0;
                    if (idx >= (int64_t) (silenceFirst * 48000.0))
                        for (auto& t : tones)
                            v += std::pow (10.0, t.dbfs / 20.0) * std::sin (2.0 * ml::pi * t.hz * (double) idx / 48000.0);
                    l[(size_t) i] = r[(size_t) i] = (float) v;
                }
                meter->process (l.data(), mono ? nullptr : r.data(), 480);
                if (lm != nullptr) lm->process (l.data(), mono ? nullptr : r.data(), 480);
            }
            return meter->getSnapshot();
        };

        ml::LoudnessMeter lm;
        auto s = runImpact ({ { 60.0, -20.0 } }, 0.0, 10.0, false, &lm);
        near ("Bass impact: 60 Hz sine, bass vs mix (LU)", s.integrated.bassToMixLu(), -0.02, 0.1);
        near ("Bass impact: 60 Hz sine, mix LUFS matches loudness meter", s.integrated.mixLufs, lm.getIntegrated(), 0.06);
        near ("Bass impact: 60 Hz sine, bass peak vs mix peak (dB)", s.integrated.peakVsMixDb(), 0.0, 0.1);
        near ("Bass impact: 60 Hz sine, bass crest (dB)", s.integrated.bassCrestDb, 3.01, 0.15);
        near ("Bass impact: 60 Hz sine, mix RMS (dBFS)", s.integrated.mixRmsDb, -23.01, 0.05);

        auto hi = runImpact ({ { 1000.0, -20.0 } }, 0.0, 10.0, false);
        check (hi.integrated.bassToMixLu() < -60.0, "Bass impact: 1 kHz sine has no bass (LU) < -60", hi.integrated.bassToMixLu(), -60.0, 0.0);
        near ("Bass impact: 1 kHz sine, impact (LU)", hi.integrated.impactLu(), 0.0, 0.01);

        auto both = runImpact ({ { 60.0, -20.0 }, { 1000.0, -20.0 } }, 0.0, 10.0, false);
        const double measuredDrop = both.integrated.mixLufs - hi.integrated.mixLufs; // remove the bass = 1 kHz only
        near ("Bass impact: 'impact' equals loudness lost without the bass (LU)", both.integrated.impactLu(), measuredDrop, 0.1);

        auto gated = runImpact ({ { 60.0, -20.0 } }, 10.0, 10.0, false);
        near ("Bass impact: silence is gated out (seconds counted)", gated.integrated.seconds, 10.0, 0.5);
        near ("Bass impact: bass-vs-mix unaffected by leading silence (LU)", gated.integrated.bassToMixLu(), s.integrated.bassToMixLu(), 0.01);

        auto mono = runImpact ({ { 60.0, -20.0 } }, 0.0, 5.0, true);
        near ("Bass impact: mono input RMS (dBFS)", mono.integrated.mixRmsDb, -23.01, 0.05);
        near ("Bass impact: live window covers 3 s", s.live.seconds, 3.0, 0.01);
    }

    // ---------- Utility: Hilbert pair, rotation, width, polarity, gain ----------
    {
        auto corrOf = [] (const std::vector<double>& a, const std::vector<double>& b, size_t from)
        {
            double ab = 0, aa = 0, bb = 0;
            for (size_t i = from; i < a.size(); ++i) { ab += a[i] * b[i]; aa += a[i] * a[i]; bb += b[i] * b[i]; }
            return ab / std::sqrt (aa * bb);
        };

        double worstDeg = 0.0;
        for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
            for (double f : { 20.0, 25.0, 40.0, 100.0, 1000.0, 5000.0, 12000.0, 18000.0, 20000.0 })
            {
                ml::HilbertPair h;
                h.prepare (fs);
                const size_t n = (size_t) (fs * 3.0);
                std::vector<double> re (n), im (n);
                for (size_t i = 0; i < n; ++i)
                    h.process (0, std::sin (2.0 * ml::pi * f * (double) i / fs), re[i], im[i]);
                const double c = corrOf (re, im, n / 2);
                worstDeg = std::max (worstDeg, std::abs (std::acos (juce::jlimit (-1.0, 1.0, c)) * 180.0 / ml::pi - 90.0));
            }
        near ("Hilbert pair: worst deviation from 90 deg, 20 Hz-20 kHz, 44.1-192 kHz", worstDeg, 0.0, 0.5);

        auto runChain = [] (ml::UtilityChain::Settings st, double f, double seconds, std::vector<double>& inL,
                            std::vector<double>& outL, std::vector<double>& outR, double rightScale = 1.0)
        {
            const double fs = 48000.0;
            auto chain = std::make_unique<ml::UtilityChain>();
            chain->prepare (fs, 512);
            const int total = (int) (fs * seconds);
            std::vector<float> l (512), r (512);
            inL.clear(); outL.clear(); outR.clear();
            for (int start = 0; start < total; start += 512)
            {
                for (int i = 0; i < 512; ++i)
                {
                    const double x = 0.5 * std::sin (2.0 * ml::pi * f * (start + i) / fs);
                    l[(size_t) i] = (float) x;
                    r[(size_t) i] = (float) (x * rightScale);
                    inL.push_back ((double) l[(size_t) i]);
                }
                chain->process (l.data(), r.data(), 512, st);
                for (int i = 0; i < 512; ++i) { outL.push_back (l[(size_t) i]); outR.push_back (r[(size_t) i]); }
            }
        };

        std::vector<double> in, oL, oR;
        auto rmsDb = [] (const std::vector<double>& v, size_t from)
        {
            double s = 0; for (size_t i = from; i < v.size(); ++i) s += v[i] * v[i];
            return ml::powerToDb (s / (double) (v.size() - from));
        };

        // neutral settings are bit-transparent
        {
            ml::UtilityChain::Settings st;
            runChain (st, 997.0, 1.0, in, oL, oR, 0.7);
            bool exact = true;
            for (size_t i = 0; i < in.size(); ++i) exact = exact && (float) oL[i] == (float) in[i];
            check (exact, "Utility: neutral settings are bit-transparent", exact ? 1 : 0, 1, 0);
        }
        // rotation accuracy and level at several frequencies (both channels rotate; compare with the 0-deg all-pass)
        double worstRot = 0.0, worstLevel = 0.0;
        for (double f : { 30.0, 200.0, 1000.0, 8000.0, 16000.0 })
            for (float deg : { 45.0f, 90.0f, 180.0f, 270.0f })
            {
                ml::UtilityChain::Settings st;
                st.rotateDeg = deg;
                runChain (st, f, 2.0, in, oL, oR);
                // reference: same chain at an imperceptible rotation to get the shared all-pass phase
                ml::UtilityChain::Settings ref;
                ref.rotateDeg = 0.1f;
                std::vector<double> in2, rL, rR;
                runChain (ref, f, 2.0, in2, rL, rR);
                const size_t from = oL.size() / 2;
                const double measured = std::acos (juce::jlimit (-1.0, 1.0, corrOf (oL, rL, from))) * 180.0 / ml::pi;
                const double expected = std::abs (std::remainder ((double) deg - 0.1, 360.0));
                worstRot = std::max (worstRot, std::abs (measured - expected));
                worstLevel = std::max (worstLevel, std::abs (rmsDb (oL, from) - rmsDb (in, from)));
            }
        near ("Utility: phase rotation accuracy (deg), 30 Hz-16 kHz", worstRot, 0.0, 0.6);
        near ("Utility: phase rotation keeps the level (dB)", worstLevel, 0.0, 0.05); // 0.35 deg quadrature error -> <= 0.03 dB

        // 'left only' rotation = a true phase offset between the channels
        {
            ml::UtilityChain::Settings st;
            st.rotateDeg = 90.0f;
            st.rotateTarget = ml::UtilityChain::leftOnly;
            double worst = 0.0;
            for (double f : { 40.0, 1000.0, 12000.0 })
            {
                runChain (st, f, 2.0, in, oL, oR);
                worst = std::max (worst, std::abs (corrOf (oL, oR, oL.size() / 2)));
            }
            near ("Utility: L-only 90 deg offset -> L/R correlation", worst, 0.0, 0.01);
        }
        // width 0 on every band = exact mono
        {
            ml::UtilityChain::Settings st;
            st.numBands = 6;
            st.widths = { 0, 0, 0, 0, 0, 0 };
            runChain (st, 440.0, 1.0, in, oL, oR, 0.3);
            double maxDiff = 0.0;
            for (size_t i = oL.size() / 2; i < oL.size(); ++i) maxDiff = std::max (maxDiff, std::abs (oL[i] - oR[i]));
            near ("Utility: width 0 % on all bands -> L == R", maxDiff, 0.0, 1.0e-6);
        }
        // polarity and gain
        {
            ml::UtilityChain::Settings st;
            st.invertL = true;
            runChain (st, 1000.0, 0.5, in, oL, oR);
            bool exact = true;
            for (size_t i = in.size() / 2; i < in.size(); ++i) exact = exact && (float) oL[i] == -(float) in[i];
            check (exact, "Utility: polarity invert L is exact", exact ? 1 : 0, 1, 0);

            ml::UtilityChain::Settings g;
            g.gainDb = 6.0f;
            runChain (g, 1000.0, 0.5, in, oL, oR);
            near ("Utility: gain +6 dB", rmsDb (oL, oL.size() / 2) - rmsDb (in, in.size() / 2), 6.0, 0.01);
        }
    }

    // =========================================================================
    // Dither / noise shaping (Pro-L 2 style Basic / Optimized / Weighted + classic dithers)
    // =========================================================================
    {
        const double fs = 44100.0;
        constexpr int order = 16, N = 1 << order;
        juce::dsp::FFT fft (order);
        std::vector<float> win ((size_t) N);
        for (int i = 0; i < N; ++i)
            win[(size_t) i] = (float) (0.5 - 0.5 * std::cos (2.0 * ml::pi * i / (N - 1)));

        // error spectrum of requantising a -40 dBFS 1 kHz sine to 16 bit, averaged over 4 blocks
        auto errorSpectrum = [&] (int shape, bool dither)
        {
            ml::BitDepthPreview q;
            q.prepare (fs);
            q.setBits (16);
            q.setDither (dither);
            q.setShape (shape);
            std::vector<double> acc ((size_t) N / 2, 0.0);
            std::vector<float> x ((size_t) N), y ((size_t) N), buf ((size_t) N * 2);
            double phase = 0.0;
            for (int blk = 0; blk < 5; ++blk)
            {
                for (int i = 0; i < N; ++i)
                {
                    x[(size_t) i] = (float) (0.01 * std::sin (phase));
                    phase += 2.0 * ml::pi * 1000.0 / fs;
                }
                y = x;
                q.process (y.data(), N, 0);
                if (blk == 0)
                    continue; // let the shaper settle
                std::fill (buf.begin(), buf.end(), 0.0f);
                for (int i = 0; i < N; ++i)
                    buf[(size_t) i] = (y[(size_t) i] - x[(size_t) i]) * win[(size_t) i];
                fft.performFrequencyOnlyForwardTransform (buf.data());
                for (int k = 0; k < N / 2; ++k)
                    acc[(size_t) k] += (double) buf[(size_t) k] * buf[(size_t) k];
            }
            return acc;
        };
        auto bandDb = [&] (const std::vector<double>& sp, double f0, double f1)
        {
            double sum = 0.0;
            const int k0 = (int) std::ceil (f0 * N / fs), k1 = (int) std::floor (f1 * N / fs);
            for (int k = k0; k <= k1; ++k)
                sum += sp[(size_t) k];
            return 10.0 * std::log10 (sum / (k1 - k0 + 1) + 1.0e-30);
        };

        using B = ml::BitDepthPreview;
        const auto flat = errorSpectrum (B::flatTpdf, true);
        const auto rp = errorSpectrum (B::rpdf, true);
        const auto hp = errorSpectrum (B::highpassTpdf, true);
        const auto basic = errorSpectrum (B::basic, true);
        const auto opt = errorSpectrum (B::optimized, true);
        const auto wtd = errorSpectrum (B::weighted, true);
        const auto w9 = errorSpectrum (B::weighted9, true);

        near ("Dither: RPDF total noise vs TPDF (dB), theory -1.76", bandDb (rp, 20, 20000) - bandDb (flat, 20, 20000), -1.76, 0.4);
        // the dither itself vanishes at low frequencies; the quantiser's own white error (1/12 of
        // TPDF's 1/4 LSB^2) remains, so the theoretical low-frequency advantage is 10log10(1/3)
        near ("Dither: high-pass TPDF below 1 kHz vs flat TPDF (dB), theory -4.77",
              bandDb (hp, 50, 1000) - bandDb (flat, 50, 1000), -4.77, 0.6);
        const double bLow = bandDb (basic, 200, 4000) - bandDb (flat, 200, 4000);
        const double bTop = bandDb (basic, 16000, 21000) - bandDb (flat, 16000, 21000);
        check (bLow < -3.0 && bLow > -9.0 && bTop > 1.0, "Dither Basic: a few dB less noise below 4 kHz, more on top",
               bLow, -5.0, 2.0);
        const double oLow = bandDb (opt, 200, 9000) - bandDb (flat, 200, 9000);
        const double oTop = bandDb (opt, 16000, 21000) - bandDb (flat, 16000, 21000);
        check (oLow < -12.0 && oTop > 12.0, "Dither Optimized: >12 dB lower to 9 kHz, steep rise above 10 kHz", oLow, -15.0, 3.0);
        const double wMid = bandDb (wtd, 2500, 4500) - bandDb (flat, 2500, 4500);
        check (wMid < -18.0, "Dither Weighted: deepest dip at 3-4 kHz (dB) < -18", wMid, -18.0, 0.0);
        const double w9Mid = bandDb (w9, 2500, 4500) - bandDb (flat, 2500, 4500);
        check (w9Mid < -18.0, "Dither Weighted 9-tap (Wannamaker) dip at 3-4 kHz (dB) < -18", w9Mid, -18.0, 0.0);

        // the theoretical error spectrum (drawn over the delta analyzer) matches the measurement
        {
            ml::BitDepthPreview model;
            model.prepare (fs);
            const struct { int shape; const std::vector<double>* sp; double f0, f1; const char* name; } cases[] = {
                { B::rpdf, &rp, 200, 18000, "RPDF 0.2-18k" },        { B::highpassTpdf, &hp, 50, 1000, "HP-TPDF 50-1k" },
                { B::highpassTpdf, &hp, 15000, 21000, "HP-TPDF 15-21k" }, { B::basic, &basic, 200, 4000, "Basic 0.2-4k" },
                { B::basic, &basic, 16000, 21000, "Basic 16-21k" },   { B::optimized, &opt, 2000, 9000, "Optimized 2-9k" },
                { B::optimized, &opt, 16000, 21000, "Optimized 16-21k" }, { B::weighted, &wtd, 2500, 4500, "Weighted 2.5-4.5k" },
                { B::weighted, &wtd, 12000, 16000, "Weighted 12-16k" }, { B::weighted9, &w9, 2500, 4500, "Weighted 9-tap 2.5-4.5k" },
                { B::weighted9, &w9, 15000, 20000, "Weighted 9-tap 15-20k" },
            };
            double worst = 0.0;
            juce::String worstName;
            for (const auto& c : cases)
            {
                const double measured = bandDb (*c.sp, c.f0, c.f1) - bandDb (flat, c.f0, c.f1);
                const double theory = model.bandErrorDb (c.shape, c.f0, c.f1, true);
                if (std::abs (measured - theory) > std::abs (worst))
                {
                    worst = measured - theory;
                    worstName = c.name;
                }
            }
            near (("Dither theory curve vs measurement, worst band (" + worstName + ", dB)").toRawUTF8(), worst, 0.0, 1.0);
        }

        // full-scale material with clipping must never make the error-feedback loop run away
        bool stable = true;
        for (int shape = 0; shape < B::numShapes; ++shape)
            for (int bitsTest : { 8, 16 })
            {
                B q;
                q.prepare (fs);
                q.setBits (bitsTest);
                q.setShape (shape);
                std::vector<float> x (48000);
                for (size_t i = 0; i < x.size(); ++i)
                    x[i] = (float) (1.3 * std::sin (2.0 * ml::pi * 60.0 * i / fs) + 0.2 * std::sin (2.0 * ml::pi * 9000.0 * i / fs));
                auto y = x;
                q.process (y.data(), (int) y.size(), 0);
                const double lsb = std::ldexp (1.0, 1 - bitsTest);
                for (size_t i = 0; i < x.size(); ++i)
                {
                    const double want = juce::jlimit (-1.0, 1.0 - lsb, (double) x[i]);
                    stable = stable && std::isfinite (y[i]) && std::abs (y[i] - want) < 64.0 * lsb;
                }
            }
        check (stable, "Dither: every shape stays stable on clipped full-scale material (8 and 16 bit)", stable ? 1 : 0, 1, 0);
    }

    // =========================================================================
    // Utility: DC, loudness match, delta of every stage
    // =========================================================================
    {
        const double fs = 48000.0;
        auto make = [] (double seconds, double fsr, std::vector<float>& l, std::vector<float>& r, double dc)
        {
            const int n = (int) (seconds * fsr);
            l.assign ((size_t) n, 0.0f);
            r.assign ((size_t) n, 0.0f);
            juce::Random rng (3);
            for (int i = 0; i < n; ++i)
            {
                const double t = i / fsr;
                const double m = 0.3 * std::sin (2.0 * ml::pi * 220.0 * t) + 0.1 * std::sin (2.0 * ml::pi * 55.0 * t);
                const double sd = 0.15 * std::sin (2.0 * ml::pi * 1330.0 * t + 0.7) + 0.05 * (rng.nextFloat() * 2.0f - 1.0f);
                l[(size_t) i] = (float) (m + sd + dc);
                r[(size_t) i] = (float) (m - sd + dc);
            }
        };
        auto run = [&] (const ml::UtilityChain::Settings& st, std::vector<float>& l, std::vector<float>& r,
                        std::vector<float>* dl = nullptr, std::vector<float>* dr = nullptr, ml::UtilityChain* keep = nullptr)
        {
            auto chain = std::make_unique<ml::UtilityChain>();
            auto& c = keep != nullptr ? *keep : *chain;
            c.prepare (fs, 512);
            if (dl != nullptr) { dl->assign (l.size(), 0.0f); dr->assign (l.size(), 0.0f); }
            for (size_t pos = 0; pos < l.size(); pos += 512)
            {
                const int n = (int) std::min<size_t> (512, l.size() - pos);
                c.process (l.data() + pos, r.data() + pos, n, st, dl != nullptr ? dl->data() + pos : nullptr,
                           dr != nullptr ? dr->data() + pos : nullptr);
            }
        };

        std::vector<float> l, r, l0, r0, dl, dr;
        make (1.0, fs, l0, r0, 0.0);

        // polarity delta = -2 x left, nothing on the right
        {
            ml::UtilityChain::Settings st;
            st.invertL = true;
            st.deltaStage = ml::UtilityChain::stagePolarity;
            l = l0; r = r0;
            run (st, l, r, &dl, &dr);
            double err = 0.0, rmax = 0.0;
            for (size_t i = l.size() / 2; i < l.size(); ++i)
            {
                err = std::max (err, (double) std::abs (dl[i] + 2.0f * l0[i]));
                rmax = std::max (rmax, (double) std::abs (dr[i]));
            }
            check (err < 1.0e-6 && rmax == 0.0, "Delta: polarity flip L -> delta is exactly -2 x L, R silent", err, 0.0, 1.0e-6);
        }
        // width 0 on all bands: delta L = -side, delta R = +side
        {
            ml::UtilityChain::Settings st;
            st.numBands = 3;
            st.widths = { 0, 0, 0, 1, 1, 1 };
            st.deltaStage = ml::UtilityChain::stageWidth;
            l = l0; r = r0;
            run (st, l, r, &dl, &dr);
            double sym = 0.0, sideOut = 0.0;
            for (size_t i = l.size() / 2; i < l.size(); ++i)
            {
                sym = std::max (sym, (double) std::abs (dl[i] + dr[i]));
                sideOut = std::max (sideOut, (double) std::abs (l[i] - r[i]));
            }
            check (sym < 1.0e-6, "Delta: width 0 % -> delta L = -delta R (pure side)", sym, 0.0, 1.0e-6);
            // with width 0 the output is mono and the delta is minus the (band-summed) side signal
            check (sideOut < 1.0e-5, "Delta: width 0 % output is mono", sideOut, 0.0, 1.0e-5);
        }
        // a stage that does nothing has a silent delta
        {
            ml::UtilityChain::Settings st;
            st.deltaStage = ml::UtilityChain::stagePhase;
            l = l0; r = r0;
            run (st, l, r, &dl, &dr);
            double mx = 0.0;
            for (size_t i = 0; i < l.size(); ++i)
                mx = std::max (mx, (double) std::abs (dl[i]) + std::abs (dr[i]));
            check (mx == 0.0, "Delta: neutral phase stage -> silent delta", mx, 0.0, 0.0);
        }
        // DC offset: output offset and its delta
        {
            ml::UtilityChain::Settings st;
            st.dcOffset = 0.05f;
            st.deltaStage = ml::UtilityChain::stageDc;
            l = l0; r = r0;
            run (st, l, r, &dl, &dr);
            near ("Delta: DC offset +5 % -> delta = +0.05", dl[l.size() - 1], 0.05, 1.0e-6);
            near ("DC offset +5 % shifts the output by exactly +0.05", l[l.size() - 1] - l0[l.size() - 1], 0.05, 1.0e-6);
        }
        // DC filter removes an input offset; the input meter sees it
        {
            make (12.0, fs, l, r, 0.1);
            ml::UtilityChain c;
            ml::UtilityChain::Settings st;
            st.dcFilter = true;
            run (st, l, r, nullptr, nullptr, &c);
            double mean = 0.0;
            for (size_t i = l.size() - 48000; i < l.size(); ++i) mean += l[i];
            mean /= 48000.0;
            near ("DC filter: +10 % input offset removed (mean of last second)", mean, 0.0, 2.0e-3);
            near ("DC meter reads the input offset", c.getInputDc (0), 0.1, 0.01);
        }
        // the DC meter ignores loud bass (a 30 Hz sine at -6 dBFS has no DC)
        {
            std::vector<float> bl ((size_t) (12.0 * fs)), br;
            for (size_t i = 0; i < bl.size(); ++i)
                bl[i] = (float) (0.5 * std::sin (2.0 * ml::pi * 30.0 * (double) i / fs));
            br = bl;
            ml::UtilityChain c;
            ml::UtilityChain::Settings st;
            run (st, bl, br, nullptr, nullptr, &c);
            check (std::abs (c.getInputDc (0)) < 2.0e-4, "DC meter: 30 Hz sine at -6 dBFS reads < 0.02 % DC",
                   c.getInputDc (0), 0.0, 2.0e-4);
        }
        // loudness match: widen everything 2x, match keeps the K-weighted loudness of the input
        {
            make (6.0, fs, l, r, 0.0);
            const auto inL = l, inR = r;
            ml::UtilityChain c;
            ml::UtilityChain::Settings st;
            st.numBands = 1;
            st.widths = { 2, 1, 1, 1, 1, 1 };
            st.gainMatch = true;
            run (st, l, r, nullptr, nullptr, &c);
            auto lufs = [] (const std::vector<float>& a, const std::vector<float>& b, size_t from)
            {
                ml::LoudnessMeter m;
                m.prepare (48000.0);
                m.process (a.data() + from, b.data() + from, (int) (a.size() - from));
                return m.getIntegrated();
            };
            const size_t from = l.size() - (size_t) (2.0 * fs);
            near ("Gain match: output loudness = input loudness after width x2 (LU)", lufs (l, r, from) - lufs (inL, inR, from), 0.0, 0.5);
            check (c.getMatchDb() < -0.5f, "Gain match: correction is negative when widening adds level", c.getMatchDb(), -1.0, 0.5);
        }

        // ---- input gain ----
        {
            make (2.0, fs, l, r, 0.0);
            const auto inL = l;
            ml::UtilityChain::Settings st;
            st.inputGainDb = 6.0f;
            run (st, l, r);
            double worst = 0.0;
            for (size_t i = l.size() / 2; i < l.size(); ++i)
                worst = std::max (worst, (double) std::abs (l[i] - 1.99526231f * inL[i]));
            near ("Input gain +6 dB = x1.995 on every sample", worst, 0.0, 1.0e-5);
        }
        {
            // unity gain: the knobs counter-move (input +12, output -12) and cancel exactly
            make (2.0, fs, l, r, 0.0);
            const auto inL = l;
            ml::UtilityChain::Settings st;
            st.inputGainDb = 12.0f;
            st.gainDb = -12.0f;
            st.gainMatch = true;
            run (st, l, r);
            double worst = 0.0;
            for (size_t i = l.size() / 2; i < l.size(); ++i)
                worst = std::max (worst, (double) std::abs (l[i] - inL[i]));
            near ("Unity gain: input +12 dB, output -12 dB (linked) -> output = input (max error)", worst, 0.0, 2.0e-5);
        }
        {
            // ... also while the input gain moves: no pumping, no jump
            make (3.0, fs, l, r, 0.0);
            const auto inL = l;
            ml::UtilityChain c;
            c.prepare (fs, 512);
            ml::UtilityChain::Settings st;
            st.gainMatch = true;
            double worstDb = 0.0;
            for (size_t pos = 0; pos + 512 <= l.size(); pos += 512)
            {
                st.inputGainDb = pos < (size_t) fs ? 0.0f : 12.0f; // a 12 dB jump at 1 s ...
                st.gainDb = -st.inputGainDb;                         // ... and the linked output knob
                c.process (l.data() + pos, r.data() + pos, 512, st);
                if (pos > (size_t) (0.5 * fs))
                {
                    double a = 0.0, b = 0.0;
                    for (size_t i = pos; i < pos + 512; ++i) { a += (double) l[i] * l[i]; b += (double) inL[i] * inL[i]; }
                    worstDb = std::max (worstDb, std::abs (10.0 * std::log10 (a / b)));
                }
            }
            near ("Unity gain: a 12 dB jump of the linked knobs changes the output level by (dB, worst 10 ms)", worstDb, 0.0, 0.1);
        }
        {
            // the gain delta includes the input gain: +6 dB in, nothing else -> delta = output - input
            make (1.0, fs, l, r, 0.0);
            const auto inL = l;
            ml::UtilityChain::Settings st;
            st.inputGainDb = 6.0f;
            st.deltaStage = ml::UtilityChain::stageGain;
            run (st, l, r, &dl, &dr);
            double worst = 0.0;
            for (size_t i = l.size() / 2; i < l.size(); ++i)
                worst = std::max (worst, (double) std::abs (dl[i] - (l[i] - inL[i])));
            near ("Delta: the gain delta includes the input gain (max error)", worst, 0.0, 1.0e-5);
        }

        // ---- DC: the output meter shows the offset; the filter clears the input's ----
        {
            make (3.0, fs, l, r, 0.0);
            ml::UtilityChain c;
            ml::UtilityChain::Settings st;
            st.dcOffset = 0.05f;
            run (st, l, r, nullptr, nullptr, &c);
            near ("DC meter, output: +5 % offset reads +0.05", c.getOutputDc (0), 0.05, 1.0e-3);
            near ("DC meter, input: unchanged by the offset knob", c.getInputDc (0), 0.0, 1.0e-3);
        }
        {
            make (6.0, fs, l, r, 0.1);
            ml::UtilityChain c;
            ml::UtilityChain::Settings st;
            st.dcFilter = true;
            run (st, l, r, nullptr, nullptr, &c);
            near ("DC meter, output: +10 % input offset with the filter on reads 0", c.getOutputDc (0), 0.0, 2.0e-3);
        }

        // ---- phase offset: short way round, no switching while passing 0, DC untouched ----
        {
            make (3.0, fs, l, r, 0.0);
            ml::UtilityChain c;
            c.prepare (fs, 512);
            ml::UtilityChain::Settings st;
            float lo = 1.0e9f, hi = -1.0e9f;
            bool engagedThroughout = true;
            for (size_t pos = 0; pos + 512 <= l.size(); pos += 512)
            {
                const double t = (double) pos / fs;
                st.rotateDeg = t < 1.0 ? 350.0f : 10.0f; // across the top of the knob
                c.process (l.data() + pos, r.data() + pos, 512, st);
                if (t >= 1.0)
                {
                    lo = std::min (lo, c.getRotationDegForTesting());
                    hi = std::max (hi, c.getRotationDegForTesting());
                }
                if (t > 0.2)
                    engagedThroughout = engagedThroughout && c.isRotationEngagedForTesting();
            }
            const float landed = std::fmod (c.getRotationDegForTesting() + 720.0f, 360.0f);
            std::printf ("      350 -> 10: angle stayed in %.2f .. %.2f, landed at %.3f\n", lo, hi, landed);
            // (350 is reached as -10 from rest: the angle is unwrapped, so the path is the travel itself)
            check (hi - lo <= 20.2f && std::abs (landed - 10.0f) < 0.01f,
                   "Phase: 350 -> 10 deg turns the short way (20 deg), never through 180", hi - lo, 20.0, 2.2);
            check (engagedThroughout, "Phase: crossing 0 deg keeps the all-pass in (no dry/all-pass crossfade)", engagedThroughout ? 1 : 0, 1, 0);
        }
        {
            make (3.0, fs, l, r, 0.0);
            ml::UtilityChain c;
            c.prepare (fs, 512);
            ml::UtilityChain::Settings st;
            bool engagedDuringBlip = true;
            float lo = 1.0e9f, hi = -1.0e9f;
            for (size_t pos = 0; pos + 512 <= l.size(); pos += 512)
            {
                const double t = (double) pos / fs;
                // 30 deg, a brief visit to 0 (a drag through the top), then from rest to 270: -90 the short way
                st.rotateDeg = t < 0.5 ? 30.0f : t < 0.6 ? 0.0f : t < 1.0 ? 30.0f : t < 2.0 ? 0.0f : 270.0f;
                c.process (l.data() + pos, r.data() + pos, 512, st);
                if (t >= 0.5 && t < 0.6)
                    engagedDuringBlip = engagedDuringBlip && c.isRotationEngagedForTesting();
                if (t >= 2.0)
                {
                    lo = std::min (lo, c.getRotationDegForTesting());
                    hi = std::max (hi, c.getRotationDegForTesting());
                }
            }
            check (engagedDuringBlip, "Phase: a 0.1 s visit to 0 deg doesn't switch the rotation out", engagedDuringBlip ? 1 : 0, 1, 0);
            check (lo >= -90.1f && hi <= 0.1f, "Phase: engaging at 270 deg starts at 0 and turns -90 (not +270)", lo, -90.0, 0.2);
        }
        {
            // resting at 0 deg switches the all-pass out again: bit-identical once the fade is over
            make (2.0, fs, l, r, 0.0);
            const auto inL = l;
            ml::UtilityChain c;
            c.prepare (fs, 512);
            ml::UtilityChain::Settings st;
            for (size_t pos = 0; pos + 512 <= l.size(); pos += 512)
            {
                st.rotateDeg = pos < (size_t) (0.5 * fs) ? 90.0f : 0.0f;
                c.process (l.data() + pos, r.data() + pos, 512, st);
            }
            bool exact = ! c.isRotationEngagedForTesting();
            for (size_t i = (size_t) (1.5 * fs); i < l.size() - 512; ++i)
                exact = exact && l[i] == inL[i];
            check (exact, "Phase: back at 0 deg for a moment -> bypassed, bit-identical", exact ? 1 : 0, 1, 0);
        }
        {
            // an input DC offset passes the rotation unchanged (a Hilbert pair can't rotate DC)
            make (4.0, fs, l, r, 0.1);
            ml::UtilityChain::Settings st;
            st.rotateDeg = 135.0f;
            run (st, l, r);
            double mean = 0.0;
            for (size_t i = l.size() - (size_t) fs; i < l.size(); ++i) mean += l[i];
            mean /= fs;
            near ("Phase 135 deg: an input DC offset of +0.1 stays +0.1 (was 0.1 x (cos - sin) = -0.14)", mean, 0.1, 3.0e-3);
        }
    }

    // ---------- crossover lines: the display animation ----------
    {
        auto oct = [] (double hz) { return std::log2 (hz); };
        // a jump glides without overshoot and settles in a quarter second
        CrossoverAnimator a;
        std::array<float, CrossoverAnimator::maxXo> t { 100, 400, 1600, 6400, 12000 };
        a.setTargets (t, 5);
        t[1] = 800; // one octave up
        a.setTargets (t, 5);
        bool monotonic = true;
        double last = oct (a.shownHz (1));
        for (int f = 0; f < 15; ++f) // 60 fps for 0.25 s
        {
            a.step (1.0 / 60.0);
            const double now = oct (a.shownHz (1));
            monotonic = monotonic && now >= last - 1.0e-9 && now <= oct (800.0) + 1.0e-9;
            last = now;
        }
        check (monotonic, "Crossover glide: monotonic, no overshoot", monotonic ? 1 : 0, 1, 0);
        near ("Crossover glide: settled after 0.25 s (octaves off)", oct (800.0) - last, 0.0, 0.01);

        // the same motion at 60 and 144 frames per second
        auto at = [&] (double fps, double seconds)
        {
            CrossoverAnimator b;
            std::array<float, CrossoverAnimator::maxXo> u { 100, 400, 1600, 6400, 12000 };
            b.setTargets (u, 5);
            u[1] = 800;
            b.setTargets (u, 5);
            for (int i = 0; i < juce::roundToInt (seconds * fps); ++i)
                b.step (1.0 / fps);
            return oct (b.shownHz (1));
        };
        near ("Crossover glide: 60 vs 144 fps, same position at 1/12 s (octaves)", at (60.0, 1.0 / 12.0) - at (144.0, 1.0 / 12.0), 0.0, 0.01);

        // a held (dragged) line is exactly where it was put, every frame
        CrossoverAnimator h;
        std::array<float, CrossoverAnimator::maxXo> v { 100, 400, 1600, 6400, 12000 };
        h.setTargets (v, 5);
        h.setHeld (2);
        h.place (2, 2345.0);
        v[2] = 2345.0f;
        h.setTargets (v, 5);
        h.step (1.0 / 144.0);
        near ("Crossover drag: the held line is drawn exactly at the pointer (Hz)", h.shownHz (2), 2345.0, 0.01);
    }

    // =========================================================================
    // Reference songs: streaming links, metadata, file analysis
    // =========================================================================
    {
        using namespace coach::links;
        struct LinkCase { const char* text; Service service; const char* kind; const char* id; const char* metaContains; };
        const LinkCase cases[] = {
            { "https://open.spotify.com/track/6rqhFgbbKwnb9MLmUQDhG6?si=abc123", Service::spotify, "track", "6rqhFgbbKwnb9MLmUQDhG6",
              "open.spotify.com/oembed?url=https%3A%2F%2Fopen.spotify.com%2Ftrack%2F6rqhFgbbKwnb9MLmUQDhG6" },
            { "https://open.spotify.com/intl-de/track/6rqhFgbbKwnb9MLmUQDhG6", Service::spotify, "track", "6rqhFgbbKwnb9MLmUQDhG6", "oembed" },
            { "spotify:track:6rqhFgbbKwnb9MLmUQDhG6", Service::spotify, "track", "6rqhFgbbKwnb9MLmUQDhG6", "oembed" },
            { "https://open.spotify.com/album/1A2GTWGtFfWp7KSQTwWOyo", Service::spotify, "album", "1A2GTWGtFfWp7KSQTwWOyo", "oembed" },
            { "https://music.apple.com/us/album/kim-jessie/1007596648?i=1007596731", Service::appleMusic, "track", "1007596731",
              "itunes.apple.com/lookup?id=1007596731&country=us" },
            { "https://music.apple.com/gb/song/some-song/1440818588", Service::appleMusic, "track", "1440818588", "country=gb" },
            { "https://tidal.com/browse/track/137457240?u", Service::tidal, "track", "137457240",
              "oembed.tidal.com/?url=https%3A%2F%2Ftidal.com%2Ftrack%2F137457240" },
            { "https://listen.tidal.com/album/1234/track/5678", Service::tidal, "track", "5678", "track%2F5678" },
            { "https://music.youtube.com/watch?v=dQw4w9WgXcQ&feature=share", Service::youtubeMusic, "track", "dQw4w9WgXcQ",
              "youtube.com/oembed?format=json&url=https%3A%2F%2Fwww.youtube.com%2Fwatch%3Fv%3DdQw4w9WgXcQ" },
            { "https://youtu.be/dQw4w9WgXcQ?t=42", Service::youtube, "video", "dQw4w9WgXcQ", "watch%3Fv%3DdQw4w9WgXcQ" },
            { "https://www.youtube.com/shorts/dQw4w9WgXcQ", Service::youtube, "video", "dQw4w9WgXcQ", "oembed" },
            { "check this out: https://m.youtube.com/watch?v=dQw4w9WgXcQ&list=RDdQw4w9WgXcQ", Service::youtube, "video", "dQw4w9WgXcQ", "oembed" },
            { "https://soundcloud.com/some-artist/a-track?utm_source=clipboard", Service::soundcloud, "track", "some-artist/a-track",
              "soundcloud.com/oembed?format=json&url=https%3A%2F%2Fsoundcloud.com%2Fsome-artist%2Fa-track" },
            { "https://soundcloud.com/some-artist/sets/a-set", Service::soundcloud, "playlist", "some-artist/sets/a-set", "oembed" },
            // share texts: the link on a line of its own, with every kind of line break after it
            { "A Song by Some Artist\r\nhttps://youtu.be/dQw4w9WgXcQ\r\nsent from my phone", Service::youtube, "video", "dQw4w9WgXcQ", "oembed" },
            { "https://open.spotify.com/track/6rqhFgbbKwnb9MLmUQDhG6\r\n", Service::spotify, "track", "6rqhFgbbKwnb9MLmUQDhG6", "oembed" },
            { "https://open.spotify.com/track/6rqhFgbbKwnb9MLmUQDhG6\tA Song", Service::spotify, "track", "6rqhFgbbKwnb9MLmUQDhG6", "oembed" },
            { "spotify:track:6rqhFgbbKwnb9MLmUQDhG6\r\nspotify:track:1111111111111111111111", Service::spotify, "track", "6rqhFgbbKwnb9MLmUQDhG6", "oembed" },
            { "hello world", Service::none, "", "", "" },
            { "https://example.com/track/123", Service::none, "", "", "" },
        };
        int linkOk = 0, linkTotal = 0;
        for (auto& c : cases)
        {
            const auto info = parseLink (c.text);
            const bool ok = info.service == c.service && info.kind == c.kind && info.id == c.id
                            && (c.service == Service::none || metadataUrl (info).contains (c.metaContains));
            if (! ok)
                std::printf ("      link case failed: %s -> %s / %s / %s / %s\n", c.text, serviceName (info.service).toRawUTF8(),
                             info.kind.toRawUTF8(), info.id.toRawUTF8(), metadataUrl (info).toRawUTF8());
            linkOk += ok ? 1 : 0;
            ++linkTotal;
        }
        check (linkOk == linkTotal, "Links: Spotify/Apple/TIDAL/YT Music/YouTube/SoundCloud parsed", linkOk, linkTotal, 0);
        check (parseLink ("https://open.spotify.com/track/6rqhFgbbKwnb9MLmUQDhG6?si=x").url == "https://open.spotify.com/track/6rqhFgbbKwnb9MLmUQDhG6",
               "Links: tracking parameters removed from the link to open", 1, 1, 0);

        {
            const auto a = oneLine ("  A Song\r\n\tby  Some\x01\x02 Artist \n");
            const auto b = oneLine (juce::String::repeatedString ("x ", 5000));
            const auto c = oneLine (juce::String (juce::CharPointer_UTF8 ("\xd7\xa9\xd7\x99\xd7\xa8\n\xe6\xad\x8c \xc3\xa9")));
            const auto d = firstLink ("http is a protocol; http://youtu.be/dQw4w9WgXcQ, and https://tidal.com/track/1");
            check (a == "A Song by Some Artist" && b.length() <= 300 && oneLine (" \r\n").isEmpty()
                       && c == juce::String (juce::CharPointer_UTF8 ("\xd7\xa9\xd7\x99\xd7\xa8 \xe6\xad\x8c \xc3\xa9"))
                       && d == "http://youtu.be/dQw4w9WgXcQ",
                   "Names and pasted text: line breaks and control characters become one space, letters of every alphabet stay", 1, 1, 0);
        }

        // metadata replies
        int metaOk = 0;
        {
            auto md = parseMetadata (parseLink ("https://open.spotify.com/track/abc"), R"({"html":"<iframe/>","title":"Sky","type":"rich"})");
            metaOk += (md.ok && md.title == "Sky" && md.artist.isEmpty()) ? 1 : 0;
        }
        {
            auto md = parseMetadata (parseLink ("https://youtu.be/dQw4w9WgXcQ"), R"({"title":"Song Name","author_name":"Artist Name - Topic"})");
            metaOk += (md.title == "Song Name" && md.artist == "Artist Name") ? 1 : 0;
        }
        {
            auto md = parseMetadata (parseLink ("https://youtu.be/dQw4w9WgXcQ"),
                                     R"({"title":"Some Artist - Sky (Official Video) [HD]","author_name":"SomeArtistVEVO"})");
            metaOk += (md.title == "Sky" && md.artist == "Some Artist") ? 1 : 0;
        }
        {
            auto md = parseMetadata (parseLink ("https://music.apple.com/us/album/x/1?i=2"),
                                     R"({"resultCount":1,"results":[{"trackName":"Kim & Jessie","artistName":"M83","primaryGenreName":"Electronic","trackTimeMillis":321000}]})");
            metaOk += (md.title == "Kim & Jessie" && md.artist == "M83" && md.genre == "Electronic" && std::abs (md.seconds - 321.0) < 0.01) ? 1 : 0;
        }
        {
            auto md = parseMetadata (parseLink ("https://soundcloud.com/producer/tune"), R"({"title":"tune by producer","author_name":"producer"})");
            metaOk += (md.title == "tune" && md.artist == "producer") ? 1 : 0;
        }
        {
            auto md = parseMetadata (parseLink ("https://tidal.com/track/1"), "<html>not json</html>");
            metaOk += (! md.ok) ? 1 : 0;
        }
        {   // real YouTube oEmbed reply (2026)
            auto md = parseMetadata (parseLink ("https://www.youtube.com/watch?v=dQw4w9WgXcQ"),
                                     R"json({"title":"Rick Astley - Never Gonna Give You Up (Official Video) (4K Remaster)","author_name":"Rick Astley","type":"video"})json");
            metaOk += (md.title == "Never Gonna Give You Up" && md.artist == "Rick Astley") ? 1 : 0;
        }
        {   // version tags that are part of the song name survive
            auto md = parseMetadata (parseLink ("https://youtu.be/dQw4w9WgXcQ"), R"json({"title":"Artist - Childhood (Slowed + Reverb) [Official Audio]","author_name":"x"})json");
            metaOk += (md.title == "Childhood (Slowed + Reverb)" && md.artist == "Artist") ? 1 : 0;
        }
        check (metaOk == 8, "Links: oEmbed / iTunes lookup replies -> title, artist, genre", metaOk, 8, 0);

        juce::String a, t;
        const bool split1 = coach::ReferenceSession::splitFileName ("Some Artist - Some Song", a, t) && a == "Some Artist" && t == "Some Song";
        const bool split2 = ! coach::ReferenceSession::splitFileName ("01 - Some Song", a, t);
        check (split1 && split2, "Files: 'Artist - Title' names split, track numbers ignored", split1 && split2 ? 1 : 0, 1, 0);

        // ---- official 30-second previews: Spotify page tags, Deezer search results ----
        {
            using namespace coach::links;
            int ok = 0;
            {   // Spotify track page head (meta tags as the page serves them)
                const auto p = parseSpotifyPage (juce::String (juce::CharPointer_UTF8 (
                    R"(<head><meta property="og:title" content="One More Time"/><meta property="og:description" content="Daft Punk )" "\xc2\xb7" R"( Discovery )" "\xc2\xb7" R"( Song )" "\xc2\xb7" R"( 2001"/>)"
                    R"(<meta property="og:audio" content="https://p.scdn.co/mp3-preview/abc123?cid=xyz"/><meta property="og:audio:type" content="audio/mpeg"/>)"
                    R"(<meta name="music:duration" content="320"/><meta name="music:musician_description" content="Daft Punk"/></head>)")));
                ok += (p.ok && p.title == "One More Time" && p.artist == "Daft Punk" && p.url == "https://p.scdn.co/mp3-preview/abc123?cid=xyz"
                       && std::abs (p.seconds - 320.0) < 0.01 && p.service == "Spotify") ? 1 : 0;
            }
            {   // artist from og:description when the musician tag is missing; entities decoded
                const auto p = parseSpotifyPage (juce::String (juce::CharPointer_UTF8 (
                    R"(<meta content="Bridge Over Troubled Water" property="og:title"><meta property='og:description' content='Simon &amp; Garfunkel )" "\xc2\xb7" R"( Song )" "\xc2\xb7" R"( 1970'>)"
                    R"(<meta property="og:audio" content="https://p.scdn.co/mp3-preview/zz?cid=1">)")));
                ok += (p.ok && p.title == "Bridge Over Troubled Water" && p.artist == "Simon & Garfunkel") ? 1 : 0;
            }
            {   // the embed player keeps the preview in its JSON
                const auto p = parseSpotifyPage (R"(<script id="__NEXT_DATA__">{"audioPreview":{"url":"https://p.scdn.co/mp3-preview/def456?cid=1"},"x":1}</script>)");
                ok += (p.ok && p.url == "https://p.scdn.co/mp3-preview/def456?cid=1") ? 1 : 0;
            }
            {   // no preview on the page
                const auto p = parseSpotifyPage (R"(<meta property="og:title" content="Song"/><meta property="og:type" content="music.song"/>)");
                ok += (! p.ok && p.title == "Song") ? 1 : 0;
            }
            const juce::String deezer = R"json({"data":[
                {"title":"One More Time (Live)","title_short":"One More Time","title_version":"(Live)","duration":400,
                 "preview":"https://cdnt-preview.dzcdn.net/live.mp3","artist":{"name":"Daft Punk"}},
                {"title":"One More Time","title_short":"One More Time","title_version":"","duration":320,
                 "preview":"https://cdnt-preview.dzcdn.net/studio.mp3","artist":{"name":"Daft Punk"}},
                {"title":"One More Time","title_short":"One More Time","duration":200,
                 "preview":"https://cdnt-preview.dzcdn.net/cover.mp3","artist":{"name":"Karaoke Hits Band"}},
                {"title":"Halo","title_short":"Halo","duration":261,"preview":"https://cdnt-preview.dzcdn.net/halo.mp3","artist":{"name":"Beyonc\u00e9"}}
              ],"total":4})json";
            {   // the studio recording by the right artist wins over a live version and a cover
                const auto p = pickDeezerPreview (deezer, "Daft Punk", "One More Time");
                ok += (p.ok && p.url.endsWith ("studio.mp3") && p.artist == "Daft Punk" && std::abs (p.seconds - 320.0) < 0.01 && p.service == "Deezer") ? 1 : 0;
            }
            {   // asking for the live version finds it
                const auto p = pickDeezerPreview (deezer, "Daft Punk", "One More Time (Live)");
                ok += (p.ok && p.url.endsWith ("live.mp3")) ? 1 : 0;
            }
            {   // accents don't matter; neither do (feat. ...) and " - Radio Edit"
                const auto p = pickDeezerPreview (deezer, "Beyonce", "Halo (feat. Somebody) - Radio Edit");
                ok += (p.ok && p.url.endsWith ("halo.mp3")) ? 1 : 0;
            }
            {   // wrong artist or another song: nothing
                const auto p1 = pickDeezerPreview (deezer, "Someone Else", "One More Time");
                const auto p2 = pickDeezerPreview (deezer, "Daft Punk", "Around the World");
                const auto p3 = pickDeezerPreview ("not json", "Daft Punk", "One More Time");
                ok += (! p1.ok && ! p2.ok && ! p3.ok) ? 1 : 0;
            }
            {
                const auto u = deezerSearchUrl ("Daft Punk", "One More Time", true);
                ok += (u.startsWith ("https://api.deezer.com/search?") && u.contains ("artist%3A%22Daft%20Punk%22%20track%3A%22One%20More%20Time%22")) ? 1 : 0;
                const auto w = detail::words (juce::String (juce::CharPointer_UTF8 ("Caf\xc3\xa9 (feat. X) [Remastered] - Radio Edit")));
                ok += (w.size() == 1 && w[0] == "cafe") ? 1 : 0;
            }
            {
                coach::Reference r;
                r.source = "spotify-preview";
                ok += (serviceFromKey (r.source) == Service::spotify && r.isPreview() && spotifyPageUrl (parseLink ("https://open.spotify.com/track/6rqhFgbbKwnb9MLmUQDhG6"))
                                                                                          == "https://open.spotify.com/track/6rqhFgbbKwnb9MLmUQDhG6"
                       && spotifyPageUrl (parseLink ("https://youtu.be/dQw4w9WgXcQ")).isEmpty()) ? 1 : 0;
            }
            check (ok == 11, "Previews: Spotify page / embed tags, Deezer match (version, artist, accents)", ok, 11, 0);
        }

        // ---- file analysis == direct analysis of the same samples ----
        const double fs = 44100.0;
        const int len = (int) (fs * 20.0);
        juce::AudioBuffer<float> song (2, len);
        juce::Random rng (7);
        for (int i = 0; i < len; ++i)
        {
            const double tt = i / fs;
            const double kick = (std::fmod (tt, 0.5) < 0.12) ? 0.5 * std::sin (2.0 * ml::pi * 55.0 * tt) * std::exp (-std::fmod (tt, 0.5) * 20.0) : 0.0;
            const double bass = 0.25 * std::sin (2.0 * ml::pi * 49.0 * tt);
            const double mid = 0.12 * std::sin (2.0 * ml::pi * 440.0 * tt) + 0.05 * (rng.nextFloat() * 2.0f - 1.0f);
            song.setSample (0, i, (float) (kick + bass + mid));
            song.setSample (1, i, (float) (kick + bass + 0.9 * mid + 0.03 * std::sin (2.0 * ml::pi * 3000.0 * tt)));
        }

        const auto wav = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("audiocolor_ref_test.wav");
        wav.deleteFile();
        {
            juce::StringPairArray meta;
            meta.set ("INAM", "Test Tune");
            meta.set ("IART", "Test Artist");
            juce::WavAudioFormat format;
            std::unique_ptr<juce::AudioFormatWriter> writer (format.createWriterFor (new juce::FileOutputStream (wav), fs, 2, 32, meta, 0));
            if (writer != nullptr)
                writer->writeFromAudioSampleBuffer (song, 0, len);
        }

        coach::ReferenceSession session;
        session.startFile (wav);
        for (int i = 0; i < 600 && session.isBusy(); ++i)
            juce::Thread::sleep (50);
        coach::ReferenceMetrics viaFile;
        juce::String why;
        const bool fileOk = session.getPhase() == coach::ReferenceSession::Phase::finished && session.getResult (viaFile, why);
        check (fileOk, "Files: 20 s WAV analysed to a valid reference", fileOk ? 1 : 0, 1, 0);
        if (! fileOk)
            std::printf ("      status: %s / %s\n", session.getStatus().toRawUTF8(), why.toRawUTF8());

        coach::ReferenceAnalyzer direct;
        direct.prepare (fs);
        direct.process (song.getReadPointer (0), song.getReadPointer (1), len);
        direct.flush();
        coach::ReferenceMetrics viaDirect;
        direct.result (viaDirect, why);

        near ("Files: mix LUFS identical to direct analysis", viaFile.mixLufs - viaDirect.mixLufs, 0.0, 0.01);
        near ("Files: bass vs mix identical to direct analysis", viaFile.bassToMix() - viaDirect.bassToMix(), 0.0, 0.01);
        near ("Files: true peak identical to direct analysis", viaFile.mixTruePeak - viaDirect.mixTruePeak, 0.0, 0.01);
        near ("Files: sub band identical to direct analysis", viaFile.sub - viaDirect.sub, 0.0, 0.01);
        const auto info = session.getFileInfo();
        near ("Files: duration read from the file (s)", info.seconds, 20.0, 0.001);
        check (info.title == "Test Tune" && info.artist == "Test Artist", "Files: title / artist read from the WAV tags",
               info.title == "Test Tune" ? 1 : 0, 1, 0);
        if (info.title != "Test Tune")
            std::printf ("      tags: '%s' / '%s'\n", info.title.toRawUTF8(), info.artist.toRawUTF8());

        // ---- the official preview, end to end, with the network answered here ----
        {
            juce::MemoryBlock audio; // the "preview": an MP3 when one is given (AUDIOCOLOR_TEST_MP3), else the WAV
            const auto mp3Path = juce::SystemStats::getEnvironmentVariable ("AUDIOCOLOR_TEST_MP3", {});
            const bool mp3 = mp3Path.isNotEmpty() && juce::File (mp3Path).existsAsFile();
            (mp3 ? juce::File (mp3Path) : wav).loadFileAsData (audio);
            juce::StringArray asked;
            auto& hook = coach::ReferenceSession::fetchHookForTesting();
            hook = [&] (const juce::String& url, juce::MemoryBlock& body)
            {
                asked.add (url);
                juce::String text;
                if (url == "https://open.spotify.com/track/6rqhFgbbKwnb9MLmUQDhG6")
                    text = R"(<meta property="og:title" content="Preview Song"/><meta name="music:musician_description" content="Page Artist"/>)"
                           R"(<meta property="og:audio" content="https://p.scdn.co/mp3-preview/test?cid=1"/><meta name="music:duration" content="201"/>)";
                else if (url.startsWith ("https://api.deezer.com/search?"))
                    text = R"json({"data":[{"title":"Some Song (Live)","title_short":"Some Song","duration":300,"preview":"https://cdnt-preview.dzcdn.net/live.mp3","artist":{"name":"Some Artist"}},)json"
                           R"json({"title":"Some Song","title_short":"Some Song","duration":215,"preview":"https://cdnt-preview.dzcdn.net/studio.mp3","artist":{"name":"Some Artist"}}]})json";
                else if (url == "https://p.scdn.co/mp3-preview/test?cid=1" || url == "https://cdnt-preview.dzcdn.net/studio.mp3")
                {
                    body = audio;
                    return true;
                }
                else
                    return false;
                body.replaceAll (text.toRawUTF8(), text.getNumBytesAsUTF8());
                return true;
            };
            auto runPreview = [&] (const juce::String& link, const juce::String& artist, const juce::String& title)
            {
                coach::ReferenceSession s;
                s.startPreview (coach::links::parseLink (link), artist, title);
                for (int i = 0; i < 400 && s.isBusy(); ++i)
                    juce::Thread::sleep (25);
                coach::ReferenceMetrics m;
                juce::String why;
                const bool ok = s.getPhase() == coach::ReferenceSession::Phase::finished && s.getResult (m, why);
                return std::make_tuple (ok, s.getFileInfo(), m, s.getStatus());
            };

            const auto [ok1, info1, m1, status1] = runPreview ("https://open.spotify.com/track/6rqhFgbbKwnb9MLmUQDhG6?si=x", {}, {});
            const bool spotifyOk = ok1 && info1.previewService == "Spotify" && info1.title == "Preview Song" && info1.artist == "Page Artist"
                                   && std::abs (info1.songSeconds - 201.0) < 0.01 && info1.seconds > 15.0;
            check (spotifyOk, mp3 ? "Previews: Spotify link -> page -> MP3 decoded in memory -> reference"
                                  : "Previews: Spotify link -> page -> audio decoded in memory -> reference", spotifyOk ? 1 : 0, 1, 0);
            if (! spotifyOk)
                std::printf ("      status: %s (%.1f s)\n", status1.toRawUTF8(), info1.seconds);
            if (mp3)
                std::printf ("      MP3 preview: %.2f s at %.0f Hz, mix %.1f LUFS, analysed in %.2f s\n", info1.seconds, info1.sampleRate,
                             m1.mixLufs, info1.analysisSeconds);
            else
                near ("Previews: same numbers as the file analysis", m1.mixLufs - viaFile.mixLufs, 0.0, 0.01);

            const auto [ok2, info2, m2, status2] = runPreview ("https://music.apple.com/us/album/x/1?i=2", "Some Artist", "Some Song");
            const bool deezerOk = ok2 && info2.previewService == "Deezer" && info2.title == "Some Song" && std::abs (info2.songSeconds - 215.0) < 0.01;
            check (deezerOk, "Previews: other services -> the studio recording found on Deezer", deezerOk ? 1 : 0, 1, 0);
            if (! deezerOk)
                std::printf ("      status: %s\n", status2.toRawUTF8());

            const auto [ok3, info3, m3, status3] = runPreview ({}, "Nobody", "No Such Song");
            const bool missingOk = ! ok3 && status3.contains ("No official preview");
            check (missingOk, "Previews: no match -> clear failure, nothing measured", missingOk ? 1 : 0, 1, 0);
            juce::ignoreUnused (m2, m3, info3);
            hook = nullptr;
        }
        wav.deleteFile();
    }

    // ---------------------------------------------------------------------------------------
    // Genre library: parses cleanly, covers the underground rap scenes, every profile is sane
    // ---------------------------------------------------------------------------------------
    std::printf ("\n-- genre library --\n");
    {
        const auto& lib = coach::GenreLibrary::get();
        for (auto& p : lib.problems())
            std::printf ("      problem: %s\n", p.toRawUTF8());
        check (lib.problems().isEmpty(), "Genres: library parses without problems", lib.problems().size(), 0, 0);

        int families = (int) lib.families().size(), groups = 0, most = 0, listed = 0;
        for (auto& f : lib.families())
        {
            groups += (int) f.groups.size();
            most = juce::jmax (most, (int) f.groups.size());
            listed += f.numEntries();
        }
        std::printf ("      %d genres in %d groups, %d families\n", (int) lib.entries().size(), groups, families);
        check (lib.entries().size() >= 500, "Genres: at least 500 genres and subgenres", (double) lib.entries().size(), 500, 0);
        check (families == 8, "Genres: grouped into 8 broad families", families, 8, 0);
        check (most <= 4 && groups <= 26, "Genres: a family has at most four big groups", most, 4, 0);
        check (listed == (int) lib.entries().size(), "Genres: every genre is listed in a family", listed, (double) lib.entries().size(), 0);
        {
            auto in = [&lib] (const char* genre, const char* family, const char* group, const char* style)
            {
                const auto* e = lib.find (genre);
                const bool ok = e != nullptr && e->family == family && e->group == group && e->style == style;
                if (! ok)
                    std::printf ("      %s is in %s\n", genre,
                                 e != nullptr ? (e->family + " > " + e->group + " > " + e->style).toRawUTF8() : "nothing");
                return ok;
            };
            juce::StringArray names;
            for (auto& f : lib.families())
                names.add (f.name);
            const bool ok = in ("Rage", "Hip-Hop & Rap", "Underground Rap", "Rage & Opium")
                            && in ("Plugg", "Hip-Hop & Rap", "Underground Rap", "Plugg")
                            && in ("UK drill", "Hip-Hop & Rap", "Trap, Drill & Phonk", "Drill")
                            && in ("Boom bap", "Hip-Hop & Rap", "Classic Hip-Hop", "Boom bap & golden age")
                            && in ("Hardcore punk", "Rock & Metal", "Punk & Hardcore", "Punk & hardcore")
                            && in ("Death metal", "Rock & Metal", "Metal", "Metal")
                            && in ("Deep house", "Electronic & Dance", "House", "House")
                            && in ("Vaporwave", "Electronic & Dance", "Chill, Ambient & Synthwave", "Vaporwave & internet")
                            && names.joinIntoString ("|") == "Hip-Hop & Rap|Electronic & Dance|Pop, R&B & Soul|Rock & Metal|Latin & Caribbean|"
                                                            "Africa & World|Jazz, Blues & Country|Classical & Soundtrack";
            check (ok, "Genres: rap under Hip-Hop & Rap, punk and metal under Rock & Metal", ok ? 1 : 0, 1, 0);
            if (! ok)
                std::printf ("      families: %s\n", names.joinIntoString (" | ").toRawUTF8());
        }
        {
            // the reader: names used again continue their group (also in another file), lines without a
            // heading, unknown archetypes, duplicates, styles that end up empty
            const auto t = coach::GenreLibrary::parse ({ "Loose | trap\nFAMILY: A\nGROUP: One\nSTYLE: S | trap | note\nX\nY | house\nSTYLE: Empty | trap\n",
                                                         "FAMILY: B\nGROUP: Two\nZ | nonsense\nW | trap\nFAMILY: A\nGROUP: One\nSTYLE: T | drill\nV\nx | trap\n" });
            const auto& f = t.families();
            const bool ok = f.size() == 3 && f[0].name == "Other" && f[1].name == "A" && f[1].groups.size() == 1
                            && f[1].groups[0].styles.size() == 2 && f[1].groups[0].styles[1].name == "T" && f[1].numEntries() == 3
                            && f[2].groups[0].styles.size() == 1 && f[2].numEntries() == 1
                            && t.find ("x")->archetype == "trap" && t.find ("y")->archetype == "house" && t.find ("v")->archetype == "drill"
                            && t.find ("w")->style == "Two" && t.find ("z") == nullptr && t.problems().size() == 2;
            check (ok, "Genres: the reader merges, inherits and reports", ok ? 1 : 0, 1, 0);
            if (! ok)
                std::printf ("      problems: %s\n", t.problems().joinIntoString ("; ").toRawUTF8());
        }

        const char* underground[] = { "Rage", "Opium sound", "Plugg", "PluggnB", "Dark plugg (DMV, evil plugg)",
                                      "Terror plugg (extremo, alarm plugg)", "Ambient plugg", "Hyperplugg", "#chugg (Mexico)",
                                      "Jerk", "UK underground (UK Ug)", "Vampjerk", "Lowend (Milwaukee)", "2k13 hood EDM",
                                      "Sigilkore", "HexD", "Surge", "Crushed trap", "Krushclub", "Sextrance", "Digicore",
                                      "Sleazepop", "Cloud rap", "Drain (Drain Gang)", "Emo rap", "Phonk", "Drift phonk",
                                      "Chicago drill", "UK drill", "Sexy drill", "Bronx sample drill", "Tread", "DMV rap",
                                      "Detroit street rap", "Trap metal", "Abstract hip-hop (sLUms, NY)", "Drumless rap" };
        juce::StringArray missing;
        for (auto* g : underground)
            if (lib.find (g) == nullptr)
                missing.add (g);
        if (! missing.isEmpty())
            std::printf ("      missing: %s\n", missing.joinIntoString (", ").toRawUTF8());
        check (missing.isEmpty(), "Genres: every underground rap scene present", missing.size(), 0, 0);
        check (lib.find ("plugg") == lib.find ("Plugg"), "Genres: lookup ignores case", 1, 1, 0);

        bool oldKeys = true;
        for (auto& p : coach::builtInProfiles())
            oldKeys = oldKeys && coach::findGenre (p.name) != nullptr;
        check (oldKeys, "Genres: the 13 original preset names still resolve (old sessions)", oldKeys ? 1 : 0, 1, 0);

        int bad = 0, withRefs = 0, refsInTip = 0;
        juce::String firstBad;
        for (auto& e : lib.entries())
        {
            const auto& b = e.profile.bass;
            const bool ok = b.mixLufs.lo < b.mixLufs.hi && b.mixLufs.hi <= -2.0 && b.bassToMix.lo < b.bassToMix.hi
                            && b.bassToMix.hi <= -0.05 && e.profile.crest.lo >= 1.0 && e.profile.crest.lo < e.profile.crest.hi
                            && e.profile.sub.lo < e.profile.sub.hi && e.profile.tip.isNotEmpty() && e.profile.name == e.name;
            if (! ok && firstBad.isEmpty())
                firstBad = e.name;
            bad += ok ? 0 : 1;
            if (e.refs.isNotEmpty())
            {
                ++withRefs;
                refsInTip += e.profile.tip.contains ("Reference artists: " + e.refs) ? 1 : 0;
            }
        }
        if (bad > 0)
            std::printf ("      first bad profile: %s\n", firstBad.toRawUTF8());
        check (bad == 0, "Genres: every profile has valid, ordered target ranges", bad, 0, 0);
        check (refsInTip == withRefs && withRefs > 200, "Genres: reference artists reach the coach's genre note",
               refsInTip, withRefs, 0);

        // offsets move the archetype as documented
        const auto* plugg = lib.find ("Plugg");
        const auto* terror = lib.find ("Terror plugg (extremo, alarm plugg)");
        if (plugg != nullptr && terror != nullptr)
        {
            near ("Genres: terror plugg is 2 LU louder than plugg", terror->profile.bass.mixLufs.hi - plugg->profile.bass.mixLufs.hi, 2.0, 1e-9);
            near ("Genres: terror plugg's low end is 1.5 dB more squashed", terror->profile.bass.crest.lo - plugg->profile.bass.crest.lo, -1.5, 1e-9);
        }
        const auto t = coach::resolveTarget ("preset:Sexy drill", coach::ReferenceLibrary());
        check (t.profile.name == "Sexy drill", "Genres: coach target 'preset:Sexy drill' resolves", t.profile.name == "Sexy drill" ? 1 : 0, 1, 0);
    }


    // ---------------------------------------------------------------------------------------
    // Bass hardness: the energy / loudness model against the real meter, the genre table, ranking
    // ---------------------------------------------------------------------------------------
    std::printf ("\n-- bass hardness --\n");
    {
        const auto& table = coach::genreHardnessTable();
        check (table.size() == coach::GenreLibrary::get().entries().size(), "Hardness: every genre of the library is on the scales",
               (double) table.size(), (double) coach::GenreLibrary::get().entries().size(), 0);
        int below = 0;
        double minGap = 1.0e9, maxGap = -1.0e9;
        for (auto& g : table)
        {
            const double gap = g.energyMid - g.loudnessMid;
            below += gap < 0.0 ? 1 : 0;
            minGap = juce::jmin (minGap, gap);
            maxGap = juce::jmax (maxGap, gap);
        }
        std::printf ("      energy - loudness gap over all genres: %.2f .. %.2f dB\n", minGap, maxGap);
        check (below == 0, "Hardness: energy share >= loudness share for every genre", below, 0, 0);

        // synthesize the model's spectrum (one sine per model step, random phases) and measure it with
        // the plugin's bass impact meter: energy - loudness from the meter must match the model
        const auto* trap = coach::findGenre ("Hip-Hop / Trap");
        check (trap != nullptr, "Hardness: the Hip-Hop / Trap preset exists", trap != nullptr ? 1 : 0, 1, 0);
        if (trap != nullptr)
        {
            const double modelGap = coach::energyLoudnessGapDb (*trap);
            constexpr double fs = 48000.0;
            const int len = (int) (8.0 * fs);
            std::vector<float> sig ((size_t) len, 0.0f);
            const double sub = 0.5 * (trap->sub.lo + trap->sub.hi), low = 0.5 * (trap->lowBass.lo + trap->lowBass.hi);
            const double up = 0.5 * (trap->upperBass.lo + trap->upperBass.hi), lm = 0.5 * (trap->lowMid.lo + trap->lowMid.hi);
            const double edges[] = { 20, 30, 60, 120, 250, 500, 1000, 2000, 4000, 8000, 16000, 20000 };
            const double level[] = { sub - 12.0, sub, low, up, lm, 0.0, 0.0, -3.0, -6.0, -10.0, -14.0 };
            juce::Random rng (1234);
            std::vector<double> acc ((size_t) len, 0.0);
            for (int b = 0; b < 11; ++b)
            {
                const double octaves = std::log2 (edges[b + 1] / edges[b]);
                const int steps = juce::jmax (2, (int) std::lround (octaves * 48));
                const double power = std::pow (10.0, level[b] / 10.0) * octaves / steps; // per sine
                const double amp = std::sqrt (2.0 * power) * 0.02;
                for (int k = 0; k < steps; ++k)
                {
                    const double f = edges[b] * std::pow (edges[b + 1] / edges[b], (k + 0.5) / steps);
                    std::complex<double> z = std::polar (amp, rng.nextDouble() * juce::MathConstants<double>::twoPi);
                    const auto rot = std::polar (1.0, juce::MathConstants<double>::twoPi * f / fs);
                    for (int i = 0; i < len; ++i)
                    {
                        acc[(size_t) i] += z.imag();
                        z *= rot;
                    }
                }
            }
            for (int i = 0; i < len; ++i)
                sig[(size_t) i] = (float) acc[(size_t) i];

            ml::BassImpactMeter meter;
            meter.prepare (fs);
            meter.process (sig.data(), sig.data(), len);
            const auto v = meter.getSnapshot().integrated;
            const double measuredGap = v.rmsVsMixDb() - v.bassToMixLu();
            std::printf ("      Trap: model gap %.2f dB, meter gap %.2f dB (bass vs mix %.2f LU, energy %.2f dB)\n",
                         modelGap, measuredGap, v.bassToMixLu(), v.rmsVsMixDb());
            near ("Hardness: model energy-loudness gap = meter on the model spectrum (dB)", measuredGap - modelGap, 0.0, 0.25);
            check (modelGap > 0.8 && modelGap < 4.0, "Hardness: trap carries more energy than loudness below 120 Hz (dB)", modelGap, 2.0, 1.2);
        }

        coach::Hardness heavy { -0.8, -1.2 }, light { -15.0, -15.5 };
        const auto rh = coach::rank (heavy), rl = coach::rank (light);
        check (rh.loudnessPercentile >= 95.0 && rh.energyPercentile >= 95.0, "Hardness: a bass-only mix is heavier than ~all genres",
               rh.loudnessPercentile, 100.0, 5.0);
        check (rl.loudnessPercentile <= 5.0 && rl.energyPercentile <= 5.0, "Hardness: a bass-less mix is lighter than ~all genres",
               rl.loudnessPercentile, 0.0, 5.0);
        check (coach::hardnessWord (-1.0) == "extreme" && coach::hardnessWord (-12.0) == "very light",
               "Hardness: strength words at both ends", 1, 1, 0);
        if (const auto* e = coach::GenreLibrary::get().find ("Rage"))
        {
            const auto gh = coach::hardnessOf (e->profile, e);
            const auto r = coach::rank ({ gh.energyMid, gh.loudnessMid }, 3);
            const bool hit = r.nearest.size() == 3 && std::abs (r.nearest[0]->energyMid - gh.energyMid) < 1.0e-9
                             && std::abs (r.nearest[0]->loudnessMid - gh.loudnessMid) < 1.0e-9;
            check (hit, "Hardness: a genre's own centre ranks it (or a twin) closest", hit ? 1 : 0, 1, 0);
        }
    }

    // ---------------------------------------------------------------------------------------
    // Room / gear tips
    // ---------------------------------------------------------------------------------------
    std::printf ("\n-- room and gear tips --\n");
    if (const auto* trap = coach::findGenre ("Hip-Hop / Trap"))
    {
        coach::Metrics band;
        band.valid = true;
        band.sub = trap->sub.hi + 4.0;
        band.lowBass = 0.5 * (trap->lowBass.lo + trap->lowBass.hi);
        band.upperBass = 0.5 * (trap->upperBass.lo + trap->upperBass.hi);
        band.lowMid = 0.5 * (trap->lowMid.lo + trap->lowMid.hi);
        ml::BassImpactSnapshot::Values v;

        int laptop = -1;
        for (size_t i = 0; i < coach::gearList().size(); ++i)
            if (juce::String (coach::gearList()[i].name).startsWith ("Laptop"))
                laptop = (int) i;
        const auto tips = coach::roomTips (laptop, band, v, *trap, 1.0, false);
        bool subProblem = false, seatTip = false;
        for (auto& t : tips)
        {
            subProblem = subProblem || (t.level == coach::Finding::problem && t.title.startsWith ("Sub +"));
            seatTip = seatTip || t.title.startsWith ("Fix the seat");
        }
        check (subProblem, "Tips: laptop + too much sub -> overcompensation problem", subProblem ? 1 : 0, 1, 0);
        check (seatTip, "Tips: speakers get the room / seat technique", seatTip ? 1 : 0, 1, 0);

        int closedPhones = -1;
        for (size_t i = 0; i < coach::gearList().size(); ++i)
            if (juce::String (coach::gearList()[i].name).startsWith ("Closed"))
                closedPhones = (int) i;
        const auto phoneTips = coach::roomTips (closedPhones, band, v, *trap, 0.5, false);
        bool seat = false, mono = false;
        for (auto& t : phoneTips)
        {
            seat = seat || t.title.startsWith ("Fix the seat");
            mono = mono || t.title == "Low end isn't mono";
        }
        check (! seat && mono, "Tips: headphones skip the room advice, wide low end flagged", (! seat && mono) ? 1 : 0, 1, 0);
        check (coach::roomTips (0, band, v, *trap, 1.0, false).front().title == "Pick what you listen on",
               "Tips: no gear chosen -> asks for it first", 1, 1, 0);
    }

    // ---------------------------------------------------------------------------------------
    // A/B reference player: file rate -> session rate, levels, modes, measurement
    // ---------------------------------------------------------------------------------------
    std::printf ("\n-- A/B reference player --\n");
    {
        constexpr double fileRate = 44100.0, sessionRate = 48000.0;
        const int fileLen = (int) (4.0 * fileRate);
        juce::AudioBuffer<float> tone (2, fileLen);
        for (int i = 0; i < fileLen; ++i)
        {
            const float x = 0.5f * (float) std::sin (juce::MathConstants<double>::twoPi * 1000.0 * i / fileRate);
            tone.setSample (0, i, x);
            tone.setSample (1, i, x);
        }
        const auto wav = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("audiocolor_ab_test.wav");
        wav.deleteFile();
        {
            juce::WavAudioFormat format;
            std::unique_ptr<juce::AudioFormatWriter> writer (format.createWriterFor (new juce::FileOutputStream (wav), fileRate, 2, 24, {}, 0));
            writer->writeFromAudioSampleBuffer (tone, 0, fileLen);
        }

        coach::ReferencePlayer player;
        player.prepare (sessionRate);
        player.load (wav);
        for (int i = 0; i < 400 && player.isLoading(); ++i)
            juce::Thread::sleep (25);
        const auto track = player.getTrack();
        check (track != nullptr && ! track->metricsValid, "A/B: 4 s WAV loads (bass statistics need 8 s)", track != nullptr ? 1 : 0, 1, 0);
        if (track != nullptr)
        {
            near ("A/B: file loudness (-6 dBFS 1 kHz sine, stereo) LUFS", track->lufs, -6.02, 0.05);

            const int block = 480;
            std::vector<float> l ((size_t) sessionRate * 2), r ((size_t) sessionRate * 2);
            coach::ReferencePlayer::Host host; // unknown transport
            int done = 0;
            while (done < (int) l.size())
            {
                player.render (l.data() + done, r.data() + done, block, host, done == 0);
                done += block;
            }
            check (player.hasTrack(), "A/B: the audio thread picked up the track", player.hasTrack() ? 1 : 0, 1, 0);

            // tone level and purity after the fade-in (Goertzel at 1 kHz over 1 s)
            const int a0 = (int) (0.5 * sessionRate), n = (int) sessionRate;
            std::complex<double> acc;
            double energy = 0.0;
            for (int i = 0; i < n; ++i)
            {
                acc += (double) l[(size_t) (a0 + i)] * std::polar (1.0, -juce::MathConstants<double>::twoPi * 1000.0 * i / sessionRate);
                energy += (double) l[(size_t) (a0 + i)] * l[(size_t) (a0 + i)];
            }
            const double toneAmp = 2.0 * std::abs (acc) / n;
            const double toneMs = toneAmp * toneAmp / 2.0, totalMs = energy / n;
            const double residualDb = 10.0 * std::log10 (juce::jmax (1.0e-30, totalMs - toneMs) / toneMs);
            near ("A/B: 1 kHz tone level kept through 44.1 -> 48 kHz (dB)", 20.0 * std::log10 (toneAmp / 0.5), 0.0, 0.02);
            check (residualDb < -80.0, "A/B: resampling distortion + aliasing (dB) < -80", residualDb, -80.0, 0.0);

            // period check: zero crossings over 1 s -> frequency
            int crossings = 0;
            for (int i = a0 + 1; i < a0 + n; ++i)
                crossings += (l[(size_t) i - 1] < 0.0f && l[(size_t) i] >= 0.0f) ? 1 : 0;
            near ("A/B: pitch preserved (rising zero crossings per second)", crossings, 1000.0, 1.0);

            // FREE plays on whatever the DAW does; SYNC follows the timeline and is silent when stopped
            player.setMode (coach::ReferencePlayer::modeFree);
            coach::ReferencePlayer::Host stopped;
            stopped.known = true;
            stopped.playing = false;
            const double before = player.getPositionSeconds();
            player.render (l.data(), r.data(), block, stopped, false);
            near ("A/B: FREE advances with the DAW stopped (s)", player.getPositionSeconds() - before, block / sessionRate, 1.0e-6);

            player.setMode (coach::ReferencePlayer::modeSync);
            coach::ReferencePlayer::Host playing;
            playing.known = true;
            playing.playing = true;
            playing.timeInSamples = (juce::int64) (1.5 * sessionRate);
            player.render (l.data(), r.data(), block, playing, false);
            near ("A/B: SYNC jumps to the DAW's playhead (s)", player.getPositionSeconds(), 1.5 + block / sessionRate, 1.0e-6);
            player.render (l.data(), r.data(), block, stopped, false);
            float peak = 0.0f;
            for (int i = 0; i < block; ++i)
                peak = juce::jmax (peak, std::abs (l[(size_t) i]));
            check (peak == 0.0f, "A/B: SYNC is silent while the DAW is stopped", peak, 0.0, 0.0);

            player.setCue (2.0);
            player.render (l.data(), r.data(), block, playing, false);
            near ("A/B: SYNC + cue: project time + cue point (s)", player.getPositionSeconds(), 3.5 + block / sessionRate, 1.0e-6);

            player.setMode (coach::ReferencePlayer::modeCue);
            player.setCue (0.25);
            player.render (l.data(), r.data(), block, host, true);
            near ("A/B: CUE restarts at the cue point on B (s)", player.getPositionSeconds(), 0.25 + block * fileRate / sessionRate / fileRate, 1.0e-6);

            player.unload();
            player.render (l.data(), r.data(), block, host, false);
            player.collectGarbage();
            check (! player.hasTrack() && player.getTrack() == nullptr, "A/B: eject releases the track", player.hasTrack() ? 1 : 0, 0, 0);
        }
        wav.deleteFile();
    }

    // ---------------------------------------------------------------------------------------
    // System & security report
    // ---------------------------------------------------------------------------------------
    std::printf ("\n-- system & security --\n");
    {
        const auto here = sys::thisBuild();
        const auto hereText = sys::reportText (here, "UTILITYZER 1.0.0 by AudioColor");
#if JUCE_WINDOWS
        check (here.windows && hereText.contains ("TPM 2.0: supported"), "Security: this Windows build states what it supports", here.windows ? 1 : 0, 1, 0);
#else
        check (! here.windows && hereText.contains ("Windows features") && hereText.contains ("Kernel drivers: none"),
               "Security: non-Windows report explains TPM / HVCI are Windows features", here.windows ? 0 : 1, 1, 0);
#endif
        const auto text = sys::reportText (sys::exampleWindowsBuild(), "UTILITYZER 1.0.0 by AudioColor");
        const bool ok = text.contains ("TPM 2.0: supported") && text.contains ("Memory integrity (Core isolation): supported")
                        && text.contains ("Kernel drivers: none") && text.contains ("Control Flow Guard: yes");
        check (ok, "Security: Windows report lists TPM, memory integrity, no drivers, the mitigations", ok ? 1 : 0, 1, 0);
    }

    // ---------------------------------------------------------------------------------------
    // Scale analyzer: synthetic progressions in known keys
    // ---------------------------------------------------------------------------------------
    std::printf ("\n-- scale analyzer --\n");
    {
        constexpr double fs = 48000.0;
        struct Note { double start, dur; int midi; double amp; };
        // piano-like tones: 6 harmonics at 1/h, plucked decay; `cents` detunes everything
        auto render = [&] (const std::vector<Note>& notes, double seconds, double cents)
        {
            std::vector<float> x ((size_t) (fs * seconds), 0.0f);
            for (const auto& nt : notes)
            {
                const double f0 = 440.0 * std::pow (2.0, (nt.midi - 69 + cents / 100.0) / 12.0);
                const auto i0 = (size_t) (nt.start * fs), len = (size_t) (nt.dur * fs);
                for (size_t i = 0; i < len && i0 + i < x.size(); ++i)
                {
                    const double t = (double) i / fs;
                    const double env = std::exp (-t * 2.2) * std::min (1.0, t * 200.0) * std::min (1.0, (nt.dur - t) * 50.0);
                    double v = 0.0;
                    for (int h = 1; h <= 6; ++h)
                        if (f0 * h < 0.45 * fs)
                            v += std::sin (2.0 * juce::MathConstants<double>::pi * f0 * h * t) / h;
                    x[i0 + i] += (float) (nt.amp * env * v);
                }
            }
            return x;
        };
        // chords (root position + bass an octave or two down), one per second, looped
        auto progression = [&] (std::initializer_list<std::vector<int>> chords, int loops, std::initializer_list<int> melody = {})
        {
            std::vector<Note> notes;
            double t = 0.0;
            for (int l = 0; l < loops; ++l)
                for (const auto& ch : chords)
                {
                    for (size_t i = 0; i < ch.size(); ++i)
                        notes.push_back ({ t, 1.0, ch[i], i == 0 ? 0.30 : 0.16 });
                    t += 1.0;
                }
            double mt = 0.0;
            for (int l = 0; l < loops; ++l)
                for (int m : melody)
                {
                    notes.push_back ({ mt, 0.25, m, 0.10 });
                    mt += 0.25;
                }
            return std::make_pair (notes, t);
        };
        auto analyse = [&] (const std::vector<float>& x)
        {
            ml::KeyDetector kd;
            kd.prepare (fs);
            for (size_t pos = 0; pos < x.size(); pos += 512)
            {
                const int n = (int) std::min ((size_t) 512, x.size() - pos);
                kd.process (x.data() + pos, nullptr, n);
            }
            return kd.getSnapshot();
        };
        auto expectKey = [&] (const char* what, const std::vector<float>& x, int tonic, bool minor, const char* scale)
        {
            const auto snap = analyse (x);
            const auto r = ml::KeyFinder::analyse (snap.wholeSong, snap.bassWhole);
            const juce::String got = ml::KeyFinder::keyName (r.tonic, r.minor) + " / "
                                     + ml::KeyFinder::scales()[(size_t) r.scale].name;
            if (std::getenv ("KEY_DEBUG") != nullptr)
            {
                std::printf ("   chroma:");
                for (int k = 0; k < 12; ++k)
                    std::printf (" %s %.3f", ml::KeyFinder::noteName (k, false).toRawUTF8(), snap.wholeSong[(size_t) k]);
                std::printf ("\n   bass:  ");
                for (int k = 0; k < 12; ++k)
                    std::printf (" %s %.3f", ml::KeyFinder::noteName (k, false).toRawUTF8(), snap.bassWhole[(size_t) k]);
                std::printf ("\n   alt %s %.2f\n", ml::KeyFinder::keyName (r.altTonic, r.altMinor).toRawUTF8(), r.altScore);
            }
            const bool ok = r.valid && r.tonic == tonic && r.minor == minor
                            && (scale == nullptr || juce::String (ml::KeyFinder::scales()[(size_t) r.scale].name) == scale);
            check (ok, (juce::String ("Key: ") + what + " -> " + got + juce::String::formatted (" (key r %.2f, scale fit %.2f)", r.score, r.scaleFit)).toRawUTF8(),
                   ok ? 1 : 0, 1, 0);
            return snap;
        };

        // C major: I IV V I (bass C2/F2/G2/C2)
        {
            auto [notes, len] = progression ({ { 36, 60, 64, 67 }, { 41, 57, 60, 65 }, { 43, 55, 59, 62 }, { 36, 60, 64, 67 } }, 4,
                                             { 72, 74, 76, 77, 79, 77, 76, 74 });
            expectKey ("C major I-IV-V-I", render (notes, len + 1.0, 0.0), 0, false, "Major");
            // with hats-like noise bursts on every eighth and a noise floor: still C major
            {
                auto x = render (notes, len + 1.0, 0.0);
                juce::Random rng (7);
                for (size_t i = 0; i < x.size(); ++i)
                {
                    const double t = std::fmod ((double) i / fs, 0.25);
                    x[i] += (float) ((rng.nextFloat() * 2.0f - 1.0f) * (0.02 + 0.25 * std::exp (-t * 60.0)));
                }
                expectKey ("C major with noise and hats", x, 0, false, nullptr);
            }
            // the same song tuned 30 cents sharp: same key, tuning read back
            const auto snap = expectKey ("C major, tuned +30 cents", render (notes, len + 1.0, 30.0), 0, false, "Major");
            near ("Key: tuning estimate (+30 cents)", snap.tuningCents, 30.0, 4.0);
        }
        // A minor with the raised 7th in the V chord (E major) and melody: harmonic minor
        {
            auto [notes, len] = progression ({ { 45, 57, 60, 64 }, { 38, 62, 65, 69 }, { 40, 56, 59, 64 }, { 45, 57, 60, 64 } }, 4,
                                             { 69, 71, 72, 74, 76, 77, 80, 81 });
            expectKey ("A minor i-iv-V-i, G# leading tone", render (notes, len + 1.0, 0.0), 9, true, "Harmonic minor");
        }
        // F# minor, trap-style: i VI VII over a low 808 root, natural minor melody
        {
            auto [notes, len] = progression ({ { 30, 54, 57, 61 }, { 26, 50, 54, 57 }, { 28, 52, 56, 59 }, { 30, 54, 57, 61 } }, 4,
                                             { 66, 68, 69, 71, 73, 74, 76, 73 });
            expectKey ("F# minor i-VI-VII (808 roots)", render (notes, len + 1.0, 0.0), 6, true, "Natural minor");
        }
        // D Dorian: Dm7 Dm7 G Dm7 (the B natural is the Dorian colour)
        {
            auto [notes, len] = progression ({ { 38, 62, 65, 69, 72 }, { 38, 62, 65, 69, 72 }, { 43, 55, 59, 62, 67 }, { 38, 62, 65, 69, 72 } }, 4,
                                             { 62, 64, 65, 67, 69, 71, 72, 69 });
            expectKey ("D Dorian Dm7-Dm7-G-Dm7", render (notes, len + 1.0, 0.0), 2, true, "Dorian");
        }
        // A minor pentatonic riff over an A bass: only A C D E G
        {
            std::vector<Note> notes;
            const int riff[8] = { 69, 72, 74, 76, 79, 76, 74, 72 };
            for (int bar = 0; bar < 8; ++bar)
            {
                notes.push_back ({ bar * 2.0, 2.0, bar % 4 == 2 ? 38 : 33, 0.30 }); // A1 / D2 bass
                for (int i = 0; i < 8; ++i)
                    notes.push_back ({ bar * 2.0 + i * 0.25, 0.25, riff[i] - 12, 0.22 });
            }
            expectKey ("A minor pentatonic riff", render (notes, 17.0, 0.0), 9, true, "Minor pentatonic");
        }
        // silence: no key
        {
            std::vector<float> quiet ((size_t) (fs * 3.0), 0.0f);
            const auto snap = analyse (quiet);
            check (! ml::KeyFinder::analyse (snap.wholeSong).valid && snap.frames == 0, "Key: silence gives no key", 1, 1, 0);
        }
        // spelling
        check (ml::KeyFinder::keyName (3, true) == "Eb minor" && ml::KeyFinder::keyName (6, false) == "F# major"
                   && ml::KeyFinder::scaleNotes (10, 0, true).joinIntoString (" ") == "Bb C D Eb F G A",
               "Key: names spelled by key signature (Eb minor, F# major, Bb major scale)", 1, 1, 0);
        {
            auto notes = [] (int tonic, const char* scale, bool flats)
            {
                const auto& t = ml::KeyFinder::scales();
                for (size_t i = 0; i < t.size(); ++i)
                    if (juce::String (t[i].name) == scale)
                        return ml::KeyFinder::scaleNotes (tonic, (int) i, flats).joinIntoString (" ");
                return juce::String();
            };
            const juce::String got[] = { notes (9, "Phrygian", false), notes (9, "Harmonic minor", false), notes (4, "Phrygian dominant", false),
                                         notes (9, "Blues", false), notes (9, "Minor pentatonic", false), notes (10, "Harmonic minor", true),
                                         notes (8, "Harmonic minor", false), notes (5, "Lydian", true) };
            const juce::String want[] = { "A Bb C D E F G", "A B C D E F G#", "E F G# A B C D", "A C D Eb E G", "A C D E G",
                                          "Bb C Db Eb F Gb A", "G# A# B C# D# E F##", "F G A B C D E" };
            int ok = 0;
            for (int i = 0; i < 8; ++i)
            {
                ok += got[i] == want[i] ? 1 : 0;
                if (got[i] != want[i])
                    std::printf ("      spelled '%s', expected '%s'\n", got[i].toRawUTF8(), want[i].toRawUTF8());
            }
            check (ok == 8, "Key: scales spelled one letter per degree (A Phrygian has Bb, A blues has Eb)", ok, 8, 0);
        }
    }

    // ---------------------------------------------------------------------------------------
    // 1.5.2 review: every check below failed before its fix
    // ---------------------------------------------------------------------------------------
    std::printf ("\n-- 1.5.2 review --\n");
    {
        // ---- typed values in the host's own parameter fields (and the preview's text boxes) ----
        near ("Typed bit depth '' (empty) -> 16 bit, not 1 bit (full-scale noise)", ml::PreviewBits::parse (""), 16.0, 0.0);
        near ("Typed bit depth '13,5' (decimal comma) -> 13.5, not 32", ml::PreviewBits::parse ("13,5"), 13.5, 1.0e-9);
        near ("Typed bit depth '24-bit' -> 24", ml::PreviewBits::parse ("24-bit"), 24.0, 0.0);
        near ("Typed rate '44,1 kHz' -> 44100, not 44000", ml::PreviewRates::parse ("44,1 kHz"), 44100.0, 1.0e-6);
        near ("Typed rate '44,100' (thousands) -> 44100", ml::PreviewRates::parse ("44,100"), 44100.0, 1.0e-6);
        near ("Typed rate 'abc' -> 44.1 kHz default, not 1 Hz", ml::PreviewRates::parse ("abc"), 44100.0, 0.0);
        near ("Typed rate '0,5 khz' -> 500", ml::PreviewRates::parse ("0,5 khz"), 500.0, 1.0e-9);
    }
    if (juce::SystemStats::getEnvironmentVariable ("AUDIOCOLOR_SKIP_STALL_TEST", {}).isEmpty())
    {
        // ---- a stalled server: cancelling a preview (or closing the plug-in during a link lookup)
        //      must not wait for it - the thread used to be killed by force after 6 s ----
        juce::StreamingSocket server;
        const bool listening = server.createListener (0, "127.0.0.1");
        const int port = server.getBoundPort();
        std::atomic<bool> quit { false };
        std::vector<std::unique_ptr<juce::StreamingSocket>> held; // accepted, never answered
        std::thread acceptor ([&]
        {
            while (! quit.load())
                if (server.waitUntilReady (true, 50) == 1)
                    if (auto* c = server.waitForNextConnection())
                        held.emplace_back (c);
        });
       #if JUCE_WINDOWS
        _putenv_s ("no_proxy", "127.0.0.1,localhost");
        _putenv_s ("NO_PROXY", "127.0.0.1,localhost");
       #else
        setenv ("no_proxy", "127.0.0.1,localhost", 1);
        setenv ("NO_PROXY", "127.0.0.1,localhost", 1);
       #endif
        coach::ReferenceSession::urlRewriteForTesting() = [port] (const juce::String&)
        {
            return "http://127.0.0.1:" + juce::String (port) + "/stalled";
        };
        auto session = std::make_unique<coach::ReferenceSession>();
        const auto link = coach::links::parseLink ("https://open.spotify.com/track/6rqhFgbbKwnb9MLmUQDhG6");
        session->startPreview (link, "Artist", "Title");
        juce::Thread::sleep (500);
        double t0 = juce::Time::getMillisecondCounterHiRes();
        session->stop();
        const double stopSeconds = (juce::Time::getMillisecondCounterHiRes() - t0) * 0.001;
        session->lookUp (link);
        juce::Thread::sleep (500);
        t0 = juce::Time::getMillisecondCounterHiRes();
        session.reset();
        const double closeSeconds = (juce::Time::getMillisecondCounterHiRes() - t0) * 0.001;
        coach::ReferenceSession::urlRewriteForTesting() = nullptr;
        quit.store (true);
        acceptor.join();
        check (listening && stopSeconds < 2.0, "Stalled server: cancelling a preview returns within a second or so (s)", stopSeconds, 0.0, 2.0);
        check (listening && closeSeconds < 2.0, "Stalled server: closing during a link lookup returns within a second or so (s)", closeSeconds, 0.0, 2.0);
    }
    {
        // ---- A/B: a 7-minute 96 kHz file is refused - the message must say the real limit ----
        const auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("ac_long96.wav");
        {
            // a WAV header announcing 7 minutes of 96 kHz stereo (the data itself is short)
            juce::MemoryOutputStream h;
            const juce::uint32 frames = 96000u * 420u, bytes = frames * 4u;
            h.write ("RIFF", 4); h.writeInt ((int) (36 + bytes)); h.write ("WAVEfmt ", 8);
            h.writeInt (16); h.writeShort (1); h.writeShort (2); h.writeInt (96000); h.writeInt (96000 * 4);
            h.writeShort (4); h.writeShort (16); h.write ("data", 4); h.writeInt ((int) bytes);
            for (int i = 0; i < 4096; ++i) h.writeShort (0);
            f.replaceWithData (h.getData(), h.getDataSize());
        }
        coach::ReferencePlayer player;
        player.prepare (48000.0);
        player.load (f);
        for (int i = 0; i < 200 && player.isLoading(); ++i)
            juce::Thread::sleep (10);
        const auto status = player.getStatus();
        const bool ok = ! player.hasTrack() && status.contains ("96 kHz") && status.contains ("6.9");
        std::printf ("      status: %s\n", status.toRawUTF8());
        check (ok, "A/B: a 7-minute 96 kHz file is refused with its real limit (6.9 minutes at 96 kHz)", ok ? 1 : 0, 1, 0);
        f.deleteFile();
    }

    {
        // ---- the preview address in a Spotify page: found and cut at the right character, and in one
        //      pass - indexing the text character by character from the start made a long tail after the
        //      address quadratic (minutes for a few MB, on a thread nothing could cancel) ----
        using coach::links::findPreviewUrl;
        const juce::String url = "https://p.scdn.co/mp3-preview/abc123?cid=x";
        const bool cut = findPreviewUrl ("<x>\"audioPreview\":{\"url\":\"" + url + "\"}</x>") == url
                         && findPreviewUrl ("src='" + url + "' ") == url && findPreviewUrl ("no address here").isEmpty()
                         && findPreviewUrl (url) == url;
        juce::String tail;
        tail.preallocateBytes (3 << 20);
        for (int i = 0; i < (3 << 20) / 64; ++i)
            tail << "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789ab";
        const juce::String page = "<html><body>" + juce::String::repeatedString ("<p>text</p>", 1000) + "https://p.scdn.co/mp3-preview/" + tail;
        const double t0 = juce::Time::getMillisecondCounterHiRes();
        const auto found = findPreviewUrl (page);
        const double ms = juce::Time::getMillisecondCounterHiRes() - t0;
        check (cut && found.length() > (3 << 20), "Preview address: found and cut right in a page", cut ? 1 : 0, 1, 0);
        check (ms < 1000.0, "Preview address: a 3 MB tail after it takes one pass (ms)", ms, 0, 1000);
    }

    {
        // ---- the reference library file can't be read (a hand edit broke the XML): adding a song must
        //      not wipe the songs in it - the unreadable file is kept beside the new library ----
        const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("ac_lib_test");
        dir.deleteRecursively();
        dir.createDirectory();
        const auto libFile = dir.getChildFile ("References.xml");
        const juce::String broken = "<?xml version=\"1.0\"?>\n<AudioColorReferences version=\"2\">\n"
                                    "  <Reference id=\"a1\" name=\"My Favourite & Best\" tag=\"Trap\"/>\n"; // & unescaped, no end tag
        libFile.replaceWithData (broken.toRawUTF8(), broken.getNumBytesAsUTF8());
        coach::ReferenceLibrary::fileOverride() = libFile;
        coach::ReferenceLibrary lib;
        lib.load();
        const bool loadedNothing = lib.getAll().empty();
        coach::Reference r;
        r.name = "New Song";
        r.tag = "Trap";
        lib.add (r);
        const bool saved = lib.save();
        auto kept = dir.findChildFiles (juce::File::findFiles, false, "References (unreadable*.xml");
        const bool backupOk = kept.size() == 1 && kept[0].loadFileAsString() == broken;
        coach::ReferenceLibrary again;
        again.load();
        const bool newOk = again.getAll().size() == 1 && again.getAll()[0].name == "New Song";
        coach::ReferenceLibrary::fileOverride() = juce::File();
        dir.deleteRecursively();
        if (! (loadedNothing && saved && backupOk && newOk))
            std::printf ("      loaded nothing %d, saved %d, backup %d (%d files), new library %d\n", (int) loadedNothing, (int) saved,
                         (int) backupOk, kept.size(), (int) newOk);
        check (loadedNothing && saved && backupOk && newOk, "Library: an unreadable References.xml is kept beside the new one, not overwritten",
               (loadedNothing && saved && backupOk && newOk) ? 1 : 0, 1, 0);
    }

    {
        // ---- a damaged header can claim any sample rate (WAV stores it as a 32-bit number): analysis
        //      and A/B must refuse it at once - not size their meters by it (2 GHz asked for gigabytes
        //      of memory) or design filters above Nyquist (1 Hz gave NaN results) ----
        auto wavWithRate = [] (const juce::File& file, juce::uint32 rate)
        {
            juce::MemoryOutputStream h;
            const juce::uint32 frames = 48000, bytes = frames * 4u;
            h.write ("RIFF", 4); h.writeInt ((int) (36 + bytes)); h.write ("WAVEfmt ", 8);
            h.writeInt (16); h.writeShort (1); h.writeShort (2); h.writeInt ((int) rate); h.writeInt ((int) (rate * 4u));
            h.writeShort (4); h.writeShort (16); h.write ("data", 4); h.writeInt ((int) bytes);
            juce::Random rng (5);
            for (juce::uint32 i = 0; i < frames * 2; ++i)
                h.writeShort ((short) (rng.nextInt (4000) - 2000));
            file.replaceWithData (h.getData(), h.getDataSize());
        };
        const auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("ac_bad_rate.wav");
        bool allRefused = true;
        double slowest = 0.0;
        for (juce::uint32 rate : { 2000000000u, 3000000u, 800000u, 7999u, 1u })
        {
            wavWithRate (f, rate);
            const double t0 = juce::Time::getMillisecondCounterHiRes();
            coach::ReferenceSession session;
            session.startFile (f);
            for (int i = 0; i < 500 && session.isBusy(); ++i)
                juce::Thread::sleep (10);
            const bool sessionRefused = session.getPhase() == coach::ReferenceSession::Phase::failed
                                        && session.getStatus().contains ("sample rate");
            coach::ReferencePlayer player;
            player.prepare (48000.0);
            player.load (f);
            for (int i = 0; i < 500 && player.isLoading(); ++i)
                juce::Thread::sleep (10);
            const bool playerRefused = ! player.hasTrack() && player.getStatus().contains ("sample rate");
            slowest = std::max (slowest, juce::Time::getMillisecondCounterHiRes() - t0);
            if (! (sessionRefused && playerRefused))
                std::printf ("      %u Hz: analysis '%s', A/B '%s'\n", rate, session.getStatus().toRawUTF8(), player.getStatus().toRawUTF8());
            allRefused = allRefused && sessionRefused && playerRefused;
        }
        bool edgesOk = true; // the rates that do exist: 8 kHz and 768 kHz files are fine
        for (juce::uint32 rate : { 8000u, 768000u })
        {
            wavWithRate (f, rate);
            coach::ReferenceSession session;
            session.startFile (f);
            for (int i = 0; i < 1000 && session.isBusy(); ++i)
                juce::Thread::sleep (10);
            const bool fine = session.getPhase() == coach::ReferenceSession::Phase::finished;
            if (! fine)
                std::printf ("      %u Hz: '%s'\n", rate, session.getStatus().toRawUTF8());
            edgesOk = edgesOk && fine;
        }
        f.deleteFile();
        check (allRefused, "Files: impossible sample rates (1 Hz ... 2 GHz) refused by analysis and A/B", allRefused ? 1 : 0, 1, 0);
        check (slowest < 2000.0, "Files: ... at once, nothing sized by them (ms, slowest)", slowest, 0, 2000);
        check (edgesOk, "Files: 8 kHz and 768 kHz files still analyse", edgesOk ? 1 : 0, 1, 0);
    }

    {
        // ---- headers that crash or hang JUCE's readers when audio is read: an AIFF frame of 4 bits
        //      (0 bytes: a division by zero) and a WAV with 4000 channels (8000-byte frames: JUCE reads
        //      5760-byte pieces, so it never advances). Analysis and A/B must refuse both before
        //      reading - a crash or an endless loop there takes the DAW with it ----
        const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory);
        const auto aiff = dir.getChildFile ("ac_4bit.aiff"), wav = dir.getChildFile ("ac_4000ch.wav");
        {
            // (the sound data chunk before the format chunk, as AIFF allows: JUCE then keeps the
            //  frame count of the header with frames of 0 bytes)
            juce::MemoryOutputStream h;
            h.write ("FORM", 4); h.writeIntBigEndian (4 + 16 + 1000 + 26); h.write ("AIFF", 4);
            h.write ("SSND", 4); h.writeIntBigEndian (8 + 1000); h.writeIntBigEndian (0); h.writeIntBigEndian (0);
            for (int i = 0; i < 1000; ++i) h.writeByte ((char) (i * 7));
            h.write ("COMM", 4); h.writeIntBigEndian (18); h.writeShortBigEndian (1); h.writeIntBigEndian (1000);
            h.writeShortBigEndian (4); // bits per sample
            const juce::uint8 rate44k[10] = { 0x40, 0x0e, 0xac, 0x44, 0, 0, 0, 0, 0, 0 };
            h.write (rate44k, 10);
            aiff.replaceWithData (h.getData(), h.getDataSize());
        }
        {
            juce::MemoryOutputStream h;
            const int channels = 4000, frames = 20, bytes = frames * channels * 2;
            h.write ("RIFF", 4); h.writeInt (36 + bytes); h.write ("WAVEfmt ", 8);
            h.writeInt (16); h.writeShort (1); h.writeShort ((short) channels); h.writeInt (44100); h.writeInt (44100 * channels * 2);
            h.writeShort ((short) (channels * 2)); h.writeShort (16); h.write ("data", 4); h.writeInt (bytes);
            for (int i = 0; i < bytes / 2; ++i) h.writeShort ((short) i);
            wav.replaceWithData (h.getData(), h.getDataSize());
        }
        bool refused = true;
        for (auto& f : { aiff, wav })
        {
            {
                // JUCE itself accepts these headers (the guard is ours)
                juce::AudioFormatManager formats;
                formats.registerBasicFormats();
                std::unique_ptr<juce::AudioFormatReader> r (formats.createReaderFor (f));
                if (r == nullptr)
                    std::printf ("      (JUCE no longer opens %s)\n", f.getFileName().toRawUTF8());
                // AUDIOCOLOR_SHOW_JUCE_BUG=<file extension> reads that file without the guard, to see
                // what it prevents (a crash, or a read that never returns)
                if (auto* show = std::getenv ("AUDIOCOLOR_SHOW_JUCE_BUG"); show != nullptr && r != nullptr
                                                                           && f.hasFileExtension (show))
                {
                    std::printf ("      reading %s with JUCE alone (%d channels, %d bits, %lld frames)...\n", f.getFileName().toRawUTF8(),
                                 (int) r->numChannels, (int) r->bitsPerSample, (long long) r->lengthInSamples);
                    std::fflush (stdout);
                    juce::AudioBuffer<float> b (2, 256);
                    r->read (&b, 0, 256, 0, true, true);
                    std::printf ("      ... it returned\n");
                }
            }
            coach::ReferenceSession session;
            session.startFile (f);
            for (int i = 0; i < 300 && session.isBusy(); ++i)
                juce::Thread::sleep (10);
            coach::ReferencePlayer player;
            player.prepare (48000.0);
            player.load (f);
            for (int i = 0; i < 300 && player.isLoading(); ++i)
                juce::Thread::sleep (10);
            const bool ok = session.getPhase() == coach::ReferenceSession::Phase::failed && ! session.isBusy()
                            && ! player.isLoading() && ! player.hasTrack();
            std::printf ("      %s: analysis '%s', A/B '%s'\n", f.getFileName().toRawUTF8(), session.getStatus().toRawUTF8(),
                         player.getStatus().toRawUTF8());
            refused = refused && ok;
        }
        aiff.deleteFile();
        wav.deleteFile();
        check (refused, "Files: an AIFF with 4-bit frames and a WAV with 4000 channels refused (JUCE would crash / loop forever)",
               refused ? 1 : 0, 1, 0);
    }

    {
        // ---- damaged files and downloads: corrupted WAV / AIFF / FLAC / Ogg / MP3 data through the
        //      decoders that analysis, previews and A/B use, read the way they read. A crash here would
        //      take the DAW down; the sanitizer build also sees memory errors.
        //      AUDIOCOLOR_FUZZ_ROUNDS sets the rounds per format (CI default 300). ----
        juce::AudioFormatManager formats;
        formats.registerBasicFormats();
        std::vector<std::pair<juce::String, juce::MemoryBlock>> seeds;
        {
            juce::AudioBuffer<float> tone (2, 4000);
            for (int i = 0; i < tone.getNumSamples(); ++i)
            {
                const float v = 0.5f * std::sin (0.07f * (float) i) + 0.2f * std::sin (0.31f * (float) i);
                tone.setSample (0, i, v);
                tone.setSample (1, i, -0.8f * v);
            }
            auto encode = [&] (juce::AudioFormat& fmt, const char* name, int bits, int quality)
            {
                juce::MemoryBlock mb;
                {
                    auto* out = new juce::MemoryOutputStream (mb, false);
                    std::unique_ptr<juce::AudioFormatWriter> w (fmt.createWriterFor (out, 16000.0, 2, bits, {}, quality));
                    if (w == nullptr)
                    {
                        delete out;
                        std::printf ("      (no %s writer here)\n", name);
                        return;
                    }
                    w->writeFromAudioSampleBuffer (tone, 0, tone.getNumSamples());
                }
                seeds.emplace_back (name, mb);
            };
            juce::WavAudioFormat wav;
            encode (wav, "WAV 16-bit", 16, 0);
            encode (wav, "WAV float", 32, 0);
            juce::AiffAudioFormat aiff;
            encode (aiff, "AIFF 24-bit", 24, 0);
            juce::FlacAudioFormat flac;
            encode (flac, "FLAC", 16, 5);
            juce::OggVorbisAudioFormat ogg;
            encode (ogg, "Ogg Vorbis", 16, 2);
            seeds.emplace_back ("MP3", juce::MemoryBlock (mp3Seed, sizeof (mp3Seed)));
        }

        auto decode = [&] (const juce::MemoryBlock& data) -> bool
        {
            std::unique_ptr<juce::AudioFormatReader> r (formats.createReaderFor (std::make_unique<juce::MemoryInputStream> (data, false)));
            if (r == nullptr || coach::AudioLimits::problemWith (*r).isNotEmpty())
                return false;
            juce::AudioBuffer<float> buf (2, 4096);
            const auto length = juce::jmin (r->lengthInSamples, (juce::int64) 100000);
            for (juce::int64 pos = 0; pos < length; pos += 4096)
                if (! r->read (&buf, 0, (int) juce::jmin ((juce::int64) 4096, length - pos), pos, true, r->numChannels > 1))
                    break;
            return true;
        };

        bool seedsDecode = seeds.size() == 6;
        for (auto& [name, data] : seeds)
            if (! decode (data))
            {
                std::printf ("      the undamaged %s doesn't decode\n", name.toRawUTF8());
                seedsDecode = false;
            }

        int rounds = 300;
        if (auto* env = std::getenv ("AUDIOCOLOR_FUZZ_ROUNDS"))
            rounds = juce::jmax (1, std::atoi (env));
        juce::Random rng (20261205);
        int total = 0, usable = 0;
        // a decoder stuck in an endless loop would stall this test: fail it instead, naming the case
        std::atomic<int> fuzzProgress { 0 };
        std::atomic<bool> fuzzDone { false };
        juce::String fuzzCase;
        juce::SpinLock fuzzCaseLock;
        std::thread watchdog ([&]
        {
            int last = -1, still = 0;
            while (! fuzzDone.load())
            {
                std::this_thread::sleep_for (std::chrono::milliseconds (250));
                const int now = fuzzProgress.load();
                still = now == last ? still + 1 : 0;
                last = now;
                if (still >= 120) // 30 s on one file
                {
                    const juce::SpinLock::ScopedLockType sl (fuzzCaseLock);
                    std::printf ("FAIL  Files: a damaged file hangs the decoder (%s)\n", fuzzCase.toRawUTF8());
                    std::fflush (stdout);
                    std::_Exit (1);
                }
            }
        });
        for (auto& [name, seed] : seeds)
            for (int round = 0; round < rounds; ++round)
            {
                {
                    const juce::SpinLock::ScopedLockType sl (fuzzCaseLock);
                    fuzzCase = name + ", round " + juce::String (round);
                }
                ++fuzzProgress;
                juce::MemoryBlock d (seed);
                const int edits = 1 + rng.nextInt (6);
                for (int k = 0; k < edits && d.getSize() > 8; ++k)
                {
                    auto* p = static_cast<juce::uint8*> (d.getData());
                    const int size = (int) d.getSize();
                    const int at = rng.nextBool() ? rng.nextInt (juce::jmin (size, 160)) : rng.nextInt (size); // headers first
                    switch (rng.nextInt (7))
                    {
                        case 0: p[at] ^= (juce::uint8) (1 << rng.nextInt (8)); break;
                        case 1: p[at] = (juce::uint8) rng.nextInt (256); break;
                        case 2: { const juce::uint8 v[] = { 0, 0xff, 0x7f, 0x80, 1 }; p[at] = v[rng.nextInt (5)]; break; }
                        case 3:
                            if (at + 4 <= size)
                            {
                                const juce::uint32 v[] = { 0, 0xffffffffu, 0x7fffffffu, 0x80000000u, 1u, 0x10000u, 0xfffffff0u };
                                const auto x = v[rng.nextInt (7)];
                                std::memcpy (p + at, &x, 4);
                            }
                            break;
                        case 4: d.setSize ((size_t) juce::jmax (8, at), false); break; // a cut-off download
                        case 5:
                        {
                            const int len = juce::jmin (size - at, 1 + rng.nextInt (64));
                            const juce::MemoryBlock copy (p + at, (size_t) len);
                            d.insert (copy.getData(), copy.getSize(), (size_t) rng.nextInt (size));
                            break;
                        }
                        default: d.removeSection ((size_t) at, (size_t) juce::jmin (size - at - 1, 1 + rng.nextInt (32))); break;
                    }
                }
                ++total;
                usable += decode (d) ? 1 : 0;
            }
        fuzzDone = true;
        watchdog.join();
        std::printf ("      %d damaged files: %d still decodable, the rest refused\n", total, usable);
        check (seedsDecode && total == rounds * 6, "Files: damaged WAV / AIFF / FLAC / Ogg / MP3 data decoded or refused, no crash",
               seedsDecode ? 1 : 0, 1, 0);
    }

    {
        // ---- A/B: the session rate changes after a file has loaded but before it first plays: the
        //      interpolator must be rebuilt for the new rate (it stayed on a linear fallback for good) ----
        const auto wav = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("ac_ab_rate.wav");
        {
            juce::AudioBuffer<float> b (2, 22050);
            for (int i = 0; i < b.getNumSamples(); ++i)
                for (int ch = 0; ch < 2; ++ch)
                    b.setSample (ch, i, 0.4f * (float) std::sin (juce::MathConstants<double>::twoPi * 15000.0 * i / 44100.0));
            juce::WavAudioFormat fmt;
            std::unique_ptr<juce::AudioFormatWriter> w (fmt.createWriterFor (new juce::FileOutputStream (wav), 44100.0, 2, 24, {}, 0));
            w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
        }
        coach::ReferencePlayer player;
        player.prepare (44100.0);
        player.load (wav);
        for (int i = 0; i < 400 && player.isLoading(); ++i)
            juce::Thread::sleep (10);
        player.prepare (96000.0); // the host changes the rate before the reference ever played
        std::vector<float> l (9600), r (9600);
        player.render (l.data(), r.data(), (int) l.size(), {}, true);
        const auto t = player.getTrack();
        const bool rebuilt = t != nullptr && t->tableRate == 96000.0;
        check (rebuilt, "A/B: the interpolator follows a rate change made before the first play (table rate)",
               t != nullptr ? t->tableRate : 0.0, 96000.0, 0.0);
        player.unload();
        wav.deleteFile();
    }
    {
        // ---- threads: the A/B player rendering on an audio thread while the window loads, ejects,
        //      seeks and switches modes (the race checker build runs this for real concurrency) ----
        const auto wav = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("ac_ab_threads.wav");
        {
            juce::AudioBuffer<float> b (2, 44100);
            for (int i = 0; i < b.getNumSamples(); ++i)
                b.setSample (0, i, 0.3f * std::sin (0.05f * (float) i)), b.setSample (1, i, 0.3f * std::sin (0.03f * (float) i));
            juce::WavAudioFormat fmt;
            std::unique_ptr<juce::AudioFormatWriter> w (fmt.createWriterFor (new juce::FileOutputStream (wav), 44100.0, 2, 16, {}, 0));
            w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
        }
        coach::ReferencePlayer player;
        player.prepare (48000.0);
        std::atomic<bool> stopAudio { false };
        std::atomic<int> rendered { 0 };
        std::atomic<bool> sane { true };
        std::thread audio ([&]
        {
            std::vector<float> l (256), r (256);
            coach::ReferencePlayer::Host host;
            bool was = false;
            while (! stopAudio.load())
            {
                const bool on = (rendered.load() / 50) % 2 == 0;
                player.render (l.data(), r.data(), 256, host, on && ! was);
                was = on;
                for (int i = 0; i < 256; ++i)
                    if (! std::isfinite (l[(size_t) i]) || std::abs (l[(size_t) i]) > 2.0f)
                        sane.store (false);
                rendered.fetch_add (1);
                std::this_thread::sleep_for (std::chrono::microseconds (500));
            }
        });
        for (int round = 0; round < 6; ++round)
        {
            player.load (wav);
            for (int i = 0; i < 300 && player.isLoading(); ++i)
            {
                player.collectGarbage();
                (void) player.getTrack();
                (void) player.getStatus();
                juce::Thread::sleep (5);
            }
            player.setMode (round % 3);
            player.seek (0.25 * round);
            player.setCue (0.1 * round);
            juce::Thread::sleep (40);
            (void) player.getPositionSeconds();
            if (round % 2 == 1)
                player.unload();
            player.collectGarbage();
        }
        stopAudio.store (true);
        audio.join();
        player.unload();
        player.collectGarbage();
        check (sane.load() && rendered.load() > 100, "Threads: A/B player renders while loading / ejecting / seeking (blocks)", rendered.load(), 100, 0);
        wav.deleteFile();
    }

    // ---- pitch ----
    pitchtests::run();

    std::printf ("\n%d passed, %d failed\n", passes, failures);
    return failures == 0 ? 0 : 1;
}
