#pragma once

#include <juce_core/juce_core.h>
#include <vector>

/** Windows platform security, as far as UTILITYZER is concerned.

    TPM 2.0 and Memory integrity (Core isolation / HVCI) are features of the computer, not of
    applications. UTILITYZER is a user-mode VST3 plug-in with no kernel drivers, so it runs unchanged
    with everything turned on: Memory integrity only refuses kernel drivers that aren't compatible,
    and the TPM isn't used. What a plug-in can carry are the user-mode exploit mitigations: ASLR
    (high-entropy), DEP, Control Flow Guard and CET shadow-stack compatibility.

    These are facts about the build, known when it is compiled (packaging/windows/check_pe.py
    verifies them on every release). The plug-in does not look at the computer's TPM, its code
    integrity state or the host process: software that inspects a PC's defences is what antivirus
    programs look for, and an audio plug-in has no need to. */
namespace sys
{
struct BuildInfo
{
    bool windows = false;
    bool hardened = false; // Control Flow Guard + CET: Visual Studio builds
    juce::String os, host; // "Windows 11", "Ableton Live 12 Suite.exe"
};

struct Fact
{
    juce::String name, value;
    bool good = true;
};

BuildInfo thisBuild();

/** The Windows security features UTILITYZER works with (empty on other systems). */
std::vector<Fact> supportFacts (const BuildInfo& b);
/** How this build is protected. */
std::vector<Fact> buildFacts (const BuildInfo& b);

/** Plain-text report (for "copy to clipboard"). */
juce::String reportText (const BuildInfo& b, const juce::String& productLine);

/** A Windows 11 build (for previews and tests on other systems). */
BuildInfo exampleWindowsBuild();
} // namespace sys
