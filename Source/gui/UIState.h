#pragma once

#include <juce_data_structures/juce_data_structures.h>
#include <cmath>

/** Keys + defaults for display-only settings stored in AudioColorProcessor::uiState. */
namespace ui
{
// View modes for the analyzers (independent of what you hear)
enum ViewMode { viewStereo = 0, viewLeft, viewRight, viewMid, viewSide, viewMidSide, numViewModes };

inline const juce::Identifier viewMode       { "viewMode" };
inline const juce::Identifier fftOrder       { "fftOrder" };        // 11..15
inline const juce::Identifier tilt           { "tilt" };            // combo id 1..4 => 0, 3, 4.5, 6 dB/oct
inline const juce::Identifier response       { "response" };        // release ms
inline const juce::Identifier rangeDb        { "rangeDb" };         // 60 / 90 / 120
inline const juce::Identifier peakHold       { "peakHold" };
inline const juce::Identifier scopeWindowMs  { "scopeWindowMs" };
inline const juce::Identifier scopeRefreshHz { "scopeRefreshHz" };
inline const juce::Identifier scopeTrigger   { "scopeTrigger" };
inline const juce::Identifier scopeFreeze    { "scopeFreeze" };
inline const juce::Identifier scopeZoom      { "scopeZoom" };
inline const juce::Identifier lufsTarget     { "lufsTarget" };      // combo id 1..5
inline const juce::Identifier coachMode      { "coachMode" };       // 1 = whole song, 2 = last seconds
inline const juce::Identifier coachTab       { "coachTab" };        // 0 = coach, 1 = compare
inline const juce::Identifier target         { "target" };          // "preset:<name>", "avg:<tag>", "ref:<id>"
inline const juce::Identifier page           { "page" };            // 0 = analyzer, 1 = utility
inline const juce::Identifier uiScale        { "uiScale" };         // window zoom (0 = pick from the screen)
inline constexpr double minUiScale = 0.6, maxUiScale = 6.0;          // the zoom's range (6x: an 8K screen)
inline const juce::Identifier uiScaleUser    { "uiScaleUser" };     // true: the user chose that zoom by resizing
inline const juce::Identifier stateVersion   { "stateVersion" };    // 2 since 1.5.2 (see migrate)
inline const juce::Identifier bassView       { "bassView" };        // 0 = spectrum, 1 = genres, 2 = tips
inline const juce::Identifier bassGear       { "bassGear" };        // index into coach::gearList()
inline const juce::Identifier abFile         { "abFile" };          // full path of the A/B reference file
inline const juce::Identifier abMode         { "abMode" };          // ReferencePlayer::Mode
inline const juce::Identifier abCue          { "abCue" };           // cue point, seconds
inline const juce::Identifier abMatch        { "abMatch" };         // loudness-match the reference
inline const juce::Identifier bassFftOrder   { "bassFftOrder" };    // Bass Room FFT, 10..14 (at the ~3 kHz bass rate)
inline const juce::Identifier bassResponse   { "bassResponse" };    // Bass Room spectrum release, ms

/** A session saved by an older version: call before ensureDefaults when a state is loaded.
    - its window size was never the user's choice (every window opened at the minimum: a bug), so
      it opens at the default size now; a size the user drags to is remembered from now on
    - the oscilloscope still on the old defaults (40 ms, 185 Hz) moves to the new ones (2 s, 240 Hz) */
inline void migrate (juce::ValueTree& t)
{
    if (t.hasProperty (stateVersion) && (int) t.getProperty (stateVersion) >= 2)
        return;
    t.setProperty (uiScaleUser, false, nullptr);
    t.setProperty (uiScale, 0.0, nullptr);
    if (std::abs ((double) t.getProperty (scopeWindowMs, 40.0) - 40.0) < 1.0e-9)
        t.setProperty (scopeWindowMs, 2000.0, nullptr);
    if (std::abs ((double) t.getProperty (scopeRefreshHz, 185.0) - 185.0) < 1.0e-9)
        t.setProperty (scopeRefreshHz, 240.0, nullptr);
    t.setProperty (stateVersion, 2, nullptr);
}

inline void ensureDefaults (juce::ValueTree& t)
{
    auto def = [&t] (const juce::Identifier& id, const juce::var& v)
    {
        if (! t.hasProperty (id))
            t.setProperty (id, v, nullptr);
    };
    def (viewMode, (int) viewStereo);
    def (fftOrder, 13);
    def (tilt, 3);
    def (response, 350.0);
    def (rangeDb, 90);
    def (peakHold, true);
    def (scopeWindowMs, 2000.0);
    def (scopeRefreshHz, 240.0);
    def (scopeTrigger, true);
    def (scopeFreeze, false);
    def (scopeZoom, 1.0);
    def (lufsTarget, 1);
    def (coachMode, 1);
    def (coachTab, 0);
    def (target, "preset:EDM / Big Room / Future Bass");
    def (page, 0);
    def (uiScale, 0.0);
    def (bassView, 0);
    def (bassGear, 0);
    def (abFile, juce::String());
    def (abMode, 0);
    def (abCue, 0.0);
    def (abMatch, true);
    def (bassFftOrder, 12);
    def (bassResponse, 400.0);
    def (uiScaleUser, false);
    def (stateVersion, 2);

    // a damaged or foreign session: bring every value back into range (a 0 dB range divided by zero,
    // an FFT size the menu doesn't offer re-allocated the analyzer on every frame). A saved session
    // hands every value back as text ("14": XML has no types) - a number all the same; "nan", "inf"
    // or words are not. Values are stored as numbers again.
    auto number = [] (const juce::var& v, double& out)
    {
        if (v.isInt() || v.isInt64() || v.isDouble() || v.isBool())
            out = (double) v;
        else if (const auto s = v.toString().trim(); v.isString() && s.isNotEmpty() && s.containsOnly ("0123456789+-.eE"))
            out = s.getDoubleValue();
        else
            return false;
        return std::isfinite (out);
    };
    auto clampInt = [&t, number] (const juce::Identifier& id, int lo, int hi, int fallback)
    {
        const auto v = t.getProperty (id);
        double x = 0.0;
        const int value = number (v, x) && x >= lo && x <= hi ? (int) x : fallback;
        if (! (v.isInt() && (int) v == value))
            t.setProperty (id, value, nullptr);
    };
    auto clampDouble = [&t, number] (const juce::Identifier& id, double lo, double hi, double fallback)
    {
        const auto v = t.getProperty (id);
        double x = 0.0;
        const double value = number (v, x) && x >= lo && x <= hi ? x : fallback;
        if (! (v.isDouble() && (double) v == value))
            t.setProperty (id, value, nullptr);
    };
    clampInt (viewMode, 0, numViewModes - 1, 0);
    clampInt (fftOrder, 11, 15, 13);
    clampInt (tilt, 1, 4, 3);
    clampDouble (response, 20.0, 3000.0, 350.0);
    if (const int r = t.getProperty (rangeDb); r != 60 && r != 90 && r != 120)
        t.setProperty (rangeDb, 90, nullptr);
    clampDouble (scopeWindowMs, 1.0, 2000.0, 2000.0);
    clampDouble (scopeRefreshHz, 1.0, 240.0, 240.0);
    clampDouble (scopeZoom, 1.0, 32.0, 1.0);
    clampInt (lufsTarget, 1, 5, 1);
    clampInt (coachMode, 1, 2, 1);
    clampInt (coachTab, 0, 1, 0);
    clampInt (page, 0, 1, 0);
    if (const double z = t.getProperty (uiScale); ! (z == 0.0 || (z >= minUiScale && z <= maxUiScale)))
        t.setProperty (uiScale, 0.0, nullptr);
    clampInt (bassView, 0, 2, 0);
    clampInt (bassGear, 0, 1000, 0);
    clampInt (abMode, 0, 2, 0);
    clampDouble (abCue, 0.0, 1.0e6, 0.0);
    clampInt (bassFftOrder, 10, 14, 12);
    clampDouble (bassResponse, 20.0, 3000.0, 400.0);
}

inline float tiltForId (int id)
{
    switch (id)
    {
        case 2: return 3.0f;
        case 3: return 4.5f;
        case 4: return 6.0f;
        default: return 0.0f;
    }
}

struct LufsTarget { int id; float lufs; const char* name; };
inline const LufsTarget lufsTargets[] = {
    { 1, -14.0f, "-14  Spotify / YouTube" },
    { 2, -16.0f, "-16  Apple Music" },
    { 3,  -9.0f, "-9   Club / loud master" },
    { 4, -23.0f, "-23  EBU R128" },
    { 5, -24.0f, "-24  ATSC A/85" },
};

inline float lufsForId (int id)
{
    for (auto& t : lufsTargets)
        if (t.id == id)
            return t.lufs;
    return -14.0f;
}
} // namespace ui
