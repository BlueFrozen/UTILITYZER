#pragma once

#include "ReferenceAnalyzer.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <atomic>
#include <memory>
#include <vector>

namespace coach
{
/** A/B reference player: plays an audio file you own in place of your mix so you can switch
    between your master (A) and a reference (B).

    The file is decoded once into memory at its own sample rate and converted to the session rate
    on the fly with a windowed-sinc interpolator (flat to ~20 kHz, anti-aliased when the file rate
    is higher). Its whole-song loudness and bass statistics are measured with the plugin's own
    meters at load time, for loudness matching and for the genre scales.

    Playback: FREE plays on its own and pauses while you listen to A, so each switch to B continues
    where you left it; CUE restarts from the cue point each time you switch to B; SYNC follows the
    host timeline, project 0:00 = the cue point (for comparing versions of the same song). FREE and
    CUE don't depend on the DAW's transport.

    Real-time safety: the audio thread never allocates, locks (only tries) or frees. */
class ReferencePlayer
{
public:
    enum Mode { modeFree = 0, modeCue, modeSync, numModes };
    static const char* modeName (int m)
    {
        static const char* names[numModes] = { "FREE", "CUE", "SYNC" };
        return names[juce::jlimit (0, numModes - 1, m)];
    }

    static constexpr double maxMinutes = 12.0;
    static constexpr juce::int64 maxSamples = 40000000; // per channel (stereo float: ~320 MB in memory)

    struct Track
    {
        juce::File file;
        juce::String name;
        double rate = 44100.0;
        juce::int64 length = 0;
        juce::AudioBuffer<float> audio;                 // stereo, at the file's rate
        std::vector<std::pair<float, float>> overview;  // min / max of the mid signal
        ReferenceMetrics metrics;                       // whole file, same meters as the plugin
        bool metricsValid = false; // bass / band statistics (need 8 s or more of music)
        double lufs = -200.0;      // integrated loudness of the whole file (for loudness matching)
        // interpolation table for one session rate
        double tableRate = 0.0;
        int taps = 0, phases = 0;
        std::vector<float> table;
    };

    struct Host
    {
        bool known = false, playing = true;
        juce::int64 timeInSamples = 0;
    };

    ReferencePlayer();
    ~ReferencePlayer();

    // ---- message thread ----
    void load (const juce::File& f);
    /** Ejects the track; 'why' is shown as the status. */
    void unload (const juce::String& why = {});
    /** The file asked for last - loading, loaded or refused - or none. */
    const juce::File& getRequestedFile() const noexcept { return requested; }
    bool isLoading() const noexcept { return loading.load(); }
    juce::String getStatus() const;
    std::shared_ptr<const Track> getTrack() const;
    /** Releases tracks the audio thread has let go of. Call regularly (GUI timer). */
    void collectGarbage();

    void setMode (int m) noexcept { mode.store (juce::jlimit (0, numModes - 1, m)); }
    int getMode() const noexcept { return mode.load(); }
    void seek (double seconds) noexcept { seekRequest.store (juce::jmax (0.0, seconds)); }
    void setCue (double seconds) noexcept { cueSeconds.store (juce::jmax (0.0, seconds)); }
    double getCue() const noexcept { return cueSeconds.load(); }
    double getPositionSeconds() const noexcept { return positionSeconds.load(); }

    /** True once a track is loaded and handed to the audio thread (any thread). */
    bool hasTrack() const noexcept { return trackReady.load(); }
    /** Integrated loudness of the loaded file (LUFS), -200 if unknown (any thread). */
    double getTrackLufs() const noexcept { return trackLufs.load(); }

    // ---- audio thread (prepare is never concurrent with render) ----
    void prepare (double sessionRate);
    /** Renders n stereo samples. activated: B was switched on at this block. */
    /** Audio thread, every block: takes over a newly loaded (or ejected) track. render() does it too. */
    void pickUp() noexcept;
    void render (float* outL, float* outR, int n, const Host& host, bool activated) noexcept;

    /** Builds the interpolation table of a track for a session rate (also used by tests). */
    static void buildTable (Track& t, double sessionRate);

private:
    class Loader;
    void publish (std::shared_ptr<Track> t);
    void jumpTo (double filePosition) noexcept;

    std::unique_ptr<Loader> loader;
    juce::File requested; // message thread
    std::atomic<bool> loading { false }, trackReady { false };
    mutable juce::CriticalSection guiLock;
    std::shared_ptr<Track> guiTrack;
    juce::String status;

    juce::SpinLock swapLock;
    std::shared_ptr<Track> pending, audioTrack; // pending: next track in, or the retired one after a swap
    bool pendingSet = false;

    std::atomic<int> mode { modeFree };
    std::atomic<double> seekRequest { -1.0 }, cueSeconds { 0.0 }, positionSeconds { 0.0 }, trackLufs { -200.0 };
    std::atomic<double> sessionRateAtomic { 48000.0 };

    // audio thread state
    double sessionRate = 48000.0, pos = 0.0;
    int fadeIn = 0;
    static constexpr int fadeLen = 96;
};
} // namespace coach
