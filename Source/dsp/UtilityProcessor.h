#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include "Biquad.h"
#include "BandSplitter.h"
#include "LoudnessMeter.h"
#include "PitchShifter.h"
#include <array>

namespace ml
{
//==============================================================================
/** Zero-latency IIR Hilbert pair: two chains of 8 first-order all-pass sections whose outputs
    stay 90 deg apart (+/- 0.35 deg) from 20 Hz to above 20 kHz at any session rate.
    The analog prototype was optimised (minimax) for a 6000:1 band and is mapped to the
    session rate with a pre-warped bilinear transform. */
class HilbertPair
{
public:
    static constexpr int poles = 8;

    void prepare (double fs)
    {
        // Normalised pole frequencies (band edge 20 Hz -> 1.0). 'lead' runs 90 deg ahead of 'lag'.
        static constexpr double lead[poles] = { 1.21116649e+00, 5.10509113e+00, 2.26167488e+01, 1.03285283e+02,
                                                4.73046010e+02, 2.19036619e+03, 1.23735354e+04, 9.44943013e+04 };
        static constexpr double lag[poles]  = { 3.58802624e-01, 2.53215955e+00, 1.06479961e+01, 4.82965620e+01,
                                                2.20992352e+02, 1.01415551e+03, 4.89226881e+03, 3.28991378e+04 };
        const double k = 2.0 * fs;
        const double wLo = k * std::tan (pi * 20.0 / fs);
        for (int i = 0; i < poles; ++i)
        {
            const double pr = lead[i] * wLo, pq = lag[i] * wLo;
            cRe[(size_t) i] = (k - pr) / (k + pr);
            cIm[(size_t) i] = (k - pq) / (k + pq);
        }
        reset();
    }

    void reset() noexcept
    {
        for (auto& ch : state)
            for (auto& s : ch)
                s = {};
    }

    /** re = all-pass(x), im = re shifted by -90 deg (both share the same frequency-dependent phase). */
    inline void process (int channel, double x, double& re, double& im) noexcept
    {
        auto& st = state[(size_t) channel];
        double a = x, b = x;
        for (int i = 0; i < poles; ++i)
        {
            auto& s = st[(size_t) i];
            const double ya = cRe[(size_t) i] * (a + s.ya) - s.xa;
            s.xa = a; s.ya = ya; a = ya;
            const double yb = cIm[(size_t) i] * (b + s.yb) - s.xb;
            s.xb = b; s.yb = yb; b = yb;
        }
        re = a;
        im = b;
    }

private:
    struct Section { double xa = 0, ya = 0, xb = 0, yb = 0; };
    std::array<double, poles> cRe {}, cIm {};
    std::array<std::array<Section, poles>, 2> state {};
};

//==============================================================================
/** The utility chain, in order:
      pitch -> input gain -> DC filter -> polarity -> phase offset -> multiband width -> loudness match
      -> output gain -> DC offset (output).
    With the loudness match (unity gain) on, the loudness change of the processing is matched (the
    processor also links the gain knobs then: output = minus input, so the gains cancel).
    Every stage but the pitch is zero-latency, all of them crossfade on/off, and with everything neutral
    the output is bit-identical to the input. (PITCH delays the signal while it is on, by the same 120 ms
    whatever its knob says; see PitchShifter.) Any stage but the pitch can also report its delta (what it
    changes: stage output minus stage input) for delta listening / analysis. */
class UtilityChain
{
public:
    enum RotateTarget { both = 0, leftOnly, rightOnly };
    enum Stage { stageNone = 0, stageDc, stagePolarity, stagePhase, stageWidth, stageGain, numStages };

    struct Settings
    {
        bool bypass = false;      // everything neutral (the pitch's delay stays, or the timing would jump)
        PitchShifter::Settings pitch;
        float inputGainDb = 0.0f; // before everything but the pitch
        float gainDb = 0.0f;      // output gain, after the loudness match
        bool gainMatch = false;   // match the loudness change of the processing (unity gain)
        bool invertL = false, invertR = false;
        float rotateDeg = 0.0f;
        int rotateTarget = both;
        int numBands = 4;
        std::array<float, BandSplitter::maxCrossovers> crossovers { 120.0f, 600.0f, 3000.0f, 8000.0f, 14000.0f };
        std::array<float, BandSplitter::maxBands> widths { 1, 1, 1, 1, 1, 1 }; // 0 = mono, 1 = unchanged, 2 = double side
        bool dcFilter = false;    // remove DC / sub-sonic offset from the input (4 Hz, 6 dB/oct)
        float dcOffset = 0.0f;    // constant added to the output, full-scale units (0.01 = 1 %)
        int deltaStage = stageNone;
    };

    /** pitchOn: PITCH is on from the first sample. */
    void prepare (double fs, int maxBlock, bool pitchOn = false)
    {
        sampleRate = fs;
        blockCapacity = juce::jmax (1, maxBlock);
        shifter.prepare (fs, pitchOn);
        unshifted.setSize (2, blockCapacity, false, true, true);
        hilbert.prepare (fs);
        splitter.prepare (fs, blockCapacity);
        for (auto* v : { &signL, &signR, &rotateMix, &widthMix, &dcMix, &dcOffset })
            v->reset (fs, 0.02);
        gain.reset (fs, 0.03);
        inGain.reset (fs, 0.03);
        matchGain.reset (fs, 0.25);
        for (auto& w : widthGains) w.reset (fs, 0.03);
        phaseDeg.reset (fs, 0.1);
        for (auto& w : rotateWeight)
        {
            w.reset (fs, 0.02);
            w.setCurrentAndTargetValue (1.0f);
        }
        rotateHoldSamples = (int) (0.25 * fs);
        rotateZeroSamples = rotateHoldSamples;
        subCoeffs = BiquadCoeffs::lowpass (fs, 1.0, 0.70710678);
        for (auto& st : subState)
            st.reset();
        signL.setCurrentAndTargetValue (1.0f);
        signR.setCurrentAndTargetValue (1.0f);
        rotateMix.setCurrentAndTargetValue (0.0f);
        widthMix.setCurrentAndTargetValue (0.0f);
        dcMix.setCurrentAndTargetValue (0.0f);
        dcOffset.setCurrentAndTargetValue (0.0f);
        gain.setCurrentAndTargetValue (1.0f);
        inGain.setCurrentAndTargetValue (1.0f);
        inGainTrace.assign ((size_t) blockCapacity, 1.0f);
        matchGain.setCurrentAndTargetValue (1.0f);
        for (auto& w : widthGains) w.setCurrentAndTargetValue (1.0f);
        phaseDeg.setCurrentAndTargetValue (0.0f);
        wet.setSize (2, blockCapacity, false, true, true);

        dcR = std::exp (-2.0 * pi * 4.0 / fs);
        dcState = {};
        LoudnessMeter::designKWeighting (fs, kPre, kRlb);
        kIn = {};
        kOut = {};
        inPow = outPow = 0.0;
        matchSeconds = 0.0;
        powCoeff = 1.0 - std::exp (-1.0 / (1.5 * fs));
        matchDb.store (0.0f);
        for (auto& d : dcMeasured) d.store (0.0f);
        for (auto& d : dcOutMeasured) d.store (0.0f);
        dcMean = {};
        dcMean2 = {};
        dcOutMean = {};
        dcOutMean2 = {};
        dcCoeff = 1.0 - std::exp (-1.0 / (1.5 * fs)); // two of these in series (see measureInput)
        dcOutCoeff = 1.0 - std::exp (-1.0 / (0.35 * fs)); // output: faster, so the DC knob shows at once
    }

    /** In place, n <= maxBlock. right == nullptr for mono. When deltaL is given and a delta stage
        is selected, deltaL/deltaR receive that stage's output minus its input. */
    void process (float* left, float* right, int n, const Settings& s,
                  float* deltaL = nullptr, float* deltaR = nullptr) noexcept
    {
        const bool neutralAll = s.bypass;
        const bool stereo = right != nullptr;
        const int deltaStage = deltaL != nullptr ? s.deltaStage : stageNone;

        auto beginDelta = [&] (int stage)
        {
            if (stage != deltaStage)
                return;
            juce::FloatVectorOperations::copy (deltaL, left, n);
            if (stereo && deltaR != nullptr)
                juce::FloatVectorOperations::copy (deltaR, right, n);
        };
        auto endDelta = [&] (int stage)
        {
            if (stage != deltaStage)
                return;
            for (int i = 0; i < n; ++i)
                deltaL[i] = left[i] - deltaL[i];
            if (stereo && deltaR != nullptr)
                for (int i = 0; i < n; ++i)
                    deltaR[i] = right[i] - deltaR[i];
        };

        // ---- targets ----
        signL.setTargetValue (! neutralAll && s.invertL ? -1.0f : 1.0f);
        signR.setTargetValue (! neutralAll && s.invertR ? -1.0f : 1.0f);

        updateRotationTargets (neutralAll ? 0.0f : s.rotateDeg, n);
        // APPLY TO (both / left / right) crossfades per channel: switching it while the phase is
        // turned used to jump one channel between rotated and unrotated - a loud click
        rotateWeight[0].setTargetValue (s.rotateTarget != rightOnly ? 1.0f : 0.0f);
        rotateWeight[1].setTargetValue (s.rotateTarget != leftOnly ? 1.0f : 0.0f);

        bool anyWidth = false;
        const int nb = juce::jlimit (1, BandSplitter::maxBands, s.numBands);
        for (int b = 0; b < BandSplitter::maxBands; ++b)
        {
            const float w = b < nb ? juce::jlimit (0.0f, 2.0f, s.widths[(size_t) b]) : 1.0f;
            widthGains[(size_t) b].setTargetValue (w);
            anyWidth = anyWidth || std::abs (w - 1.0f) > 1.0e-4f;
        }
        widthMix.setTargetValue (! neutralAll && anyWidth && stereo ? 1.0f : 0.0f);
        gain.setTargetValue (neutralAll ? 1.0f : juce::Decibels::decibelsToGain (juce::jlimit (-24.0f, 24.0f, s.gainDb)));
        const float inG = neutralAll ? 1.0f : juce::Decibels::decibelsToGain (juce::jlimit (-24.0f, 24.0f, s.inputGainDb));
        inGain.setTargetValue (inG);
        dcMix.setTargetValue (! neutralAll && s.dcFilter ? 1.0f : 0.0f);
        dcOffset.setTargetValue (neutralAll ? 0.0f : juce::jlimit (-1.0f, 1.0f, s.dcOffset));
        const bool matching = ! neutralAll && s.gainMatch;

        // ---- input statistics: DC per channel (of what comes in, before everything) ----
        measureInputDc (left, right, n);

        // ---- pitch (it also gives the input as it was, in step with its output) ----
        auto pitch = s.pitch;
        pitch.bypass = pitch.bypass || neutralAll;
        float* originalL = matching ? unshifted.getWritePointer (0) : nullptr;
        float* originalR = matching && stereo ? unshifted.getWritePointer (1) : nullptr;
        shifter.process (left, right, n, pitch, originalL, originalR);

        // ---- input gain (the trace keeps every sample's gain for the gain-stage delta) ----
        const bool inGainActive = inGain.isSmoothing() || inGain.getTargetValue() != 1.0f;
        if (inGainActive)
        {
            for (int i = 0; i < n; ++i)
            {
                const float g = inGain.getNextValue();
                inGainTrace[(size_t) i] = g;
                left[i] *= g;
                if (stereo) right[i] *= g;
            }
        }
        else
        {
            inGain.skip (n);
        }

        // ---- K-weighted power after the input gain: the reference the processing is matched to ----
        // (without the pitch: how loud a sound is depends on its pitch, too)
        if (matching)
        {
            if (inGainActive)
            {
                juce::FloatVectorOperations::multiply (originalL, inGainTrace.data(), n);
                if (stereo) juce::FloatVectorOperations::multiply (originalR, inGainTrace.data(), n);
            }
            measureInputPower (originalL, originalR, n);
        }

        // ---- 0) DC filter (the filter always runs, so switching it on is seamless) ----
        beginDelta (stageDc);
        processDcFilter (left, right, n);
        endDelta (stageDc); // the offset added at the very end is added to this delta there

        // ---- 1) polarity ----
        beginDelta (stagePolarity);
        if (signL.isSmoothing() || signL.getTargetValue() < 0.0f)
            for (int i = 0; i < n; ++i) left[i] *= signL.getNextValue();
        else
            signL.skip (n);
        if (stereo && (signR.isSmoothing() || signR.getTargetValue() < 0.0f))
            for (int i = 0; i < n; ++i) right[i] *= signR.getNextValue();
        else
            signR.skip (n);
        endDelta (stagePolarity);

        // ---- 2) phase rotation (the all-pass pair always runs so engaging it is seamless) ----
        // delta = the rotation itself, relative to the all-pass reference (not the all-pass's own phase)
        processRotation (left, right, n, deltaStage == stagePhase ? deltaL : nullptr,
                         deltaStage == stagePhase && stereo ? deltaR : nullptr);

        // ---- 3) multiband width ----
        // delta = the side-signal change only: sum over bands of (width - 1) x side, +L / -R
        // (the crossover's own all-pass phase is not part of what the width setting changes)
        float* widthDelta = deltaStage == stageWidth && stereo ? deltaL : nullptr;
        if (widthDelta != nullptr)
            juce::FloatVectorOperations::clear (widthDelta, n);
        if (stereo)
        {
            float bandXo[BandSplitter::maxCrossovers];
            for (int k = 0; k < BandSplitter::maxCrossovers; ++k)
                bandXo[k] = s.crossovers[(size_t) k];
            splitter.setLayout (nb, bandXo);
            splitter.process (left, right, n);

            if (widthMix.isSmoothing() || widthMix.getTargetValue() > 0.0f)
            {
                float* wl = wet.getWritePointer (0);
                float* wr = wet.getWritePointer (1);
                juce::FloatVectorOperations::clear (wl, n);
                juce::FloatVectorOperations::clear (wr, n);
                for (int b = 0; b < splitter.getNumBands(); ++b)
                {
                    const float* bl = splitter.getBandL (b);
                    const float* br = splitter.getBandR (b);
                    auto& w = widthGains[(size_t) b];
                    for (int i = 0; i < n; ++i)
                    {
                        const float m = 0.5f * (bl[i] + br[i]);
                        const float sRaw = 0.5f * (bl[i] - br[i]);
                        const float wv = w.getNextValue();
                        const float sd = sRaw * wv;
                        wl[i] += m + sd;
                        wr[i] += m - sd;
                        if (widthDelta != nullptr)
                            widthDelta[i] += (wv - 1.0f) * sRaw;
                    }
                }
                for (int b = splitter.getNumBands(); b < BandSplitter::maxBands; ++b)
                    widthGains[(size_t) b].skip (n);

                for (int i = 0; i < n; ++i)
                {
                    const float mix = widthMix.getNextValue();
                    left[i] += mix * (wl[i] - left[i]);
                    right[i] += mix * (wr[i] - right[i]);
                    if (widthDelta != nullptr)
                    {
                        widthDelta[i] *= mix;
                        if (deltaR != nullptr)
                            deltaR[i] = -widthDelta[i];
                    }
                }
            }
            else
            {
                for (auto& w : widthGains) w.skip (n);
                widthMix.skip (n);
            }
        }

        // ---- 4) loudness match + output gain ----
        // delta = everything the gains change: (this point without the input gain) -> output
        if (deltaStage == stageGain)
        {
            for (int i = 0; i < n; ++i)
            {
                const float g = inGainActive ? inGainTrace[(size_t) i] : 1.0f;
                deltaL[i] = left[i] / g;
                if (stereo && deltaR != nullptr)
                    deltaR[i] = right[i] / g;
            }
        }
        updateMatch (left, right, n, matching);
        // (input and output gain ramp alike - 30 ms, multiplicative - so linked knobs cancel exactly)
        if (gain.isSmoothing() || gain.getTargetValue() != 1.0f || matchGain.isSmoothing() || matchGain.getTargetValue() != 1.0f)
        {
            for (int i = 0; i < n; ++i)
            {
                const float g = gain.getNextValue() * matchGain.getNextValue();
                left[i] *= g;
                if (stereo) right[i] *= g;
            }
        }
        else
        {
            gain.skip (n);
            matchGain.skip (n);
        }
        endDelta (stageGain);

        // ---- 5) DC offset (output) ----
        if (dcOffset.isSmoothing() || dcOffset.getTargetValue() != 0.0f)
        {
            for (int i = 0; i < n; ++i)
            {
                const float o = dcOffset.getNextValue();
                left[i] += o;
                if (stereo) right[i] += o;
                if (deltaStage == stageDc)
                {
                    deltaL[i] += o;
                    if (stereo && deltaR != nullptr) deltaR[i] += o;
                }
            }
        }
        else
        {
            dcOffset.skip (n);
        }

        measureOutputDc (left, right, n);
    }

    /** The host bypasses the plug-in: the input as it is - delayed, while PITCH is on, by what the host
        was told - and everything else rests. In place, any n; right == nullptr for mono. */
    void processBypassed (float* left, float* right, int n, PitchShifter::Settings pitch) noexcept
    {
        pitch.bypass = true;
        shifter.process (left, right, n, pitch);
    }

    /** The transport stops or jumps: what is still in the pitch's delay belongs to the past. */
    void resetPitch() noexcept { shifter.reset(); }

    const PitchShifter& getPitchShifter() const noexcept { return shifter; }
    const BandSplitter& getSplitter() const noexcept { return splitter; }

    /** Current loudness-match correction (dB), and the input's DC offset per channel (full scale). */
    float getMatchDb() const noexcept               { return matchDb.load (std::memory_order_relaxed); }
    float getInputDc (int channel) const noexcept   { return dcMeasured[(size_t) juce::jlimit (0, 1, channel)].load (std::memory_order_relaxed); }
    /** Tests: the rotation angle right now (unwrapped degrees) and whether the all-pass is in. */
    float getRotationDegForTesting() const noexcept { return phaseDeg.getCurrentValue(); }
    bool isRotationEngagedForTesting() const noexcept { return rotateMix.getTargetValue() > 0.0f; }

    /** DC of what leaves the chain (after the DC filter, every gain and the DC offset), full scale. */
    float getOutputDc (int channel) const noexcept  { return dcOutMeasured[(size_t) juce::jlimit (0, 1, channel)].load (std::memory_order_relaxed); }

private:
    void measureInputDc (const float* left, const float* right, int n) noexcept
    {
        // DC = two cascaded 1.5 s averagers (settles in ~10 s): music's own low end and the
        // lopsided shape of single drum hits are suppressed by 50+ dB, so the meter shows the
        // true, lasting offset only.
        const bool stereo = right != nullptr;
        for (int i = 0; i < n; ++i)
        {
            dcMean[0] += dcCoeff * ((double) left[i] - dcMean[0]);
            dcMean2[0] += dcCoeff * (dcMean[0] - dcMean2[0]);
            if (stereo)
            {
                dcMean[1] += dcCoeff * ((double) right[i] - dcMean[1]);
                dcMean2[1] += dcCoeff * (dcMean[1] - dcMean2[1]);
            }
        }
        dcMeasured[0].store ((float) dcMean2[0]);
        dcMeasured[1].store ((float) (stereo ? dcMean2[1] : dcMean2[0]));
    }

    void measureOutputDc (const float* left, const float* right, int n) noexcept
    {
        const bool stereo = right != nullptr;
        for (int i = 0; i < n; ++i)
        {
            dcOutMean[0] += dcOutCoeff * ((double) left[i] - dcOutMean[0]);
            dcOutMean2[0] += dcOutCoeff * (dcOutMean[0] - dcOutMean2[0]);
            if (stereo)
            {
                dcOutMean[1] += dcOutCoeff * ((double) right[i] - dcOutMean[1]);
                dcOutMean2[1] += dcOutCoeff * (dcOutMean[1] - dcOutMean2[1]);
            }
        }
        dcOutMeasured[0].store ((float) dcOutMean2[0]);
        dcOutMeasured[1].store ((float) (stereo ? dcOutMean2[1] : dcOutMean2[0]));
    }

    void measureInputPower (const float* left, const float* right, int n) noexcept
    {
        const bool stereo = right != nullptr;
        for (int i = 0; i < n; ++i)
        {
            double e = 0.0;
            for (int c = 0; c < (stereo ? 2 : 1); ++c)
            {
                const double x = c == 0 ? left[i] : right[i];
                const double k = kIn[(size_t) c][1].process (kRlb, kIn[(size_t) c][0].process (kPre, x));
                e += k * k;
            }
            inPow += powCoeff * (e - inPow);
        }
    }

    void updateMatch (const float* left, const float* right, int n, bool matching) noexcept
    {
        if (! matching)
        {
            matchGain.setTargetValue (1.0f);
            matchSeconds = 0.0;
            inPow = outPow = 0.0;
            matchDb.store (0.0f);
            return;
        }
        const bool stereo = right != nullptr;
        for (int i = 0; i < n; ++i)
        {
            double e = 0.0;
            for (int c = 0; c < (stereo ? 2 : 1); ++c)
            {
                const double x = c == 0 ? left[i] : right[i];
                const double k = kOut[(size_t) c][1].process (kRlb, kOut[(size_t) c][0].process (kPre, x));
                e += k * k;
            }
            outPow += powCoeff * (e - outPow);
        }
        if (inPow > 1.0e-8) // ignore silence (about -80 LUFS)
            matchSeconds += n / sampleRate;
        if (matchSeconds > 0.4 && outPow > 1.0e-12)
        {
            const double db = juce::jlimit (-12.0, 12.0, 10.0 * std::log10 (inPow / outPow));
            matchGain.setTargetValue ((float) juce::Decibels::decibelsToGain (db));
            matchDb.store ((float) db);
        }
    }

    void processDcFilter (float* left, float* right, int n) noexcept
    {
        const bool active = dcMix.isSmoothing() || dcMix.getTargetValue() > 0.0f;
        float* ch[2] = { left, right };
        const int numCh = right != nullptr ? 2 : 1;
        for (int i = 0; i < n; ++i)
        {
            const float mix = dcMix.getNextValue();
            for (int c = 0; c < numCh; ++c)
            {
                auto& st = dcState[(size_t) c];
                const double x = ch[c][i];
                const double y = x - st.x1 + dcR * st.y1;
                st.x1 = x;
                st.y1 = y;
                if (active)
                    ch[c][i] = (float) (x + mix * (y - x));
            }
        }
    }

    /** The knob angle -> where the rotation glides to, and whether the all-pass is in.
        - it always takes the short way round (350 deg -> 10 deg turns 20 deg, not 340);
        - engaging starts at 0 deg, so nothing sweeps through the far side;
        - passing through 0 deg (dragging across the top) keeps the all-pass in: it is switched out
          only after the knob has rested at 0 deg for a quarter of a second. */
    void updateRotationTargets (float deg, int n) noexcept
    {
        deg = juce::jlimit (0.0f, 360.0f, deg);
        const bool atZero = deg <= 0.05f || deg >= 359.95f;
        rotateZeroSamples = atZero ? juce::jmin (rotateZeroSamples + n, rotateHoldSamples) : 0;
        const bool engaged = rotateMix.getTargetValue() > 0.0f;
        const bool wantOn = ! atZero || (engaged && rotateZeroSamples < rotateHoldSamples);

        if (wantOn && ! engaged && ! rotateMix.isSmoothing())
            phaseDeg.setCurrentAndTargetValue (0.0f); // engaging from rest: start at 0 deg

        const float now = phaseDeg.getCurrentValue();
        const float wanted = atZero ? 0.0f : deg;
        const float nearest = wanted + 360.0f * std::round ((now - wanted) / 360.0f);
        if (std::abs (nearest - phaseDeg.getTargetValue()) > 1.0e-4f)
            phaseDeg.setTargetValue (nearest);
        rotateMix.setTargetValue (wantOn ? 1.0f : 0.0f);

        if (! wantOn && ! rotateMix.isSmoothing() && rotateMix.getCurrentValue() <= 0.0f)
            phaseDeg.setCurrentAndTargetValue (0.0f); // at rest: keep the unwrapped angle small
    }

    void processRotation (float* left, float* right, int n, float* deltaL = nullptr, float* deltaR = nullptr) noexcept
    {
        const bool stereo = right != nullptr;
        const bool active = rotateMix.isSmoothing() || rotateMix.getTargetValue() > 0.0f;
        float* ch[2] = { left, right };
        const int numCh = stereo ? 2 : 1;

        // DC and sub-sonic drift (below ~1 Hz) go round the rotator untouched: a Hilbert pair can't
        // hold 90 deg at DC, so rotating it would scale an offset by cos - sin (up to +3 dB or a
        // flipped sign). The split is complementary (sub + rest = input), so nothing is lost.
        if (! active)
        {
            // keep the split and the all-pass state warm without touching the audio
            double re, im;
            for (int c = 0; c < numCh; ++c)
                for (int i = 0; i < n; ++i)
                {
                    const double x = ch[c][i];
                    const double sub = subState[(size_t) c].process (subCoeffs, x);
                    hilbert.process (c, x - sub, re, im);
                }
            rotateMix.skip (n);
            phaseDeg.skip (n);
            for (auto& w : rotateWeight)
                w.skip (n);
            return;
        }

        double cosP = 1.0, sinP = 0.0;
        float lastDeg = 1.0e9f;

        for (int i = 0; i < n; ++i)
        {
            const float d = phaseDeg.getNextValue();
            if (d != lastDeg)
            {
                lastDeg = d;
                const double rad = (double) d * pi / 180.0;
                cosP = std::cos (rad);
                sinP = std::sin (rad);
            }
            const float mix = rotateMix.getNextValue();
            const double weight[2] = { rotateWeight[0].getNextValue(), rotateWeight[1].getNextValue() };

            for (int c = 0; c < numCh; ++c)
            {
                double re, im;
                const double x = ch[c][i];
                const double sub = subState[(size_t) c].process (subCoeffs, x);
                hilbert.process (c, x - sub, re, im);
                // im lags re by 90 deg, so re*cos(phi) - im*sin(phi) advances the phase by phi;
                // weight 0 = this channel is not rotated (APPLY TO), 1 = rotated
                const double y = sub + re + weight[c] * (re * cosP - im * sinP - re);
                ch[c][i] = (float) (x + mix * (y - x));
                if (float* out = c == 0 ? deltaL : deltaR)
                    out[i] = (float) (mix * (y - (sub + re)));
            }
        }
    }

    struct DcState { double x1 = 0.0, y1 = 0.0; };

    double sampleRate = 48000.0;
    int blockCapacity = 1;
    PitchShifter shifter;
    juce::AudioBuffer<float> unshifted; // the input in step with the shifter's output (for the loudness match)
    int rotateHoldSamples = 12000, rotateZeroSamples = 12000;
    BiquadCoeffs subCoeffs;
    std::array<BiquadState, 2> subState {};
    HilbertPair hilbert;
    BandSplitter splitter;
    juce::SmoothedValue<float> signL, signR, rotateMix, widthMix, dcMix, dcOffset;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> gain, matchGain, inGain;
    std::vector<float> inGainTrace;
    juce::SmoothedValue<float> phaseDeg;
    std::array<juce::SmoothedValue<float>, 2> rotateWeight; // per channel: 1 = rotated, 0 = left alone
    std::array<juce::SmoothedValue<float>, BandSplitter::maxBands> widthGains;
    juce::AudioBuffer<float> wet;

    double dcR = 0.9995;
    std::array<DcState, 2> dcState {};
    std::array<double, 2> dcMean {}, dcMean2 {};
    double dcCoeff = 0.0;
    std::array<std::atomic<float>, 2> dcMeasured {}, dcOutMeasured {};
    std::array<double, 2> dcOutMean {}, dcOutMean2 {};
    double dcOutCoeff = 0.0;

    BiquadCoeffs kPre, kRlb;
    std::array<std::array<BiquadState, 2>, 2> kIn {}, kOut {};
    double inPow = 0.0, outPow = 0.0, powCoeff = 0.0, matchSeconds = 0.0;
    std::atomic<float> matchDb { 0.0f };
};
} // namespace ml
