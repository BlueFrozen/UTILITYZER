#if defined (_WIN32)
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
 #endif
 #include <windows.h>
#endif

#include "SystemSecurity.h"

namespace sys
{
namespace
{
#if defined (_WIN32)
Tri tri (bool b) noexcept { return b ? Tri::yes : Tri::no; }

template <typename Fn>
Fn procAddress (HMODULE module, const char* name) noexcept
{
    return module != nullptr ? reinterpret_cast<Fn> (reinterpret_cast<void*> (GetProcAddress (module, name))) : nullptr;
}

/** TPM presence and version through the TPM Base Services (no admin rights needed). */
void queryTpm (SecurityReport& r)
{
    struct TpmDeviceInfo { UINT32 structVersion, tpmVersion, tpmInterfaceType, tpmImpRevision; };
    using GetDeviceInfo = UINT32 (WINAPI*) (UINT32, PVOID);

    HMODULE tbs = LoadLibraryExW (L"tbs.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (tbs == nullptr)
        return;
    if (auto fn = procAddress<GetDeviceInfo> (tbs, "Tbsi_GetDeviceInfo"))
    {
        TpmDeviceInfo info {};
        info.structVersion = 1;
        const UINT32 rc = fn ((UINT32) sizeof (info), &info);
        if (rc == 0)
        {
            r.tpm = Tri::yes;
            r.tpmVersion = (int) info.tpmVersion; // TPM_VERSION_12 = 1, TPM_VERSION_20 = 2
        }
        else if (rc == 0x8028400Fu) // TBS_E_TPM_NOT_FOUND
        {
            r.tpm = Tri::no;
        }
    }
    FreeLibrary (tbs);
}

/** Code integrity options (SystemCodeIntegrityInformation): memory integrity = HVCI KMCI enabled. */
void queryCodeIntegrity (SecurityReport& r)
{
    struct CodeIntegrityInformation { ULONG length, options; };
    using QuerySystemInformation = LONG (WINAPI*) (ULONG, PVOID, ULONG, PULONG);

    if (auto fn = procAddress<QuerySystemInformation> (GetModuleHandleW (L"ntdll.dll"), "NtQuerySystemInformation"))
    {
        CodeIntegrityInformation ci { (ULONG) sizeof (CodeIntegrityInformation), 0 };
        ULONG returned = 0;
        if (fn (103 /* SystemCodeIntegrityInformation */, &ci, (ULONG) sizeof (ci), &returned) >= 0)
        {
            r.codeIntegrity = tri ((ci.options & 0x01) != 0);                 // CODEINTEGRITY_OPTION_ENABLED
            r.memoryIntegrity = tri ((ci.options & 0x400) != 0);              // ..._HVCI_KMCI_ENABLED
            r.memoryIntegrityAudit = (ci.options & 0x800) != 0;               // ..._HVCI_KMCI_AUDITMODE_ENABLED
        }
    }
}

/** The mitigation flags of UTILITYZER's own image, read from its PE headers in memory. */
void queryImage (SecurityReport& r)
{
    HMODULE self = nullptr;
    if (! GetModuleHandleExW (GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                              reinterpret_cast<LPCWSTR> (reinterpret_cast<const void*> (&queryImage)), &self)
        || self == nullptr)
        return;

    wchar_t path[1024] {};
    if (GetModuleFileNameW (self, path, 1023) > 0)
        r.binary = juce::String (path);

    const auto* base = reinterpret_cast<const unsigned char*> (self);
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*> (base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE)
        return;
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*> (base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE)
        return;

    const auto& opt = nt->OptionalHeader;
    const WORD dc = opt.DllCharacteristics;
    r.highEntropy = tri ((dc & 0x0020) != 0); // IMAGE_DLLCHARACTERISTICS_HIGH_ENTROPY_VA
    r.aslr = tri ((dc & 0x0040) != 0);        // ..._DYNAMIC_BASE
    r.dep = tri ((dc & 0x0100) != 0);         // ..._NX_COMPAT
    r.cfg = tri ((dc & 0x4000) != 0);         // ..._GUARD_CF

    // CET shadow-stack compatibility lives in the extended DLL characteristics debug entry
    r.cet = Tri::no;
    const auto& dir = opt.DataDirectory[IMAGE_DIRECTORY_ENTRY_DEBUG];
    if (dir.VirtualAddress != 0 && dir.Size >= sizeof (IMAGE_DEBUG_DIRECTORY))
    {
        const auto* entries = reinterpret_cast<const IMAGE_DEBUG_DIRECTORY*> (base + dir.VirtualAddress);
        const size_t count = dir.Size / sizeof (IMAGE_DEBUG_DIRECTORY);
        for (size_t i = 0; i < count; ++i)
            if (entries[i].Type == 20 /* IMAGE_DEBUG_TYPE_EX_DLLCHARACTERISTICS */
                && entries[i].AddressOfRawData != 0 && entries[i].SizeOfData >= 4)
            {
                const DWORD ex = *reinterpret_cast<const DWORD*> (base + entries[i].AddressOfRawData);
                if ((ex & 0x01) != 0) // IMAGE_DLLCHARACTERISTICS_EX_CET_COMPAT
                    r.cet = Tri::yes;
            }
    }
}

/** Mitigations the host process (the DAW) runs with. */
void queryHost (SecurityReport& r)
{
    wchar_t path[1024] {};
    if (GetModuleFileNameW (nullptr, path, 1023) > 0)
        r.host = juce::File (juce::String (path)).getFileName();

    using GetPolicy = BOOL (WINAPI*) (HANDLE, int, PVOID, SIZE_T);
    const auto fn = procAddress<GetPolicy> (GetModuleHandleW (L"kernel32.dll"), "GetProcessMitigationPolicy");
    if (fn == nullptr)
        return;
    const HANDLE process = GetCurrentProcess();

    struct { DWORD flags; BOOLEAN permanent; } dep {};
    if (fn (process, 0 /* ProcessDEPPolicy */, &dep, sizeof (dep)))
        r.hostDep = tri ((dep.flags & 1) != 0 || sizeof (void*) == 8); // 64-bit processes always have DEP
    DWORD flags = 0;
    if (fn (process, 1 /* ProcessASLRPolicy */, &flags, sizeof (flags)))
        r.hostAslr = tri ((flags & 1) != 0 || (flags & 2) != 0);
    flags = 0;
    if (fn (process, 7 /* ProcessControlFlowGuardPolicy */, &flags, sizeof (flags)))
        r.hostCfg = tri ((flags & 1) != 0);
    flags = 0;
    if (fn (process, 15 /* ProcessUserShadowStackPolicy, Windows 10 2004+ */, &flags, sizeof (flags)))
    {
        r.hostShadowStack = tri ((flags & 1) != 0);
        r.hostShadowStackStrict = (flags & (1u << 4)) != 0;
    }
}
#endif

juce::String triText (Tri t, const char* yes = "yes", const char* no = "no")
{
    return t == Tri::yes ? juce::String (yes) : t == Tri::no ? juce::String (no) : juce::String ("unknown");
}
} // namespace

SecurityReport querySecurity()
{
    SecurityReport r;
    r.os = juce::SystemStats::getOperatingSystemName();
#if defined (_WIN32)
    r.windows = true;
    queryTpm (r);
    queryCodeIntegrity (r);
    queryImage (r);
    queryHost (r);
#else
    r.binary = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getFullPathName();
    r.host = juce::File::getSpecialLocation (juce::File::hostApplicationPath).getFileName();
#endif
    return r;
}

SecurityReport exampleWindowsReport()
{
    SecurityReport r;
    r.windows = true;
    r.os = "Windows 11";
    r.binary = "C:\\Program Files\\Common Files\\VST3\\UTILITYZER.vst3\\Contents\\x86_64-win\\UTILITYZER.vst3";
    r.host = "Ableton Live 12 Suite.exe";
    r.tpm = Tri::yes;
    r.tpmVersion = 2;
    r.codeIntegrity = Tri::yes;
    r.memoryIntegrity = Tri::yes;
    r.aslr = r.highEntropy = r.dep = r.cfg = r.cet = Tri::yes;
    r.hostDep = r.hostAslr = r.hostCfg = Tri::yes;
    r.hostShadowStack = Tri::no;
    return r;
}

juce::String reportText (const SecurityReport& r, const juce::String& productLine)
{
    juce::String s;
    s << productLine << juce::newLine << r.os << juce::newLine;
    if (! r.windows)
    {
        s << "TPM 2.0 and Memory integrity are Windows features; nothing to configure on this system." << juce::newLine
          << "Plug-in: " << r.binary << juce::newLine;
        return s;
    }

    s << juce::newLine << "THIS COMPUTER" << juce::newLine
      << "  TPM: " << (r.tpm == Tri::yes ? (r.tpmVersion == 2 ? "TPM 2.0 present" : "TPM 1.2 present")
                     : r.tpm == Tri::no ? "not found" : "unknown") << juce::newLine
      << "  Memory integrity (HVCI): " << triText (r.memoryIntegrity, "on", "off")
      << (r.memoryIntegrityAudit ? " (audit mode)" : "") << juce::newLine
      << "  Code integrity: " << triText (r.codeIntegrity, "on", "off") << juce::newLine
      << juce::newLine << "UTILITYZER" << juce::newLine
      << "  Kernel drivers: none (user-mode VST3 plug-in)" << juce::newLine
      << "  ASLR: " << triText (r.aslr) << ", high-entropy: " << triText (r.highEntropy) << juce::newLine
      << "  DEP / NX: " << triText (r.dep) << juce::newLine
      << "  Control Flow Guard: " << triText (r.cfg) << juce::newLine
      << "  CET shadow-stack compatible: " << triText (r.cet) << juce::newLine
      << "  Binary: " << r.binary << juce::newLine
      << juce::newLine << "HOST: " << r.host << juce::newLine
      << "  DEP: " << triText (r.hostDep, "on", "off") << ", ASLR: " << triText (r.hostAslr, "on", "off")
      << ", CFG: " << triText (r.hostCfg, "on", "off") << ", hardware stack protection: "
      << triText (r.hostShadowStack, "on", "off") << (r.hostShadowStackStrict ? " (strict)" : "") << juce::newLine;
    return s;
}
} // namespace sys
