#!/usr/bin/env python3
"""Checks the Windows plug-in (UTILITYZER.vst3, a 64-bit DLL) before it is packaged:

  - it carries the exploit mitigations its "i" panel states (ASLR with high entropy, DEP, Control Flow
    Guard, CET shadow-stack compatibility)
  - it needs nothing but Windows: no Visual C++ runtime DLLs
  - it says what it is and who made it (version information)
  - it contains nothing that looks into the computer's defences, which an audio plug-in has no use for and
    antivirus software takes note of

Usage: check_pe.py <UTILITYZER.vst3>      (exit code 1 when something is wrong)
"""
import struct
import sys

HIGH_ENTROPY_VA, DYNAMIC_BASE, NX_COMPAT, GUARD_CF = 0x0020, 0x0040, 0x0100, 0x4000
DEBUG_EX_DLLCHARACTERISTICS, CET_COMPAT = 20, 0x01

RUNTIMES = ("vcruntime", "msvcp", "concrt", "vcomp", "vccorlib", "libstdc++", "libgcc", "libwinpthread")
UNWANTED = ("NtQuerySystemInformation", "Tbsi_GetDeviceInfo", "tbs.dll", "windowsdefender:", "MpPreference", "Mozilla/")


def main(path):
    data = open(path, "rb").read()
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    if data[:2] != b"MZ" or data[pe:pe + 4] != b"PE\0\0":
        sys.exit("not a Windows binary: " + path)
    machine, sections = struct.unpack_from("<HH", data, pe + 4)
    optional_size = struct.unpack_from("<H", data, pe + 20)[0]
    opt = pe + 24
    if machine != 0x8664 or struct.unpack_from("<H", data, opt)[0] != 0x20B:
        sys.exit("not a 64-bit (x86-64) DLL: " + path)
    characteristics = struct.unpack_from("<H", data, opt + 70)[0]
    directories = [struct.unpack_from("<II", data, opt + 112 + 8 * i) for i in range(16)]

    table = []
    for i in range(sections):
        base = opt + optional_size + 40 * i
        size, address, raw_size, raw = struct.unpack_from("<IIII", data, base + 8)
        table.append((address, max(size, raw_size), raw))

    def offset(rva):
        for address, size, raw in table:
            if address <= rva < address + size:
                return rva - address + raw
        sys.exit("damaged: address %x is in no section" % rva)

    def text(rva):
        start = offset(rva)
        return data[start:data.index(b"\0", start)].decode("latin-1")

    problems = []

    # ---- mitigations ----
    cet = False
    address, size = directories[6]
    for i in range(size // 28):
        kind, length, _, raw = struct.unpack_from("<IIII", data, offset(address) + 28 * i + 12)
        if kind == DEBUG_EX_DLLCHARACTERISTICS and length >= 4:
            cet = bool(struct.unpack_from("<I", data, raw)[0] & CET_COMPAT)
    for name, present in (("ASLR", characteristics & DYNAMIC_BASE), ("high-entropy ASLR", characteristics & HIGH_ENTROPY_VA),
                          ("DEP", characteristics & NX_COMPAT), ("Control Flow Guard", characteristics & GUARD_CF),
                          ("CET shadow stack", cet)):
        print("%-22s %s" % (name, "yes" if present else "NO"))
        if not present:
            problems.append("built without " + name)

    # ---- what it needs ----
    imports = []
    address, _ = directories[1]
    entry = offset(address)
    while True:
        name = struct.unpack_from("<I", data, entry + 12)[0]
        if name == 0:
            break
        imports.append(text(name))
        entry += 20
    print("needs", ", ".join(sorted(imports, key=str.lower)))
    problems += ["needs " + dll for dll in imports if dll.lower().startswith(RUNTIMES)]

    # ---- what it says it is ----
    for field, value in (("CompanyName", "AudioColor"), ("ProductName", "UTILITYZER")):
        key = data.find(field.encode("utf-16-le"))
        found = key >= 0 and value.encode("utf-16-le") in data[key:key + 200]
        print("%-22s %s" % (field, value if found else "MISSING"))
        if not found:
            problems.append("no version information: " + field)

    # ---- what it must not contain ----
    for word in UNWANTED:
        if word.encode() in data or word.encode("utf-16-le") in data:
            problems.append("contains '" + word + "'")

    for problem in problems:
        print("::error::" + problem)
    return 1 if problems else 0


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    sys.exit(main(sys.argv[1]))
