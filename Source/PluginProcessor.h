#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

#include "dsp/SampleRing.h"
#include "dsp/LoudnessMeter.h"
#include "dsp/TruePeakMeter.h"
#include "dsp/StereoMeter.h"
#include "dsp/BandSplitter.h"
#include "dsp/BassCoachAnalyzer.h"
#include "dsp/ButterworthFilter.h"
#include "dsp/FormatPreview.h"
#include "dsp/BassImpactMeter.h"
#include "dsp/UtilityProcessor.h"
#include "dsp/KeyDetector.h"
#include "coach/ReferenceSession.h"
#include "coach/ReferencePlayer.h"

namespace ParamIDs
{
inline const juce::String listenMode  { "listenMode" };
inline const juce::String numBands    { "numBands" };
inline const juce::String bassCutoff  { "bassCutoff" };
inline const juce::String bassSlope   { "bassSlope" };
inline const juce::String bassListen  { "bassListen" };
inline const juce::String srcOn       { "srcOn" };
inline const juce::String srcRate     { "srcHz" };      // 1 Hz - 192 kHz (sessions before 1.4: "srcRate", an index)
inline const juce::String srcMode     { "srcMode" };
inline const juce::String bitsOn      { "bitsOn" };
inline const juce::String bitDepth    { "bitDepthF" };  // 1 - 32 bits, continuous (before 1.4: "bitDepth", 8-32)
inline const juce::String dither      { "dither" };
inline const juce::String utilBypass  { "utilBypass" };
inline const juce::String pitch       { "pitch" };      // semitones
inline const juce::String pitchCents  { "pitchCents" }; // added to them
inline const juce::String pitchOn     { "pitchOn" };    // not automatable: it changes the plug-in's latency
inline const juce::String pitchMode   { "pitchMode" };  // ml::PitchShifter::Mode
inline const juce::String gain        { "gain" };
inline const juce::String inputGain   { "inputGain" };
inline const juce::String invertL     { "invertL" };
inline const juce::String invertR     { "invertR" };
inline const juce::String phaseRotate { "phaseRotate" };
inline const juce::String phaseTarget { "phaseTarget" };
inline const juce::String widthBands  { "widthBands" };
inline const juce::String dcFilter    { "dcFilter" };
inline const juce::String dcOffset    { "dcOffset" };
inline const juce::String gainMatch   { "gainMatch" };
inline const juce::String deltaStage  { "deltaStage" };
inline const juce::String deltaGain   { "deltaGain" };
inline const juce::String ditherShape { "ditherShape" };
inline juce::String widthXover (int k) { return "widthXover" + juce::String (k + 1); }
inline juce::String width (int b)      { return "width" + juce::String (b + 1); }
inline juce::String xover (int k)     { return "xover" + juce::String (k + 1); }
inline juce::String solo (int b)      { return "solo" + juce::String (b + 1); }
inline juce::String mute (int b)      { return "mute" + juce::String (b + 1); }
inline juce::String widthSolo (int b) { return "widthSolo" + juce::String (b + 1); }
inline juce::String widthMute (int b) { return "widthMute" + juce::String (b + 1); }
} // namespace ParamIDs

/** What you HEAR (audio output). Display modes are separate and live in the UI state. */
enum class ListenMode { stereo = 0, left, right, mid, side };

class AudioColorProcessor : public juce::AudioProcessor
{
public:
    AudioColorProcessor();
    ~AudioColorProcessor() override;

    /** Band solo / mute (spectrum or width bands): when a click leaves every band of 'count' on, it
        means nothing - all soloed sounds like none, all muted is silence - so they all go off.
        Message thread. Returns true when it cancelled. */
    bool cancelWhenAllOn (juce::String (*paramId) (int), int count);

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    /** The transport stopped or jumped (hosts call it between two runs, never during one). */
    void reset() override { utility.resetPitch(); }
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    using juce::AudioProcessor::processBlock; // (the double versions are left as they are: hosts are told there is none)
    using juce::AudioProcessor::processBlockBypassed;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    /** The host's own bypass: the input as it is, but with the latency the host was told about. */
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "UTILITYZER"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    /** A host may stop calling a plug-in once its input is silent and its tail is over. The meters need
        a few seconds to fall (short-term loudness: 3 s), and the A/B reference plays whatever the
        track does. In an export nothing comes after the end. */
    double getTailLengthSeconds() const override;

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; } // (VST3 wants every program to have a name)
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    juce::AudioProcessorValueTreeState apvts;
    juce::ValueTree uiState { "UI" }; // display-only settings (not automatable), saved with the session

    /** Reference songs measured outside the DAW (system audio / files); outlives the editor. */
    coach::ReferenceSession referenceSession;

    // ---- Analysis access (thread-safe, for the editor) ----
    const ml::SampleRing& getRing() const noexcept          { return ring; }
    double getAnalysisRate() const noexcept                 { return analysisRate.load(); }
    const ml::LoudnessMeter& getLoudness() const noexcept   { return loudness; }
    const ml::StereoMeter& getStereo() const noexcept       { return stereo; }
    const ml::BandSplitter& getBands() const noexcept       { return bands; }
    ml::CoachSnapshot getCoachSnapshot() const noexcept     { return coach.getSnapshot(); }
    ml::BassImpactSnapshot getBassImpact() const noexcept   { return bassImpact.getSnapshot(); }
    const ml::BandSplitter& getWidthSplitter() const noexcept { return utility.getSplitter(); }
    float getTruePeakMaxDb() const noexcept                 { return truePeak.getMaxDb(); }
    float getTruePeakRecentDb() const noexcept              { return truePeakRecentDb.load(); }
    bool isMonoInput() const noexcept                       { return monoInput.load(); }

    // ---- Delta listening (what one effect changes) ----
    /** 0 = off, 1 DC, 2 polarity, 3 phase, 4 width, 5 gain, 6 sample rate, 7 bit depth / dither. */
    enum DeltaTarget { deltaOff = 0, deltaDc, deltaPolarity, deltaPhase, deltaWidth, deltaGainStage, deltaSrc, deltaBits, numDeltaTargets };
    static const juce::StringArray& deltaNames()
    {
        static const juce::StringArray names { "Off", "DC", "Polarity", "Phase", "Width", "Gain", "Sample rate", "Bit depth" };
        return names;
    }
    static constexpr float maxDeltaGainDb = 96.0f; // enough to hear 24-bit dither
    const ml::SampleRing& getDeltaRing() const noexcept     { return deltaRing; }
    int getActiveDelta() const noexcept                     { return activeDelta.load(); }
    float getDeltaRmsDb() const noexcept                    { return deltaRmsDb.load(); }
    float getDeltaPeakDb() const noexcept                   { return deltaPeakDb.load(); }
    bool getAndClearDeltaLimited() noexcept                 { return deltaLimited.exchange (false); }
    float getMatchDb() const noexcept                       { return utility.getMatchDb(); }
    /** The delay PITCH adds while it is on, in ms (the host lines the tracks up). */
    static double pitchLatencyMs() noexcept                 { return 1000.0 * ml::PitchShifter::latencyFor (48000.0) / 48000.0; }
    bool isPitchOn() const noexcept                         { return pPitchOn->load() > 0.5f; }
    /** Both knobs together: semitones and cents. */
    float getPitchSemitones() const noexcept                { return pPitch->load() + 0.01f * pPitchCents->load(); }
    float getInputDc (int channel) const noexcept           { return utility.getInputDc (channel); }
    float getOutputDc (int channel) const noexcept          { return utility.getOutputDc (channel); }
    const ml::KeyDetector& getKeyDetector() const noexcept { return keyDetector; }

    // ---- Format preview status ----
    float getPreviewTruePeakDb() const noexcept             { return previewTP.getMaxDb(); }
    bool getAndClearPreviewClip() noexcept                  { return previewClip.exchange (false); }
    bool isPreviewActive() const noexcept                   { return previewActive.load(); }
    int getSrcDelaySamples() const noexcept                 { return srcDelay.load(); }
    bool isSrcTransparent() const noexcept                  { return srcTransparent.load(); }

    // ---- A/B: your master (A) vs a reference file (B) ----
    coach::ReferencePlayer& getReferencePlayer() noexcept   { return refPlayer; }
    void setListeningToReference (bool b) noexcept          { abWantB.store (b); }
    /** B is wanted and a reference is loaded (what you hear - except in an export, which is always A). */
    bool isListeningToReference() const noexcept            { return abWantB.load() && refPlayer.hasTrack(); }
    bool wantsReference() const noexcept                    { return abWantB.load(); }
    void setReferenceMatch (bool on) noexcept               { abMatch.store (on); }
    bool getReferenceMatch() const noexcept                 { return abMatch.load(); }
    /** Gain applied to the reference to match your mix's loudness (dB). */
    float getReferenceMatchDb() const noexcept              { return abGainDb.load(); }
    /** Live bass statistics of the reference while it plays (same meter as your mix). */
    ml::BassImpactSnapshot getReferenceBassImpact() const noexcept { return refImpact.getSnapshot(); }
    /** Makes the A/B player hold the reference stored in the session (ui state): loads it, or empties
        the player when there is none or the file isn't on this computer. Message thread. */
    void restoreReferenceFromState();

    /** Resets integrated loudness, LRA, maxima and the coach statistics (applied on the audio thread). */
    void requestReset() noexcept                            { resetRequested.store (true); }
    /** A gain knob was let go (message thread): with UNITY GAIN on, the linked one is let go now, too. */
    void finishGainMove()                                   { gainLink.flush(); }
    /** The window closes: controls still held with the mouse are let go, for the host (message thread). */
    void endOpenGestures();
    juce::uint32 getResetGeneration() const noexcept        { return resetGeneration.load(); }

private:
    void performReset();
    /** Tells the host how far behind the input the output is: 0, or the pitch's delay while PITCH is on. */
    void updateLatency();
    void updateBandLayout();
    void processChunk (juce::AudioBuffer<float>& buffer, int start, int n, bool mono);
    /** Written into every saved state: 1 (or absent) = saved while DITHER was on by default. */
    static constexpr int stateFormat = 2;
    static void migrateLegacyParameters (juce::ValueTree& params, int savedFormat);
    /** A saved value that isn't a number (a damaged or hand-edited session) becomes the default. */
    void repairSavedValues (juce::ValueTree& params) const;
    /** A parameter at NaN (garbage automation from a host) goes back to its default: block start. */
    void repairParameters() noexcept;
    void processFormatPreview (float* L, float* R, int n, int deltaSel, float* dL, float* dR);
    void processDeltaOutput (float* L, float* R, int n, bool mono);

    int maxBlockSize = 512;
    std::shared_ptr<bool> aliveToken = std::make_shared<bool> (true);

    /** What getStateInformation saves of uiState. The window changes uiState on the message thread,
        but hosts also save on other threads (autosave, undo history, duplicating a track) - reading
        uiState there raced with the window - and a state loaded on another thread reaches uiState
        only later, through the message thread (saving in between gave the old UI settings). So the
        state is saved from this copy: replaced whole whenever uiState changes or a state is loaded,
        never edited, swapped under a lock. */
    struct UiStateCopy : private juce::ValueTree::Listener
    {
        explicit UiStateCopy (juce::ValueTree& source) : tree (source)
        {
            tree.addListener (this);
            store (tree);
        }
        ~UiStateCopy() override { tree.removeListener (this); }

        void store (const juce::ValueTree& from)
        {
            auto copy = from.createCopy();
            {
                const juce::SpinLock::ScopedLockType sl (lock);
                std::swap (latest, copy);
            }
            // (the previous copy is released here, outside the lock)
        }
        /** Any thread. Don't edit the tree you get: copy it. */
        juce::ValueTree get() const
        {
            const juce::SpinLock::ScopedLockType sl (lock);
            return latest;
        }

    private:
        void valueTreePropertyChanged (juce::ValueTree&, const juce::Identifier&) override { store (tree); }
        void valueTreeChildAdded (juce::ValueTree&, juce::ValueTree&) override             { store (tree); }
        void valueTreeChildRemoved (juce::ValueTree&, juce::ValueTree&, int) override      { store (tree); }
        void valueTreeChildOrderChanged (juce::ValueTree&, int, int) override              { store (tree); }
        void valueTreeRedirected (juce::ValueTree&) override                               { store (tree); }

        juce::ValueTree& tree;
        juce::ValueTree latest;
        mutable juce::SpinLock lock;
    };
    UiStateCopy uiStateCopy { uiState };

    /** UNITY GAIN: the input and output gain knobs counter-move, input + output = 0 dB. Switching it
        on sets the output to minus the input; turning either knob then turns the other the opposite
        way - with the window closed and under automation too - and the host sees the gestures on both.

        The audio never waits for the knobs: with UNITY on, the output gain the audio uses is minus the
        input (readUtilitySettings), so the gains cancel exactly whatever the output knob shows. The
        knob itself follows on the message thread. A parameter's callbacks run inside JUCE's lock on
        that parameter; moving the other knob from there takes the other knob's lock too, and a move of
        the other knob on another thread (automation) takes the same two locks in the opposite order -
        a deadlock. So the callbacks only record what happened, and applyPending() does the moves. */
    struct GainLink : juce::AudioProcessorParameter::Listener, private juce::AsyncUpdater
    {
        GainLink() = default;
        ~GainLink() override { cancelPendingUpdate(); }
        void parameterValueChanged (int index, float newValue) override;
        void parameterGestureChanged (int index, bool starting) override;
        /** Sets 'to' to minus 'from' (never from inside a parameter callback). */
        void counterMove (juce::RangedAudioParameter& from, juce::RangedAudioParameter& to);
        /** Moves the other knob and mirrors the gestures, as recorded by the callbacks (message thread). */
        void applyPending();
        /** The same, at once, if there is anything to do. */
        void flush() { handleUpdateNowIfNeeded(); }
        /** Forgets what the callbacks recorded (after a state was restored). */
        void clearPending() noexcept { switchedOn.store (false); movedLast.store (-1); }

        juce::RangedAudioParameter* input = nullptr;
        juce::RangedAudioParameter* output = nullptr;
        juce::RangedAudioParameter* unity = nullptr;
        std::atomic<bool> loading { false };          // a state is being restored: no counter-moves
        std::atomic<bool> switchedOn { false };       // UNITY went on: the output takes minus the input
        std::atomic<int> movedLast { -1 };            // the knob moved last (not by the link): 0 input, 1 output
        std::array<std::atomic<bool>, 2> touching {}; // a gesture is open on input [0] / output [1]
        std::array<bool, 2> mirrored {};              // ... and the link opened one on the other knob (message thread)

    private:
        void handleAsyncUpdate() override { applyPending(); }
    };
    GainLink gainLink;

    /** The controls somebody holds right now. When the window closes in the middle of a drag (a DAW
        shortcut, another project), JUCE's sliders say nothing, and the host would treat the control as
        touched from then on. */
    struct OpenGestures : juce::AudioProcessorParameter::Listener
    {
        void parameterValueChanged (int, float) override {}
        void parameterGestureChanged (int index, bool starting) override;
        juce::Array<int, juce::CriticalSection> held; // parameter indices, without those the gain link holds
    };
    OpenGestures openGestures;

    /** PITCH went on or off: the host is told about the new latency from the message thread. (Not from the
        parameter's callback: hosts stop and start the plug-in at once, in the middle of it.) */
    struct PitchSwitch : juce::AudioProcessorParameter::Listener, private juce::AsyncUpdater
    {
        explicit PitchSwitch (AudioColorProcessor& p) : owner (p) {}
        ~PitchSwitch() override { cancelPendingUpdate(); }
        void parameterValueChanged (int, float) override { triggerAsyncUpdate(); }
        void parameterGestureChanged (int, bool) override {}

    private:
        void handleAsyncUpdate() override { owner.updateLatency(); }
        AudioColorProcessor& owner;
    };
    PitchSwitch pitchSwitch { *this };

    ml::SampleRing ring;
    ml::LoudnessMeter loudness;
    ml::TruePeakMeter truePeak;
    ml::StereoMeter stereo;
    ml::BandSplitter bands;
    ml::BassCoachAnalyzer coach;
    ml::KeyDetector keyDetector;
    ml::BassImpactMeter bassImpact;
    ml::UtilityChain utility;
    ml::UtilityChain::Settings readUtilitySettings() const noexcept;
    ml::PitchShifter::Settings readPitchSettings() const noexcept;
    ml::ButterworthLowpass<2> bassListenFilter;
    ml::SampleRatePreview srcPreview;
    ml::BitDepthPreview bitPreview;
    ml::TruePeakMeter previewTP;
    juce::AudioBuffer<float> dryBuffer;
    juce::SmoothedValue<float> srcMix, srcFade;
    double activeSrcHz = -1.0;
    int activeSrcMode = -1;
    bool srcWasRunning = false;

    juce::AudioBuffer<float> wetBuffer;

    // delta listening
    ml::SampleRing deltaRing;
    juce::AudioBuffer<float> deltaBuffer;
    juce::AudioBuffer<float> srcRefBuffer; // the converter's time-aligned dry reference (SRC delta)
    int srcWarmup = 0;                     // samples until the converter's output has arrived
    juce::SmoothedValue<float> deltaMix;
    float deltaLimiterGain = 1.0f, deltaLimiterRelease = 0.999f;
    double deltaMeanSquare = 0.0, deltaRmsCoeff = 0.001;
    int deltaPlaying = 0;
    std::atomic<int> activeDelta { 0 };
    std::atomic<float> deltaRmsDb { -200.0f }, deltaPeakDb { -200.0f };
    std::atomic<bool> deltaLimited { false };
    juce::SmoothedValue<float> auditionMix;
    std::array<juce::SmoothedValue<float>, ml::BandSplitter::maxBands> bandGains;
    // width bands: solo / mute (monitoring - what you hear and see, not the statistics)
    ml::BandSplitter widthMonitor;
    juce::SmoothedValue<float> widthAuditionMix;
    std::array<juce::SmoothedValue<float>, ml::BandSplitter::maxBands> widthAuditionGains;
    void processWidthAudition (float* L, float* R, int n);
    std::array<juce::SmoothedValue<float>, 4> matrix; // outL = m0*L + m1*R, outR = m2*L + m3*R
    juce::SmoothedValue<float> bassListenMix;

    // A/B reference
    coach::ReferencePlayer refPlayer;
    coach::ReferencePlayer::Host hostInfo;
    juce::AudioBuffer<float> refBuffer;
    juce::SmoothedValue<float> abMix;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> abGain;
    float abLimiter = 1.0f, abLimiterRelease = 0.9995f;
    bool abWasB = false;
    std::atomic<bool> abWantB { false }, abMatch { true };
    std::atomic<float> abGainDb { 0.0f };
    ml::BassImpactMeter refImpact;

    std::atomic<double> analysisRate { 48000.0 };
    std::atomic<float> truePeakRecentDb { -200.0f };
    std::atomic<bool> resetRequested { false }, monoInput { false }, previewClip { false },
                      previewActive { false }, srcTransparent { true };
    std::atomic<int> srcDelay { 0 };
    std::atomic<juce::uint32> resetGeneration { 0 };

    // cached raw parameter pointers
    std::atomic<float>* pListen = nullptr;
    std::atomic<float>* pNumBands = nullptr;
    std::atomic<float>* pBassCutoff = nullptr;
    std::atomic<float>* pBassSlope = nullptr;
    std::atomic<float>* pBassListen = nullptr;
    std::atomic<float>* pSrcOn = nullptr;
    std::atomic<float>* pSrcRate = nullptr;
    std::atomic<float>* pSrcMode = nullptr;
    std::atomic<float>* pBitsOn = nullptr;
    std::atomic<float>* pBitDepth = nullptr;
    std::atomic<float>* pDither = nullptr;
    std::atomic<float>* pUtilBypass = nullptr;
    std::atomic<float>* pPitch = nullptr;
    std::atomic<float>* pPitchCents = nullptr;
    std::atomic<float>* pPitchOn = nullptr;
    std::atomic<float>* pPitchMode = nullptr;
    std::atomic<float>* pGain = nullptr;
    std::atomic<float>* pInputGain = nullptr;
    std::atomic<float>* pInvertL = nullptr;
    std::atomic<float>* pInvertR = nullptr;
    std::atomic<float>* pPhaseRotate = nullptr;
    std::atomic<float>* pPhaseTarget = nullptr;
    std::atomic<float>* pWidthBands = nullptr;
    std::atomic<float>* pDcFilter = nullptr;
    std::atomic<float>* pDcOffset = nullptr;
    std::atomic<float>* pGainMatch = nullptr;
    std::atomic<float>* pDeltaStage = nullptr;
    std::atomic<float>* pDeltaGain = nullptr;
    std::atomic<float>* pDitherShape = nullptr;
    std::array<std::atomic<float>*, ml::BandSplitter::maxCrossovers> pWidthXover {};
    std::array<std::atomic<float>*, ml::BandSplitter::maxBands> pWidth {};
    std::array<std::atomic<float>*, ml::BandSplitter::maxCrossovers> pXover {};
    std::array<std::atomic<float>*, ml::BandSplitter::maxBands> pSolo {}, pMute {};
    std::array<std::atomic<float>*, ml::BandSplitter::maxBands> pWidthSolo {}, pWidthMute {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AudioColorProcessor)
};
