#include "SystemSecurity.h"

namespace sys
{
BuildInfo thisBuild()
{
    BuildInfo b;
    b.os = juce::SystemStats::getOperatingSystemName();
    b.host = juce::File::getSpecialLocation (juce::File::hostApplicationPath).getFileName();
#if JUCE_WINDOWS
    b.windows = true;
#endif
#if JUCE_MSVC
    b.hardened = true; // /guard:cf /CETCOMPAT, set in CMakeLists.txt
#endif
    return b;
}

BuildInfo exampleWindowsBuild()
{
    return { true, true, "Windows 11", "Ableton Live 12 Suite.exe" };
}

std::vector<Fact> supportFacts (const BuildInfo& b)
{
    if (! b.windows)
        return {};
    return { { "TPM 2.0", "supported - nothing is kept in it" },
             { "Memory integrity (Core isolation)", "supported - there are no drivers for it to check" },
             { "Kernel-mode stack protection", "supported - runs in user mode only" } };
}

std::vector<Fact> buildFacts (const BuildInfo& b)
{
    std::vector<Fact> facts { { "Kernel drivers", "none - user-mode VST3 plug-in" } };
    if (b.windows)
    {
        facts.push_back ({ "ASLR", "yes, high-entropy" });
        facts.push_back ({ "DEP / NX", "yes" });
        facts.push_back ({ "Control Flow Guard", b.hardened ? "yes" : "not in this build", b.hardened });
        facts.push_back ({ "CET shadow stack", b.hardened ? "compatible" : "not marked compatible", b.hardened });
    }
    return facts;
}

juce::String reportText (const BuildInfo& b, const juce::String& productLine)
{
    juce::String s;
    s << productLine << juce::newLine << b.os << juce::newLine << "Host: " << b.host << juce::newLine << juce::newLine;
    if (b.windows)
        s << "WINDOWS SECURITY" << juce::newLine;
    else
        s << "TPM 2.0 and Memory integrity are Windows features; nothing to configure on this system." << juce::newLine;
    for (auto& f : supportFacts (b))
        s << "  " << f.name << ": " << f.value << juce::newLine;
    s << juce::newLine << "THIS BUILD" << juce::newLine;
    for (auto& f : buildFacts (b))
        s << "  " << f.name << ": " << f.value << juce::newLine;
    return s;
}
} // namespace sys
