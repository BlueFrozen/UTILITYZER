#pragma once

#include <juce_core/juce_core.h>

/** Streaming links for reference songs: recognise a pasted Spotify / Apple Music / TIDAL /
    YouTube Music / YouTube / SoundCloud link, build the public metadata request for it
    (oEmbed, or Apple's iTunes lookup) and read the title / artist / genre from the reply.
    No audio is ever fetched from these services: the song is measured while it plays. */
namespace coach::links
{
enum class Service { none = 0, spotify, appleMusic, tidal, youtubeMusic, youtube, soundcloud };

inline juce::String serviceName (Service s)
{
    switch (s)
    {
        case Service::spotify:      return "Spotify";
        case Service::appleMusic:   return "Apple Music";
        case Service::tidal:        return "TIDAL";
        case Service::youtubeMusic: return "YouTube Music";
        case Service::youtube:      return "YouTube";
        case Service::soundcloud:   return "SoundCloud";
        case Service::none:         break;
    }
    return {};
}

/** Stable key for the reference library file. */
inline juce::String serviceKey (Service s)
{
    switch (s)
    {
        case Service::spotify:      return "spotify";
        case Service::appleMusic:   return "applemusic";
        case Service::tidal:        return "tidal";
        case Service::youtubeMusic: return "youtubemusic";
        case Service::youtube:      return "youtube";
        case Service::soundcloud:   return "soundcloud";
        case Service::none:         break;
    }
    return {};
}

inline Service serviceFromKey (const juce::String& key)
{
    const auto k = key.upToFirstOccurrenceOf ("-preview", false, false); // "spotify-preview": measured from the preview
    for (auto s : { Service::spotify, Service::appleMusic, Service::tidal, Service::youtubeMusic, Service::youtube, Service::soundcloud })
        if (serviceKey (s) == k)
            return s;
    return Service::none;
}

struct LinkInfo
{
    Service service = Service::none;
    juce::String kind;    // "track", "video", "album", "playlist", "artist", "episode", "show" or "link" (short link)
    juce::String id;
    juce::String country; // Apple Music storefront, e.g. "us"
    juce::String url;     // cleaned link to open (tracking parameters removed)

    bool isValid() const noexcept { return service != Service::none && id.isNotEmpty(); }
    bool isSong() const noexcept  { return kind == "track" || kind == "video" || kind == "link"; }
};

struct Metadata
{
    juce::String title, artist, genre;
    double seconds = 0.0;
    bool ok = false;
};

//==============================================================================
/** For one-line fields and lists: pasted text, song tags and web pages can hold line breaks, tabs and
    other control characters. Each run of them becomes one space. */
inline juce::String oneLine (const juce::String& text, int maxLength = 300)
{
    juce::String out;
    int length = 0;
    bool gap = false;
    for (auto p = text.getCharPointer(); ! p.isEmpty() && length < maxLength;)
    {
        const auto c = p.getAndAdvance();
        if (c <= 32 || (c >= 0x7f && c <= 0xa0) || c == 0x2028 || c == 0x2029 || juce::CharacterFunctions::isWhitespace (c))
        {
            gap = length > 0;
            continue;
        }
        if (gap)
        {
            if (length + 2 > maxLength)
                break;
            out += ' ';
            ++length;
            gap = false;
        }
        out += c;
        ++length;
    }
    return out;
}

/** The first link in a text ("A Song by Some Artist", a line break, "https://...", another one), or its
    first word if there is none. */
inline juce::String firstLink (juce::String text)
{
    const int https = text.indexOfIgnoreCase ("https://"), http = text.indexOfIgnoreCase ("http://");
    if (const int start = https < 0 ? http : http < 0 ? https : juce::jmin (http, https); start > 0)
        text = text.substring (start);
    text = text.trimStart();
    if (const int end = text.indexOfAnyOf (" \t\r\n"); end >= 0)
        text = text.substring (0, end);
    return text.trimCharactersAtStart ("<\"'(").trimCharactersAtEnd (">\"').,;");
}

namespace detail
{
struct Parts
{
    juce::String host;
    juce::StringArray path;
    juce::StringPairArray query;
    juce::String raw;
};

inline Parts split (const juce::String& text)
{
    Parts p;
    p.raw = text;

    auto rest = text.contains ("://") ? text.fromFirstOccurrenceOf ("://", false, false) : text;
    const int hostEnd = rest.indexOfAnyOf ("/?#");
    p.host = (hostEnd < 0 ? rest : rest.substring (0, hostEnd)).toLowerCase().upToFirstOccurrenceOf (":", false, false);
    for (auto prefix : { "www.", "m." })
        if (p.host.startsWith (prefix))
            p.host = p.host.fromFirstOccurrenceOf (prefix, false, false);

    const auto after = hostEnd < 0 ? juce::String() : rest.substring (hostEnd);
    const auto pathPart = after.upToFirstOccurrenceOf ("?", false, false).upToFirstOccurrenceOf ("#", false, false);
    const auto queryPart = after.fromFirstOccurrenceOf ("?", false, false).upToFirstOccurrenceOf ("#", false, false);

    p.path.addTokens (pathPart, "/", "");
    p.path.removeEmptyStrings();
    for (auto& kv : juce::StringArray::fromTokens (queryPart, "&", ""))
        if (kv.isNotEmpty())
            p.query.set (kv.upToFirstOccurrenceOf ("=", false, false),
                         juce::URL::removeEscapeChars (kv.fromFirstOccurrenceOf ("=", false, false)));
    return p;
}

inline bool isYouTubeId (const juce::String& s)
{
    return s.length() == 11 && s.containsOnly ("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-");
}

inline juce::String escape (const juce::String& s) { return juce::URL::addEscapeChars (s, true); }
} // namespace detail

//==============================================================================
inline LinkInfo parseLink (const juce::String& text)
{
    LinkInfo info;
    const auto link = firstLink (text);

    // spotify:track:<id> URIs from the desktop app
    if (link.startsWithIgnoreCase ("spotify:"))
    {
        auto bits = juce::StringArray::fromTokens (link, ":", "");
        if (bits.size() >= 3)
        {
            info.service = Service::spotify;
            info.kind = bits[1].toLowerCase();
            info.id = bits[2];
            info.url = "https://open.spotify.com/" + info.kind + "/" + info.id;
        }
        return info;
    }

    const auto p = detail::split (link);
    const auto& h = p.host;
    auto path = p.path;

    // ---- Spotify ----
    if (h == "open.spotify.com" || h == "play.spotify.com")
    {
        while (! path.isEmpty() && (path[0].startsWith ("intl-") || path[0] == "embed" || path[0] == "user"))
            path.remove (0);
        if (path.size() >= 2)
        {
            info.service = Service::spotify;
            info.kind = path[0].toLowerCase();
            info.id = path[1];
            info.url = "https://open.spotify.com/" + info.kind + "/" + info.id;
        }
        return info;
    }
    if (h == "spotify.link" || h == "spotify.app.link")
    {
        if (! path.isEmpty())
        {
            info.service = Service::spotify;
            info.kind = "link";
            info.id = path[0];
            info.url = "https://" + h + "/" + path[0];
        }
        return info;
    }

    // ---- Apple Music ----
    if (h == "music.apple.com" || h == "geo.music.apple.com" || h == "embed.music.apple.com" || h == "itunes.apple.com")
    {
        if (! path.isEmpty() && path[0].length() == 2)
        {
            info.country = path[0].toLowerCase();
            path.remove (0);
        }
        if (path.isEmpty())
            return info;

        const auto type = path[0].toLowerCase();
        auto lastId = [&path]
        {
            for (int i = path.size(); --i >= 1;)
            {
                auto s = path[i];
                if (s.startsWith ("id"))
                    s = s.substring (2);
                if (s.isNotEmpty() && s.containsOnly ("0123456789"))
                    return s;
            }
            return juce::String();
        };

        info.service = Service::appleMusic;
        const auto songId = p.query.getValue ("i", {});
        if (type == "album" && songId.isNotEmpty())
        {
            info.kind = "track";
            info.id = songId;
        }
        else
        {
            info.kind = type == "song" ? "track" : type == "music-video" ? "video" : type;
            info.id = lastId();
        }

        info.url = "https://music.apple.com/" + (info.country.isNotEmpty() ? info.country + "/" : juce::String())
                   + path.joinIntoString ("/") + (songId.isNotEmpty() ? "?i=" + songId : juce::String());
        if (info.id.isEmpty())
            info.service = Service::none;
        return info;
    }

    // ---- TIDAL ----
    if (h == "tidal.com" || h == "listen.tidal.com" || h == "embed.tidal.com" || h == "stage.tidal.com")
    {
        if (! path.isEmpty() && path[0] == "browse")
            path.remove (0);
        // .../album/<id>/track/<id> -> the track
        for (int i = path.size() - 2; i >= 0; --i)
        {
            auto type = path[i].toLowerCase();
            if (type.endsWith ("s"))
                type = type.dropLastCharacters (1); // embed.tidal.com/tracks/<id>
            if (juce::StringArray { "track", "video", "album", "playlist", "artist", "mix" }.contains (type)
                && path[i + 1].isNotEmpty())
            {
                info.service = Service::tidal;
                info.kind = type;
                info.id = path[i + 1];
                info.url = "https://tidal.com/" + type + "/" + info.id;
                return info;
            }
        }
        return info;
    }

    // ---- YouTube Music / YouTube ----
    const bool ytMusic = h == "music.youtube.com";
    if (ytMusic || h == "youtube.com" || h == "youtu.be" || h == "youtube-nocookie.com")
    {
        info.service = ytMusic ? Service::youtubeMusic : Service::youtube;
        const auto v = p.query.getValue ("v", {});
        const auto list = p.query.getValue ("list", {});

        if (h == "youtu.be" && ! path.isEmpty())
            info.id = path[0];
        else if (detail::isYouTubeId (v))
            info.id = v;
        else if (path.size() >= 2 && juce::StringArray { "shorts", "embed", "live", "v", "e" }.contains (path[0]))
            info.id = path[1];

        if (detail::isYouTubeId (info.id))
        {
            info.kind = ytMusic ? "track" : "video";
            info.url = (ytMusic ? "https://music.youtube.com/watch?v=" : "https://www.youtube.com/watch?v=") + info.id;
        }
        else if (list.isNotEmpty())
        {
            info.kind = "playlist";
            info.id = list;
            info.url = (ytMusic ? "https://music.youtube.com/playlist?list=" : "https://www.youtube.com/playlist?list=") + list;
        }
        else
        {
            info = {};
        }
        return info;
    }

    // ---- SoundCloud ----
    if (h == "soundcloud.com" || h == "on.soundcloud.com")
    {
        if (path.isEmpty())
            return info;
        info.service = Service::soundcloud;
        if (h == "on.soundcloud.com")
        {
            info.kind = "link";
            info.id = path[0];
            info.url = "https://on.soundcloud.com/" + path[0];
            return info;
        }
        static const juce::StringArray reserved { "discover", "search", "you", "stream", "charts", "upload", "pages",
                                                  "jobs", "feed", "messages", "notifications", "settings", "terms-of-use" };
        if (reserved.contains (path[0].toLowerCase()))
            return {};
        info.id = path.joinIntoString ("/");
        info.kind = path.size() == 1 ? "artist" : (path[1] == "sets" ? "playlist" : "track");
        info.url = "https://soundcloud.com/" + info.id;
        return info;
    }

    return info;
}

//==============================================================================
/** Public, key-free metadata endpoint for a link (empty when there is none). */
inline juce::String metadataUrl (const LinkInfo& info)
{
    using detail::escape;
    switch (info.service)
    {
        case Service::spotify:
            return "https://open.spotify.com/oembed?url=" + escape (info.url);
        case Service::appleMusic:
            return "https://itunes.apple.com/lookup?id=" + info.id + "&country=" + (info.country.isNotEmpty() ? info.country : "us");
        case Service::tidal:
            return "https://oembed.tidal.com/?url=" + escape ("https://tidal.com/" + info.kind + "/" + info.id);
        case Service::youtube:
        case Service::youtubeMusic:
            return "https://www.youtube.com/oembed?format=json&url="
                   + escape (info.kind == "playlist" ? "https://www.youtube.com/playlist?list=" + info.id
                                                     : "https://www.youtube.com/watch?v=" + info.id);
        case Service::soundcloud:
            return "https://soundcloud.com/oembed?format=json&url=" + escape (info.url);
        case Service::none:
            break;
    }
    return {};
}

//==============================================================================
namespace detail
{
/** "Song (Official Video) [HD]" -> "Song". Whole words only, so "(Childhood Remix)" stays. */
inline juce::String stripVideoTags (juce::String t)
{
    static const juce::StringArray words { "official", "lyric", "lyrics", "visualizer", "visualiser", "audio", "video",
                                           "hd", "hq", "4k", "mv", "explicit", "clip", "videoclip" };
    for (int guard = 0; guard < 8; ++guard)
    {
        bool removed = false;
        for (auto [open, close] : { std::pair<juce::juce_wchar, juce::juce_wchar> { '(', ')' }, { '[', ']' } })
        {
            const int a = t.lastIndexOfChar (open);
            const int b = a >= 0 ? t.indexOfChar (a, close) : -1;
            if (a < 0 || b < 0)
                continue;
            const auto inside = juce::StringArray::fromTokens (t.substring (a + 1, b).toLowerCase(), " -_/.,:+&", "");
            for (auto& w : inside)
                if (words.contains (w))
                {
                    t = (t.substring (0, a) + t.substring (b + 1)).trim();
                    removed = true;
                    break;
                }
        }
        if (! removed)
            break;
    }
    return t.trim();
}

inline bool splitArtistTitle (const juce::String& t, juce::String& artist, juce::String& title)
{
    for (auto sep : { juce::String (" - "), juce::String (juce::CharPointer_UTF8 (" \xe2\x80\x93 ")), juce::String (juce::CharPointer_UTF8 (" \xe2\x80\x94 ")) })
    {
        const int i = t.indexOf (sep);
        if (i > 0)
        {
            artist = t.substring (0, i).trim();
            title = t.substring (i + sep.length()).trim();
            return artist.isNotEmpty() && title.isNotEmpty();
        }
    }
    return false;
}
} // namespace detail

inline Metadata parseMetadata (const LinkInfo& info, const juce::String& body)
{
    Metadata md;
    const auto json = juce::JSON::parse (body);
    if (! json.isObject())
        return md;

    if (info.service == Service::appleMusic)
    {
        const auto& results = json["results"];
        if (results.isArray() && results.size() > 0)
        {
            const auto& r = results[0];
            md.title = r["trackName"].toString();
            if (md.title.isEmpty())
                md.title = r["collectionName"].toString();
            md.artist = r["artistName"].toString();
            md.genre = r["primaryGenreName"].toString();
            md.seconds = (double) r["trackTimeMillis"] / 1000.0;
        }
    }
    else
    {
        md.title = json["title"].toString().trim();
        auto author = json["author_name"].toString().trim();

        if (info.service == Service::youtube || info.service == Service::youtubeMusic)
        {
            md.title = detail::stripVideoTags (md.title);
            const bool topicChannel = author.endsWith (" - Topic");
            if (topicChannel)
                author = author.dropLastCharacters (8).trim();
            juce::String a, t;
            if (! topicChannel && detail::splitArtistTitle (md.title, a, t))
            {
                md.artist = a;
                md.title = t;
            }
            else
            {
                md.artist = author;
            }
        }
        else if (info.service == Service::soundcloud)
        {
            md.artist = author;
            if (author.isNotEmpty() && md.title.endsWith (" by " + author))
                md.title = md.title.dropLastCharacters (author.length() + 4).trim();
        }
        else
        {
            md.artist = author; // Spotify's oEmbed has no artist; TIDAL may
        }
    }

    md.title = oneLine (md.title);
    md.artist = oneLine (md.artist);
    md.ok = md.title.isNotEmpty();
    return md;
}
//==============================================================================
// Instant analysis from the official 30-second preview.
// Streaming services only give whole songs to their own players, but they publish a 30-second
// MP3 preview: Spotify on the song's page (og:audio), Deezer through its open search API for the
// same song found by name. Only the preview is fetched, analysed in memory and deleted.

namespace detail
{
inline juce::String htmlDecode (juce::String s)
{
    return s.replace ("&amp;", "&").replace ("&quot;", "\"").replace ("&#x27;", "'").replace ("&#39;", "'")
            .replace ("&lt;", "<").replace ("&gt;", ">").replace ("&nbsp;", " ");
}

/** property/name -> content of every <meta> tag (attribute order and quotes as they come). */
inline juce::StringPairArray metaTags (const juce::String& html)
{
    juce::StringPairArray out;
    auto attr = [] (const juce::String& tag, const juce::String& name)
    {
        for (auto quote : { juce::String ("\""), juce::String ("'") })
        {
            const auto key = name + "=" + quote;
            const int i = tag.indexOfIgnoreCase (key);
            if (i >= 0)
            {
                const int start = i + key.length();
                const int end = tag.indexOf (start, quote);
                if (end > start)
                    return tag.substring (start, end);
            }
        }
        return juce::String();
    };
    int pos = 0;
    for (int guard = 0; guard < 400; ++guard)
    {
        const int a = html.indexOfIgnoreCase (pos, "<meta ");
        if (a < 0)
            break;
        const int b = html.indexOf (a, ">");
        if (b < 0)
            break;
        const auto tag = html.substring (a, b);
        auto key = attr (tag, "property");
        if (key.isEmpty())
            key = attr (tag, "name");
        const auto content = attr (tag, "content");
        if (key.isNotEmpty() && ! out.containsKey (key))
            out.set (key, htmlDecode (content));
        pos = b;
    }
    return out;
}

/** Latin letters without their accents, so names compare the same however a service spells them. */
inline juce::juce_wchar foldAccent (juce::juce_wchar c) noexcept
{
    // U+00C0..U+00FF, then U+0100..U+017F (Latin Extended-A); '*' = not a letter
    static constexpr char latin1[] = "aaaaaaaceeeeiiiidnooooo*ouuuuytsaaaaaaaceeeeiiiidnooooo*ouuuuyty";
    static constexpr char extendedA[] = "aaaaaaccccccccddddeeeeeeeeeegggggggghhhhiiiiiiiiiiiijjkkklllllll"
                                   "lllnnnnnnnnnoooooooorrrrrrssssssssttttttuuuuuuuuuuuuwwyyyzzzzzzs";
    static_assert (sizeof (latin1) == 64 + 1 && sizeof (extendedA) == 128 + 1, "one letter per code point");
    if (c >= 0xc0 && c <= 0xff)
        return latin1[c - 0xc0] == '*' ? c : (juce::juce_wchar) latin1[c - 0xc0];
    if (c >= 0x100 && c <= 0x17f)
        return (juce::juce_wchar) extendedA[c - 0x100];
    return c;
}

/** Comparable words of a title or artist: lower case, without (feat. ...), [Remastered], " - Radio Edit". */
inline juce::StringArray words (juce::String s)
{
    {
        juce::String folded;
        for (auto c : s)
            folded << foldAccent (c);
        s = folded.toLowerCase();
    }
    for (auto [open, close] : { std::pair<juce::juce_wchar, juce::juce_wchar> { '(', ')' }, { '[', ']' } })
        for (int guard = 0; guard < 6; ++guard)
        {
            const int a = s.indexOfChar (open);
            const int b = a >= 0 ? s.indexOfChar (a, close) : -1;
            if (a < 0 || b < 0)
                break;
            s = s.substring (0, a) + " " + s.substring (b + 1);
        }
    const int dash = s.indexOf (" - ");
    if (dash > 0)
        s = s.substring (0, dash);
    for (auto tag : { " feat. ", " feat ", " ft. ", " ft ", " featuring " })
    {
        const int i = s.indexOf (tag);
        if (i > 0)
            s = s.substring (0, i);
    }
    juce::String clean;
    for (auto c : s)
        clean << (juce::CharacterFunctions::isLetterOrDigit (c) ? c : (juce::juce_wchar) ' ');
    auto w = juce::StringArray::fromTokens (clean, " ", "");
    w.removeEmptyStrings();
    return w;
}

/** Words that mark another recording of the song (live, remix, cover...): a result that has one the
    request doesn't is a different recording. */
inline int versionMismatches (const juce::String& wanted, const juce::String& candidate)
{
    static const juce::StringArray tags { "live", "remix", "rmx", "cover", "karaoke", "instrumental", "acoustic", "sped", "slowed",
                                          "nightcore", "reverb", "demo", "unplugged", "tribute", "originally", "8d", "bootleg",
                                          "mashup", "vip", "extended", "orchestral", "piano" };
    auto wantedWords = juce::StringArray::fromTokens (wanted.toLowerCase(), " ()[]-.,!?/:;\"'", "");
    auto candidateWords = juce::StringArray::fromTokens (candidate.toLowerCase(), " ()[]-.,!?/:;\"'", "");
    int n = 0;
    for (auto& t : tags)
        if (candidateWords.contains (t) && ! wantedWords.contains (t))
            ++n;
    return n;
}

/** Shared words / the longer list's length (1 = same words). */
inline float overlap (const juce::StringArray& want, const juce::StringArray& got)
{
    if (want.isEmpty() || got.isEmpty())
        return 0.0f;
    int hit = 0;
    for (auto& w : want)
        if (got.contains (w))
            ++hit;
    return (float) hit / (float) juce::jmax (want.size(), got.size());
}
} // namespace detail

struct PreviewInfo
{
    juce::String title, artist, url, service;
    double seconds = 0.0; // the whole song's length, when known
    bool ok = false;
};

/** The song's own page on Spotify (it carries the preview). Empty for other links. */
inline juce::String spotifyPageUrl (const LinkInfo& info)
{
    return info.service == Service::spotify && info.kind == "track" && info.id.isNotEmpty()
               ? "https://open.spotify.com/track/" + info.id
               : juce::String();
}

/** The first Spotify preview address anywhere in a page (the embed player keeps it in its JSON). */
inline juce::String findPreviewUrl (const juce::String& html)
{
    const int i = html.indexOf ("https://p.scdn.co/mp3-preview/");
    if (i < 0)
        return {};
    // (one pass: html[n] and length() walk the UTF-8 text from its start each time, which made a
    //  long tail after the address quadratic - minutes for a few MB, with no way to cancel)
    const auto rest = html.substring (i);
    const int end = rest.indexOfAnyOf ("\"'<> \\\n\r\t&");
    return end < 0 ? rest : rest.substring (0, end);
}

/** og:audio (the 30-second MP3), og:title, music:musician_description and music:duration. */
inline PreviewInfo parseSpotifyPage (const juce::String& html)
{
    PreviewInfo p;
    const auto meta = detail::metaTags (html);
    p.url = meta["og:audio"].trim();
    if (! p.url.containsIgnoreCase ("scdn.co") && ! p.url.endsWithIgnoreCase (".mp3"))
        p.url = findPreviewUrl (html);
    p.title = meta["og:title"].trim();
    p.artist = meta["music:musician_description"].trim();
    if (p.artist.isEmpty()) // "Daft Punk · Discovery · Song · 2001"
        p.artist = meta["og:description"].upToFirstOccurrenceOf (juce::String (juce::CharPointer_UTF8 (" \xc2\xb7 ")), false, false).trim();
    p.seconds = meta["music:duration"].getDoubleValue();
    p.service = "Spotify";
    p.ok = p.url.startsWithIgnoreCase ("https://") || p.url.startsWithIgnoreCase ("http://");
    return p;
}

/** Deezer's open search: strict (artist:"..." track:"...") or plain words. */
inline juce::String deezerSearchUrl (const juce::String& artist, const juce::String& title, bool strict)
{
    const auto q = strict && artist.isNotEmpty() ? "artist:\"" + artist.trim() + "\" track:\"" + title.trim() + "\""
                                                 : (artist.trim() + " " + title.trim()).trim();
    return "https://api.deezer.com/search?limit=15&q=" + detail::escape (q);
}

/** The result that is the same song: its title must share most words with the one asked for,
    and (when an artist is known) the artist too. */
inline PreviewInfo pickDeezerPreview (const juce::String& body, const juce::String& artist, const juce::String& title)
{
    PreviewInfo best;
    const auto json = juce::JSON::parse (body);
    const auto& data = json["data"];
    if (! data.isArray())
        return best;
    const auto wantTitle = detail::words (title), wantArtist = detail::words (artist);
    float bestScore = 0.0f;
    for (int i = 0; i < data.size(); ++i)
    {
        const auto& d = data[i];
        const auto url = d["preview"].toString();
        if (! url.startsWithIgnoreCase ("http"))
            continue;
        const auto t = d["title"].toString(), ts = d["title_short"].toString(), a = d["artist"]["name"].toString();
        const float st = juce::jmax (detail::overlap (wantTitle, detail::words (t)), detail::overlap (wantTitle, detail::words (ts)));
        const float sa = wantArtist.isEmpty() ? 0.0f : detail::overlap (wantArtist, detail::words (a));
        if (st < 0.6f || (! wantArtist.isEmpty() && sa < 0.5f))
            continue;
        const float score = 2.0f * st + sa - 0.6f * (float) detail::versionMismatches (title, t + " " + d["title_version"].toString());
        if (score > bestScore)
        {
            bestScore = score;
            best.title = ts.isNotEmpty() ? ts : t;
            best.artist = a;
            best.url = url;
            best.seconds = (double) d["duration"];
            best.service = "Deezer";
            best.ok = true;
        }
    }
    return best;
}
} // namespace coach::links
