#include "ReferenceSession.h"
#include "AudioLimits.h"
#include <juce_data_structures/juce_data_structures.h>

#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
 #include <mmreg.h>
 #include <mmdeviceapi.h>
 #include <audioclient.h>
#endif

#ifndef AUDIOCOLOR_VERSION
 #define AUDIOCOLOR_VERSION "dev"
#endif

namespace coach
{
namespace
{
/** Every request says plainly who is asking. */
juce::String requestHeaders (const juce::String& accept)
{
    return "Accept: " + accept + "\r\nUser-Agent: UTILITYZER/" AUDIOCOLOR_VERSION " (+https://github.com/BlueFrozen/UTILITYZER)";
}
} // namespace

//==============================================================================
/** One HTTP(S) request that another thread can abort at once. Cancelling a measurement or closing
    the plug-in must never wait for a server that has stopped answering: the request used to block
    for its whole timeout, so stopping waited 6 s and then killed the thread by force - which can
    take the whole host down (a Linux host aborted; Windows can deadlock). */
class ReferenceSession::NetRequest
{
public:
   #if (JUCE_LINUX || JUCE_BSD) && JUCE_USE_CURL && JUCE_LOAD_CURL_SYMBOLS_LAZILY
    /** Linux: the plug-in doesn't link libcurl (so it loads where libcurl.so.4 is missing); JUCE
        opens it when the first request runs - and dereferences a null pointer if there is none.
        Look for it first, with the names JUCE tries. */
    static bool networkLibraryAvailable()
    {
        static const bool available = []
        {
            for (auto* name : { "libcurl.so", "libcurl.so.4", "libcurl.so.3", "libcurl-gnutls.so.4", "libcurl-gnutls.so.3" })
            {
                juce::DynamicLibrary lib;
                if (lib.open (name) && lib.getFunction ("curl_multi_init") != nullptr
                    && lib.getFunction ("curl_easy_setopt") != nullptr)
                    return true;
            }
            return false;
        }();
        return available;
    }
   #else
    static bool networkLibraryAvailable() { return true; }
   #endif

    /** The thread that owns the request. */
    bool get (const juce::String& url, const juce::String& headers, int timeoutMs, size_t maxBytes,
              juce::MemoryBlock& out, juce::String& error)
    {
        out.reset();
        if (! networkLibraryAvailable())
        {
            error = "can't go online: libcurl isn't installed (install your distribution's curl package)";
            return false;
        }
        // always encrypted: a link that says http:// (some catalogue entries still do) is fetched
        // over HTTPS, so nobody on the network can swap the file the decoder reads
        const auto secure = url.startsWithIgnoreCase ("http://") ? "https://" + url.substring (7) : url;
        juce::WebInputStream stream (juce::URL (urlRewriteForTesting() ? urlRewriteForTesting() (secure) : secure), false);
        stream.withExtraHeaders (headers).withConnectionTimeout (timeoutMs).withNumRedirectsToFollow (5);
        {
            const juce::ScopedLock sl (lock);
            if (cancelled)
            {
                error = "cancelled";
                return false;
            }
            active = &stream;
        }
        struct Release
        {
            NetRequest& r;
            ~Release() { const juce::ScopedLock sl (r.lock); r.active = nullptr; }
        } release { *this };

        if (! stream.connect (nullptr) || stream.isError())
        {
            error = isCancelled() ? "cancelled" : "no answer - is the computer online?";
            return false;
        }
        const int answer = stream.getStatusCode();
        if (answer != 0 && answer / 100 != 2)
        {
            error = "the server answered " + juce::String (answer);
            return false;
        }
        juce::HeapBlock<char> buffer (32768);
        for (;;)
        {
            if (isCancelled())
            {
                error = "cancelled";
                return false;
            }
            const int n = stream.read (buffer.get(), 32768);
            if (n <= 0)
                break;
            out.append (buffer.get(), (size_t) n);
            if (out.getSize() > maxBytes)
            {
                error = "unexpectedly large answer";
                return false;
            }
        }
        if (isCancelled())
        {
            error = "cancelled";
            return false;
        }
        if (out.getSize() == 0)
        {
            error = "empty answer";
            return false;
        }
        return true;
    }

    /** Any thread: aborts the request in flight (and any later one) at once. */
    void cancel()
    {
        const juce::ScopedLock sl (lock);
        cancelled = true;
        if (active != nullptr)
            active->cancel();
    }

    bool isCancelled() const
    {
        const juce::ScopedLock sl (lock);
        return cancelled;
    }

private:
    juce::CriticalSection lock;
    juce::WebInputStream* active = nullptr;
    bool cancelled = false;
};

class ReferenceSession::Worker : public juce::Thread
{
public:
    Worker (const juce::String& name, std::function<void (Worker&)> fn) : juce::Thread (name), job (std::move (fn)) {}
    ~Worker() override
    {
        signalThreadShouldExit();
        net.cancel(); // a request waiting on a silent server ends now, not at its timeout
        stopThread (6000);
    }
    void run() override { job (*this); }

    NetRequest net;

private:
    std::function<void (Worker&)> job;
};

class ReferenceSession::LookupThread : public juce::Thread
{
public:
    LookupThread (ReferenceSession& s, links::LinkInfo i) : juce::Thread ("UTILITYZER link lookup"), session (s), info (std::move (i)) {}
    ~LookupThread() override
    {
        abort();
        stopThread (10000);
    }

    /** Any thread: stop at once (superseded, or the plug-in is closing). */
    void abort()
    {
        signalThreadShouldExit();
        net.cancel();
    }

    void run() override
    {
        links::Metadata md;
        const auto address = links::metadataUrl (info);
        if (address.isNotEmpty())
        {
            juce::MemoryBlock body;
            juce::String error;
            if (net.get (address, requestHeaders ("application/json"), 7000, 2u << 20, body, error)
                && ! threadShouldExit())
                md = links::parseMetadata (info, juce::String::fromUTF8 ((const char*) body.getData(), (int) body.getSize()));
        }
        if (! threadShouldExit())
            session.finishLookup (info, md);
    }

private:
    ReferenceSession& session;
    links::LinkInfo info;
    NetRequest net;
};

//==============================================================================
#if JUCE_WINDOWS
namespace
{
// GUIDs spelled out so no import library is needed (values from mmdeviceapi.h / audioclient.h / ksmedia.h)
const CLSID kClsidDeviceEnumerator = { 0xbcde0395, 0xe52f, 0x467c, { 0x8e, 0x3d, 0xc4, 0x57, 0x92, 0x91, 0x69, 0x2e } };
const IID kIidDeviceEnumerator = { 0xa95664d2, 0x9614, 0x4f35, { 0xa7, 0x46, 0xde, 0x8d, 0xb6, 0x36, 0x17, 0xe6 } };
const IID kIidAudioClient = { 0x1cb9ad4c, 0xdbfa, 0x4c32, { 0xb1, 0x78, 0xc2, 0xf5, 0x68, 0xa7, 0x03, 0xb2 } };
const IID kIidCaptureClient = { 0xc8adbd64, 0xe71e, 0x48a0, { 0xa4, 0xde, 0x18, 0x5c, 0x39, 0x5c, 0xd3, 0x17 } };
const GUID kSubtypeFloat = { 0x00000003, 0x0000, 0x0010, { 0x80, 0x00, 0x00, 0xaa, 0x00, 0x38, 0x9b, 0x71 } };
const PROPERTYKEY kFriendlyName = { { 0xa45c254e, 0xdf1c, 0x4efd, { 0x80, 0x20, 0x67, 0xd1, 0x46, 0xa8, 0x50, 0xe0 } }, 14 };

template <typename T>
void release (T*& p)
{
    if (p != nullptr)
        p->Release();
    p = nullptr;
}

juce::String hresult (HRESULT hr)
{
    return " (0x" + juce::String::toHexString ((juce::uint32) hr).paddedLeft ('0', 8).toUpperCase() + ")";
}

juce::String friendlyName (IMMDevice* device)
{
    juce::String name;
    IPropertyStore* props = nullptr;
    if (device != nullptr && SUCCEEDED (device->OpenPropertyStore (STGM_READ, &props)) && props != nullptr)
    {
        PROPVARIANT pv;
        PropVariantInit (&pv);
        if (SUCCEEDED (props->GetValue (kFriendlyName, &pv)) && pv.vt == VT_LPWSTR && pv.pwszVal != nullptr)
            name = juce::String (pv.pwszVal);
        PropVariantClear (&pv);
        props->Release();
    }
    return name;
}

juce::String endpointId (IMMDevice* device)
{
    juce::String id;
    LPWSTR wid = nullptr;
    if (device != nullptr && SUCCEEDED (device->GetId (&wid)) && wid != nullptr)
    {
        id = juce::String (wid);
        CoTaskMemFree (wid);
    }
    return id;
}

/** Shared-mode WASAPI loopback of a playback device (the default one, or the one asked for). */
class LoopbackCapture
{
public:
    ~LoopbackCapture() { close(); }

    bool open (juce::String& error, const juce::String& wantedId)
    {
        const HRESULT co = CoInitializeEx (nullptr, COINIT_MULTITHREADED);
        comInitialised = SUCCEEDED (co);

        HRESULT hr = CoCreateInstance (kClsidDeviceEnumerator, nullptr, CLSCTX_ALL, kIidDeviceEnumerator, (void**) &enumerator);
        if (FAILED (hr)) { error = "Windows audio isn't available" + hresult (hr); return false; }

        if (wantedId.isNotEmpty())
        {
            hr = enumerator->GetDevice (wantedId.toWideCharPointer(), &device);
            DWORD state = 0;
            if (SUCCEEDED (hr) && device != nullptr && SUCCEEDED (device->GetState (&state)) && state != DEVICE_STATE_ACTIVE)
                hr = E_FAIL;
            if (FAILED (hr))
            {
                error = "The output chosen under CAPTURE FROM isn't available any more - pick it again" + hresult (hr);
                return false;
            }
        }
        else
        {
            hr = enumerator->GetDefaultAudioEndpoint (eRender, eConsole, &device);
            if (FAILED (hr)) { error = "No playback device is set up in Windows" + hresult (hr); return false; }
        }

        if (const auto name = friendlyName (device); name.isNotEmpty())
            deviceName = name;

        hr = device->Activate (kIidAudioClient, CLSCTX_ALL, nullptr, (void**) &client);
        if (FAILED (hr)) { error = "Couldn't open " + deviceName + hresult (hr); return false; }

        hr = client->GetMixFormat (&format);
        if (FAILED (hr) || format == nullptr) { error = "Couldn't read the playback format" + hresult (hr); return false; }

        channels = format->nChannels;
        bits = format->wBitsPerSample;
        blockAlign = format->nBlockAlign;
        sampleRate = (double) format->nSamplesPerSec;
        isFloat = format->wFormatTag == WAVE_FORMAT_IEEE_FLOAT;
        if (format->wFormatTag == WAVE_FORMAT_EXTENSIBLE && format->cbSize >= 22)
            isFloat = IsEqualGUID (reinterpret_cast<const WAVEFORMATEXTENSIBLE*> (format)->SubFormat, kSubtypeFloat) != 0;

        if (channels < 1 || blockAlign < 1 || sampleRate < 8000.0 || ! (bits == 16 || bits == 24 || bits == 32 || (isFloat && bits == 64)))
        {
            error = "Unsupported playback format (" + juce::String (bits) + "-bit, " + juce::String (channels) + " ch)";
            return false;
        }

        // 200 ms shared buffer; loopback = capture what this device plays
        hr = client->Initialize (AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_LOOPBACK, 2000000, 0, format, nullptr);
        if (FAILED (hr)) { error = "Windows refused the loopback capture of " + deviceName + hresult (hr); return false; }

        hr = client->GetService (kIidCaptureClient, (void**) &capture);
        if (FAILED (hr)) { error = "Couldn't start the capture" + hresult (hr); return false; }

        hr = client->Start();
        if (FAILED (hr)) { error = "Couldn't start the capture" + hresult (hr); return false; }
        started = true;
        return true;
    }

    /** Reads everything available; returns the number of frames (0 = nothing yet), -1 on error. */
    int read (std::vector<float>& left, std::vector<float>& right, bool& sawSound, juce::String& error)
    {
        int total = 0;
        sawSound = false;
        for (;;)
        {
            UINT32 packet = 0;
            HRESULT hr = capture->GetNextPacketSize (&packet);
            if (FAILED (hr)) { error = "Lost the playback device - did the Windows output change?" + hresult (hr); return -1; }
            if (packet == 0)
                return total;

            BYTE* data = nullptr;
            UINT32 frames = 0;
            DWORD flags = 0;
            hr = capture->GetBuffer (&data, &frames, &flags, nullptr, nullptr);
            if (FAILED (hr)) { error = "Lost the playback device - did the Windows output change?" + hresult (hr); return -1; }

            const size_t base = (size_t) total;
            left.resize (base + frames);
            right.resize (base + frames);
            const bool silent = (flags & AUDCLNT_BUFFERFLAGS_SILENT) != 0 || data == nullptr;
            for (UINT32 f = 0; f < frames; ++f)
            {
                const BYTE* frame = silent ? nullptr : data + (size_t) f * (size_t) blockAlign;
                const float l = silent ? 0.0f : sampleAt (frame, 0);
                const float r = silent ? 0.0f : (channels > 1 ? sampleAt (frame, 1) : l);
                left[base + f] = l;
                right[base + f] = r;
                sawSound = sawSound || std::abs (l) > 1.0e-4f || std::abs (r) > 1.0e-4f;
            }
            capture->ReleaseBuffer (frames);
            total += (int) frames;
        }
    }

    void close()
    {
        if (client != nullptr && started)
            client->Stop();
        started = false;
        release (capture);
        release (client);
        release (device);
        release (enumerator);
        if (format != nullptr)
            CoTaskMemFree (format);
        format = nullptr;
        if (comInitialised)
            CoUninitialize();
        comInitialised = false;
    }

    double sampleRate = 0.0;
    int channels = 0;
    juce::String deviceName { "the playback device" };

private:
    float sampleAt (const BYTE* frame, int ch) const noexcept
    {
        const BYTE* p = frame + (size_t) ch * (size_t) (bits / 8);
        if (isFloat)
        {
            if (bits == 64) { double v; std::memcpy (&v, p, 8); return (float) v; }
            float v;
            std::memcpy (&v, p, 4);
            return v;
        }
        if (bits == 16) { int16_t v; std::memcpy (&v, p, 2); return (float) v / 32768.0f; }
        if (bits == 24)
        {
            const int32_t v = (int32_t) (((uint32_t) p[0] << 8) | ((uint32_t) p[1] << 16) | ((uint32_t) p[2] << 24)) >> 8;
            return (float) v / 8388608.0f;
        }
        int32_t v;
        std::memcpy (&v, p, 4);
        return (float) ((double) v / 2147483648.0);
    }

    IMMDeviceEnumerator* enumerator = nullptr;
    IMMDevice* device = nullptr;
    IAudioClient* client = nullptr;
    IAudioCaptureClient* capture = nullptr;
    WAVEFORMATEX* format = nullptr;
    int bits = 0, blockAlign = 0;
    bool isFloat = false, comInitialised = false, started = false;
};
} // namespace
#endif

//==============================================================================
std::vector<ReferenceSession::OutputDevice> ReferenceSession::playbackDevices()
{
    std::vector<OutputDevice> out;
   #if JUCE_WINDOWS
    const HRESULT co = CoInitializeEx (nullptr, COINIT_APARTMENTTHREADED);
    IMMDeviceEnumerator* enumerator = nullptr;
    if (SUCCEEDED (CoCreateInstance (kClsidDeviceEnumerator, nullptr, CLSCTX_ALL, kIidDeviceEnumerator, (void**) &enumerator)))
    {
        juce::String defaultId;
        IMMDevice* def = nullptr;
        if (SUCCEEDED (enumerator->GetDefaultAudioEndpoint (eRender, eConsole, &def)))
            defaultId = endpointId (def);
        release (def);

        IMMDeviceCollection* devices = nullptr;
        UINT count = 0;
        if (SUCCEEDED (enumerator->EnumAudioEndpoints (eRender, DEVICE_STATE_ACTIVE, &devices)) && devices != nullptr
            && SUCCEEDED (devices->GetCount (&count)))
        {
            for (UINT i = 0; i < count; ++i)
            {
                IMMDevice* d = nullptr;
                if (SUCCEEDED (devices->Item (i, &d)) && d != nullptr)
                {
                    OutputDevice o;
                    o.id = endpointId (d);
                    o.name = friendlyName (d);
                    o.isDefault = o.id == defaultId;
                    if (o.name.isEmpty())
                        o.name = "Output " + juce::String ((int) i + 1);
                    if (o.id.isNotEmpty())
                        out.push_back (o);
                }
                release (d);
            }
        }
        release (devices);
        release (enumerator);
    }
    if (SUCCEEDED (co))
        CoUninitialize();
    std::stable_sort (out.begin(), out.end(), [] (const OutputDevice& a, const OutputDevice& b) { return a.isDefault && ! b.isDefault; });
   #endif
    return out;
}

namespace
{
juce::PropertiesFile::Options settingsOptions()
{
    juce::PropertiesFile::Options o;
    o.applicationName = "AudioColor";
    o.filenameSuffix = ".settings";
    o.folderName = "AudioColor";
    o.osxLibrarySubFolder = "Application Support";
    o.storageFormat = juce::PropertiesFile::storeAsXML;
    return o;
}
} // namespace

juce::String ReferenceSession::getSavedCaptureDevice()
{
    juce::PropertiesFile settings (settingsOptions());
    return settings.getValue ("captureDevice");
}

void ReferenceSession::setSavedCaptureDevice (const juce::String& id)
{
    juce::PropertiesFile settings (settingsOptions());
    if (settings.getValue ("captureDevice") != id)
    {
        settings.setValue ("captureDevice", id);
        settings.saveIfNeeded();
    }
}

ReferenceSession::ReferenceSession() = default;

ReferenceSession::~ReferenceSession()
{
    // abort every request first, so the threads end together instead of one timeout after another
    if (lookupThread != nullptr)
        lookupThread->abort();
    for (auto& t : retiredLookups)
        t->abort();
    worker.reset();
    lookupThread.reset();
    retiredLookups.clear();
}

bool ReferenceSession::systemAudioSupported() noexcept
{
   #if JUCE_WINDOWS
    return true;
   #else
    return false;
   #endif
}

juce::String ReferenceSession::getStatus() const
{
    const juce::ScopedLock sl (lock);
    return status;
}

ReferenceSession::FileInfo ReferenceSession::getFileInfo() const
{
    const juce::ScopedLock sl (lock);
    return fileInfo;
}

juce::String ReferenceSession::getCaptureDeviceName() const
{
    const juce::ScopedLock sl (lock);
    return captureDeviceName;
}

void ReferenceSession::setStatus (const juce::String& s)
{
    const juce::ScopedLock sl (lock);
    status = s;
}

void ReferenceSession::fail (const juce::String& s)
{
    setStatus (s);
    phase.store (Phase::failed);
}

void ReferenceSession::stop()
{
    worker.reset(); // joins: the loops finish their measurement (or cancel a file) on the way out
}

void ReferenceSession::startSystemAudio (bool autoStopAtEnd, const juce::String& deviceId)
{
    stop();
    mode.store (Mode::systemAudio);
    phase.store (Phase::waiting);
    progress.store (0.0f);
    analyzer.prepare (48000.0);
    {
        const juce::ScopedLock sl (lock);
        captureDeviceName = {};
    }
    setStatus ("Starting...");
    worker = std::make_unique<Worker> ("UTILITYZER system audio",
                                       [this, autoStopAtEnd, deviceId] (Worker& w) { captureLoop (w, autoStopAtEnd, deviceId); });
    worker->startThread();
}

void ReferenceSession::startPreview (const links::LinkInfo& link, const juce::String& artist, const juce::String& title)
{
    stop();
    mode.store (Mode::preview);
    phase.store (Phase::waiting);
    progress.store (0.0f);
    analyzer.prepare (44100.0);
    {
        const juce::ScopedLock sl (lock);
        fileInfo = {};
    }
    setStatus ("Finding the official preview...");
    worker = std::make_unique<Worker> ("UTILITYZER preview", [this, link, artist, title] (Worker& w) { previewLoop (w, link, artist, title); });
    worker->startThread();
}

void ReferenceSession::startFile (const juce::File& file)
{
    stop();
    mode.store (Mode::file);
    phase.store (Phase::running);
    progress.store (0.0f);
    {
        const juce::ScopedLock sl (lock);
        fileInfo = {};
        fileInfo.fileName = file.getFileName();
        fileInfo.path = file.getFullPathName();
    }
    setStatus ("Reading " + file.getFileName() + "...");
    worker = std::make_unique<Worker> ("UTILITYZER file analysis", [this, file] (Worker& w) { fileLoop (w, file); });
    worker->startThread();
}

void ReferenceSession::captureLoop (Worker& w, bool autoStop, const juce::String& deviceId)
{
   #if JUCE_WINDOWS
    LoopbackCapture cap;
    juce::String error;
    if (! cap.open (error, deviceId))
    {
        fail (error);
        return;
    }
    {
        const juce::ScopedLock sl (lock);
        captureDeviceName = cap.deviceName;
    }

    analyzer.prepare (cap.sampleRate);
    const juce::String where = cap.deviceName + ", " + juce::String (cap.sampleRate / 1000.0, 1) + " kHz";
    setStatus ("Listening to " + where + " - play the song now");

    std::vector<float> left, right;
    left.reserve (48000);
    right.reserve (48000);
    double lastSound = juce::Time::getMillisecondCounterHiRes();
    bool heard = false;

    while (! w.threadShouldExit())
    {
        w.wait (10);
        bool sound = false;
        const int n = cap.read (left, right, sound, error);
        if (n < 0)
        {
            analyzer.flush();
            fail (error);
            return;
        }
        if (n > 0)
        {
            ml::sanitise (left.data(), n);
            ml::sanitise (right.data(), n);
            analyzer.process (left.data(), cap.channels > 1 ? right.data() : nullptr, n);
        }

        const double now = juce::Time::getMillisecondCounterHiRes();
        if (sound)
        {
            lastSound = now;
            if (! heard)
            {
                heard = true;
                phase.store (Phase::running);
                setStatus ("Measuring " + where);
            }
        }

        // the song is over: 4 s of silence after at least 15 s of music
        if (autoStop && heard && now - lastSound > 4000.0 && analyzer.getBassImpact().integrated.seconds >= 15.0)
        {
            setStatus ("Song finished - measurement complete");
            break;
        }
    }

    cap.close();
    analyzer.flush();
    if (phase.load() != Phase::failed)
    {
        if (heard)
        {
            if (! autoStop || ! getStatus().startsWith ("Song finished"))
                setStatus ("Stopped - measurement complete");
            phase.store (Phase::finished);
        }
        else
        {
            setStatus ("Stopped - no sound reached " + cap.deviceName + ". Is the song playing on this output?");
            phase.store (Phase::failed);
        }
    }
   #else
    juce::ignoreUnused (w, autoStop, deviceId);
    fail ("Measuring the computer's audio needs Windows. Use ANALYSE PREVIEW, AUDIO FILE, or play the song through UTILITYZER and use THIS TRACK.");
   #endif
}

void ReferenceSession::fileLoop (Worker& w, const juce::File& file)
{
    const double t0 = juce::Time::getMillisecondCounterHiRes();
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr)
    {
        fail ("Can't read " + file.getFileName() + ". Supported here: "
              + formats.getWildcardForAllFormats().replace ("*", "").replace (";", " "));
        return;
    }

    const double fs = reader->sampleRate;
    const juce::int64 length = reader->lengthInSamples;
    if (const auto problem = AudioLimits::problemWith (*reader); problem.isNotEmpty())
    {
        fail ("Can't use " + file.getFileName() + ": " + problem);
        return;
    }

    {
        const juce::ScopedLock sl (lock);
        fileInfo.seconds = (double) length / fs;
        fileInfo.sampleRate = fs;
        auto meta = [&reader] (std::initializer_list<const char*> keys)
        {
            for (auto* k : keys)
            {
                const auto v = links::oneLine (reader->metadataValues.getValue (k, {}));
                if (v.isNotEmpty())
                    return v;
            }
            return juce::String();
        };
        fileInfo.title = meta ({ "INAM", "title", "TITLE", "id3title" });
        fileInfo.artist = meta ({ "IART", "artist", "ARTIST", "id3artist" });
        juce::String a, t;
        if (fileInfo.title.isEmpty())
            fileInfo.title = splitFileName (file.getFileNameWithoutExtension(), a, t) ? t : file.getFileNameWithoutExtension();
        if (fileInfo.artist.isEmpty() && splitFileName (file.getFileNameWithoutExtension(), a, t))
            fileInfo.artist = a;
    }

    setStatus ("Analysing " + file.getFileName() + "...");
    if (! analyseReader (w, *reader, file.getFileName()))
        return;
    const double took = (juce::Time::getMillisecondCounterHiRes() - t0) * 0.001;
    {
        const juce::ScopedLock sl (lock);
        fileInfo.analysisSeconds = took;
    }
    setStatus ("Analysed the whole song in " + juce::String (took, 1) + " s");
    phase.store (Phase::finished);
}

bool ReferenceSession::analyseReader (Worker& w, juce::AudioFormatReader& reader, const juce::String& what)
{
    const double fs = reader.sampleRate;
    const juce::int64 length = reader.lengthInSamples;
    const int channels = (int) reader.numChannels;
    if (const auto problem = AudioLimits::problemWith (reader); problem.isNotEmpty())
    {
        fail ("Can't use " + what + ": " + problem);
        return false;
    }
    analyzer.prepare (fs);
    phase.store (Phase::running);

    constexpr int block = 16384;
    juce::AudioBuffer<float> buffer (2, block);
    for (juce::int64 pos = 0; pos < length; pos += block)
    {
        if (w.threadShouldExit())
        {
            setStatus ("Cancelled");
            phase.store (Phase::idle);
            return false;
        }
        const int n = (int) std::min<juce::int64> (block, length - pos);
        if (! reader.read (&buffer, 0, n, pos, true, channels > 1))
        {
            fail ("Read error in " + what);
            return false;
        }
        for (int ch = 0; ch < juce::jmin (2, channels); ++ch)
            ml::sanitise (buffer.getWritePointer (ch), n); // a float file can hold NaN / Inf
        analyzer.process (buffer.getReadPointer (0), channels > 1 ? buffer.getReadPointer (1) : nullptr, n);
        progress.store ((float) ((double) (pos + n) / (double) length));
    }
    analyzer.flush();
    return true;
}

//==============================================================================
bool ReferenceSession::fetch (Worker& w, const juce::String& url, const juce::String& accept, juce::MemoryBlock& out,
                              juce::String& error, size_t maxBytes)
{
    out.reset();
    if (auto& hook = fetchHookForTesting())
    {
        if (w.threadShouldExit())
        {
            error = "cancelled";
            return false;
        }
        const bool ok = hook (url, out) && out.getSize() > 0 && out.getSize() <= maxBytes;
        if (! ok)
            error = "no answer - is the computer online?";
        return ok;
    }
    return w.net.get (url, requestHeaders (accept), 9000, maxBytes, out, error);
}

juce::String ReferenceSession::fetchText (Worker& w, const juce::String& url, const juce::String& accept)
{
    juce::MemoryBlock data;
    juce::String error;
    if (! fetch (w, url, accept, data, error, 6u << 20))
        return {};
    return juce::String::fromUTF8 ((const char*) data.getData(), (int) data.getSize());
}

void ReferenceSession::previewLoop (Worker& w, const links::LinkInfo& link, juce::String artist, juce::String title)
{
    const double t0 = juce::Time::getMillisecondCounterHiRes();
    auto cancelled = [this, &w]
    {
        if (! w.threadShouldExit())
            return false;
        setStatus ("Cancelled");
        phase.store (Phase::idle);
        return true;
    };

    links::PreviewInfo p;
    artist = artist.trim();
    title = title.trim();

    // 1. a Spotify song names its own preview on its page (and in its embed player)
    if (const auto page = links::spotifyPageUrl (link); page.isNotEmpty())
    {
        setStatus ("Asking Spotify for the song's preview...");
        p = links::parseSpotifyPage (fetchText (w, page, "text/html"));
        if (! p.ok && ! cancelled())
        {
            const auto url = links::findPreviewUrl (fetchText (w, "https://open.spotify.com/embed/track/" + link.id, "text/html"));
            if (url.isNotEmpty())
            {
                p.url = url;
                p.ok = true;
            }
        }
        if (title.isEmpty())
            title = p.title;
        if (artist.isEmpty())
            artist = p.artist;
    }
    if (cancelled())
        return;

    // 2. other links: the title and artist from the service, if they are not known yet
    if (! p.ok && title.isEmpty() && link.isValid())
    {
        setStatus ("Looking the song up...");
        const auto address = links::metadataUrl (link);
        if (address.isNotEmpty())
        {
            const auto md = links::parseMetadata (link, fetchText (w, address, "application/json"));
            if (md.ok)
            {
                title = md.title;
                if (artist.isEmpty())
                    artist = md.artist;
            }
        }
        if (cancelled())
            return;
    }

    // 3. the same song in Deezer's open catalogue, by artist and title
    if (! p.ok)
    {
        if (title.isEmpty())
        {
            fail ("Type the song's name (and artist) first, so its preview can be found");
            return;
        }
        setStatus ("Searching Deezer for '" + title + "'" + (artist.isNotEmpty() ? " by " + artist : juce::String()) + "...");
        if (artist.isNotEmpty())
            p = links::pickDeezerPreview (fetchText (w, links::deezerSearchUrl (artist, title, true), "application/json"), artist, title);
        if (! p.ok && ! cancelled())
            p = links::pickDeezerPreview (fetchText (w, links::deezerSearchUrl (artist, title, false), "application/json"), artist, title);
        if (cancelled())
            return;
        if (! p.ok)
        {
            fail ("No official preview of '" + title + "'" + (artist.isNotEmpty() ? " by " + artist : juce::String())
                  + " was found - check the name and artist, or measure the whole song below");
            return;
        }
    }
    if (p.title.isEmpty())
        p.title = title;
    if (p.artist.isEmpty())
        p.artist = artist;

    // 4. fetch the MP3 (about half a megabyte) and decode it in memory - nothing is written to disk
    setStatus ("Fetching the 30-second preview from " + p.service + "...");
    juce::MemoryBlock mp3;
    juce::String error;
    if (! fetch (w, p.url, "audio/mpeg, audio/*", mp3, error, 12u << 20))
    {
        if (! cancelled())
            fail ("Couldn't fetch the preview from " + p.service + ": " + error);
        return;
    }
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (std::make_unique<juce::MemoryInputStream> (std::move (mp3))));
    if (reader == nullptr)
    {
        fail ("Couldn't decode the preview from " + p.service);
        return;
    }
    {
        const juce::ScopedLock sl (lock);
        fileInfo = {};
        fileInfo.fileName = "30-second preview (" + p.service + ")";
        fileInfo.title = links::oneLine (p.title);
        fileInfo.artist = links::oneLine (p.artist);
        fileInfo.previewService = p.service;
        fileInfo.songSeconds = p.seconds;
        fileInfo.sampleRate = reader->sampleRate;
        fileInfo.seconds = reader->sampleRate > 0.0 ? (double) reader->lengthInSamples / reader->sampleRate : 0.0;
    }
    setStatus ("Analysing the preview...");
    if (! analyseReader (w, *reader, "the preview"))
        return;

    const double took = (juce::Time::getMillisecondCounterHiRes() - t0) * 0.001;
    {
        const juce::ScopedLock sl (lock);
        fileInfo.analysisSeconds = took;
    }
    setStatus ("Analysed the official preview from " + p.service + " in " + juce::String (took, 1) + " s");
    phase.store (Phase::finished);
}

bool ReferenceSession::splitFileName (const juce::String& stem, juce::String& artist, juce::String& title)
{
    const int i = stem.indexOf (" - ");
    if (i <= 0)
        return false;
    artist = stem.substring (0, i).trim();
    title = stem.substring (i + 3).trim();
    // "01 - Title" track numbers are not artists
    if (artist.containsOnly ("0123456789. "))
    {
        artist = {};
        return false;
    }
    return artist.isNotEmpty() && title.isNotEmpty();
}

//==============================================================================
void ReferenceSession::lookUp (const links::LinkInfo& info)
{
    // never wait for a request that is still in flight: retire it and ignore its answer
    retiredLookups.erase (std::remove_if (retiredLookups.begin(), retiredLookups.end(),
                                          [] (const std::unique_ptr<LookupThread>& t) { return ! t->isThreadRunning(); }),
                          retiredLookups.end());
    if (lookupThread != nullptr)
    {
        lookupThread->abort();
        retiredLookups.push_back (std::move (lookupThread));
    }
    {
        const juce::ScopedLock sl (lock);
        lookupReady = false;
        latestLookup = info.url;
    }
    lookupBusy.store (true);
    lookupThread = std::make_unique<LookupThread> (*this, info);
    lookupThread->startThread();
}

void ReferenceSession::finishLookup (const links::LinkInfo& info, const links::Metadata& md)
{
    const juce::ScopedLock sl (lock);
    if (info.url != latestLookup)
        return; // superseded
    lookupLink = info;
    lookupResult = md;
    lookupReady = true;
    lookupBusy.store (false);
}

bool ReferenceSession::takeLookup (links::LinkInfo& forLink, links::Metadata& result)
{
    const juce::ScopedLock sl (lock);
    if (! lookupReady)
        return false;
    lookupReady = false;
    forLink = lookupLink;
    result = lookupResult;
    return true;
}
} // namespace coach
