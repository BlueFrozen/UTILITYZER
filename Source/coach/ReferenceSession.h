#pragma once

#include "ReferenceAnalyzer.h"
#include "ReferenceLinks.h"
#include <juce_audio_formats/juce_audio_formats.h>

namespace coach
{
/** Measures reference songs in the background, outside the DAW's audio path:
      - Preview: the official 30-second preview of a streaming link (Spotify's own, or the same
        song found by name on Deezer), fetched and analysed in memory in a second or two.
        Nothing plays and nothing is saved.
      - System audio (Windows): what a playback device plays - the Spotify / Apple Music / TIDAL
        app or a browser tab with YouTube - captured through WASAPI loopback and fed straight into
        the meters. Any output can be captured, so the player can be sent to an output nobody
        listens to and the whole song is measured silently. Nothing is recorded.
      - Audio file: a file you own, analysed faster than real time.
    Also looks up the title / artist of a pasted streaming link. Owned by the processor, so a
    measurement keeps running when the plugin window is closed. */
class ReferenceSession
{
public:
    enum class Mode { none, systemAudio, file, preview };
    enum class Phase { idle, waiting, running, finished, failed };

    ReferenceSession();
    ~ReferenceSession();

    static bool systemAudioSupported() noexcept;

    /** Playback devices that can be captured (Windows; empty elsewhere). */
    struct OutputDevice
    {
        juce::String id, name;
        bool isDefault = false;
    };
    static std::vector<OutputDevice> playbackDevices();
    /** The output chosen to capture, kept for every project on this computer (empty = default output). */
    static juce::String getSavedCaptureDevice();
    static void setSavedCaptureDevice (const juce::String& id);

    // ---- measuring (message thread) ----
    /** deviceId: an OutputDevice id, or empty for the default output. */
    void startSystemAudio (bool autoStopAtEnd, const juce::String& deviceId = {});
    void startFile (const juce::File& file);
    /** The official 30-second preview: Spotify's own for Spotify links, otherwise the same song
        found on Deezer by artist and title (looked up from the link when they are empty). */
    void startPreview (const links::LinkInfo& link, const juce::String& artist, const juce::String& title);
    /** Ends a capture (keeps what was measured) or cancels a file analysis. */
    void stop();

    Mode getMode() const noexcept    { return mode.load(); }
    Phase getPhase() const noexcept  { return phase.load(); }
    float getProgress() const noexcept { return progress.load(); }
    bool isBusy() const noexcept     { return phase.load() == Phase::waiting || phase.load() == Phase::running; }
    juce::String getStatus() const;
    const ReferenceAnalyzer& getAnalyzer() const noexcept { return analyzer; }
    bool getResult (ReferenceMetrics& out, juce::String& problem) const { return analyzer.result (out, problem); }

    struct FileInfo
    {
        juce::String fileName, path, title, artist;
        juce::String previewService; // "Spotify" / "Deezer" when measured from a 30-second preview
        double seconds = 0.0, sampleRate = 0.0, analysisSeconds = 0.0;
        double songSeconds = 0.0;     // the whole song's length (previews), when the service tells
    };
    FileInfo getFileInfo() const;

    // ---- streaming link metadata ----
    void lookUp (const links::LinkInfo& info);
    /** Message thread: true once per finished lookup (ok == false if the service didn't answer). */
    bool takeLookup (links::LinkInfo& forLink, links::Metadata& result);
    bool isLookingUp() const noexcept { return lookupBusy.load(); }

    /** The Add Reference dialog's fields, kept while the plugin window is closed (message thread only). */
    struct Draft
    {
        int source = 0; // 0 = streaming link, 1 = audio file, 2 = this track (DAW)
        juce::String link, name, artist, tag;
        links::LinkInfo info;
        juce::String lookedUp; // link whose metadata has been applied
        bool autoStop = true;
    } draft;

    /** The output being captured (system audio). */
    juce::String getCaptureDeviceName() const;

    /** Tests: answers every fetch instead of the network (url -> body, false = no answer). */
    using FetchHook = std::function<bool (const juce::String& url, juce::MemoryBlock& body)>;
    static FetchHook& fetchHookForTesting()
    {
        static FetchHook hook;
        return hook;
    }

    /** Tests: rewrites every address before it is fetched (to point a test at a local server). */
    using UrlRewrite = std::function<juce::String (const juce::String& url)>;
    static UrlRewrite& urlRewriteForTesting()
    {
        static UrlRewrite rewrite;
        return rewrite;
    }

    /** Splits "Artist - Title" file names; returns false when there is no separator. */
    static bool splitFileName (const juce::String& stem, juce::String& artist, juce::String& title);

private:
    class NetRequest;
    class Worker;
    class LookupThread;

    void setStatus (const juce::String& s);
    void fail (const juce::String& s);
    void captureLoop (Worker& w, bool autoStop, const juce::String& deviceId);
    void fileLoop (Worker& w, const juce::File& file);
    void previewLoop (Worker& w, const links::LinkInfo& link, juce::String artist, juce::String title);
    /** Runs a whole reader through the analyzer; false when cancelled or unreadable (status set). */
    bool analyseReader (Worker& w, juce::AudioFormatReader& reader, const juce::String& what);
    static bool fetch (Worker& w, const juce::String& url, const juce::String& accept, juce::MemoryBlock& out,
                       juce::String& error, size_t maxBytes);
    static juce::String fetchText (Worker& w, const juce::String& url, const juce::String& accept);
    void finishLookup (const links::LinkInfo& info, const links::Metadata& md);

    ReferenceAnalyzer analyzer;
    std::atomic<Mode> mode { Mode::none };
    std::atomic<Phase> phase { Phase::idle };
    std::atomic<float> progress { 0.0f };

    mutable juce::CriticalSection lock;
    juce::String status, captureDeviceName;
    FileInfo fileInfo;

    std::unique_ptr<Worker> worker;

    std::unique_ptr<LookupThread> lookupThread;
    std::vector<std::unique_ptr<LookupThread>> retiredLookups; // superseded requests, left to time out
    juce::String latestLookup;
    std::atomic<bool> lookupBusy { false };
    bool lookupReady = false;
    links::LinkInfo lookupLink;
    links::Metadata lookupResult;

    JUCE_DECLARE_NON_COPYABLE (ReferenceSession)
};
} // namespace coach
