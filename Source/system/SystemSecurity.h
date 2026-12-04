#pragma once

#include <juce_core/juce_core.h>

/** Windows platform security, as far as UTILITYZER is concerned.

    TPM 2.0 and Memory integrity (Core isolation / HVCI) are features of the computer, not of
    applications. UTILITYZER is a user-mode VST3 DLL with no kernel drivers, so it runs unchanged with
    both turned on - there is nothing to install or enable. Memory integrity only refuses kernel
    drivers that aren't compatible; UTILITYZER ships none, and it doesn't use the TPM.

    What a plug-in binary can do is carry the user-mode exploit mitigations Windows checks:
    ASLR (high-entropy), DEP, Control Flow Guard and CET shadow-stack compatibility (hardware-enforced
    stack protection). querySecurity() reports the computer's TPM / memory-integrity state, the
    mitigations of UTILITYZER's own binary as loaded, and those of the host process (your DAW). */
namespace sys
{
enum class Tri { unknown = 0, yes, no };

struct SecurityReport
{
    bool windows = false;
    juce::String os, binary, host;

    // this computer
    Tri tpm = Tri::unknown;
    int tpmVersion = 0;                 // 1 = TPM 1.2, 2 = TPM 2.0
    Tri codeIntegrity = Tri::unknown;   // Windows code integrity
    Tri memoryIntegrity = Tri::unknown; // HVCI: kernel-mode code integrity in a VBS enclave
    bool memoryIntegrityAudit = false;

    // UTILITYZER's binary, as loaded
    Tri kernelDriver = Tri::no;         // UTILITYZER never installs or loads one
    Tri aslr = Tri::unknown, highEntropy = Tri::unknown, dep = Tri::unknown, cfg = Tri::unknown, cet = Tri::unknown;

    // the host process
    Tri hostDep = Tri::unknown, hostAslr = Tri::unknown, hostCfg = Tri::unknown, hostShadowStack = Tri::unknown;
    bool hostShadowStackStrict = false;
};

/** Reads the current state (cheap; call when showing it). */
SecurityReport querySecurity();

/** Plain-text report (for "copy to clipboard"). */
juce::String reportText (const SecurityReport& r, const juce::String& productLine);

/** A plausible Windows 11 report (for previews and tests on other systems). */
SecurityReport exampleWindowsReport();
} // namespace sys
