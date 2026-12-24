**UTILITYZER 1.0.0 by AudioColor** - a free master-bus analyzer and utility (VST3) for Windows, macOS and Linux: loudness, spectrum, scope, key, a Bass Room that compares your low end with real songs, and gain, pitch in semitones and cents (six algorithms), polarity, phase, stereo width, DC, sample-rate and bit-depth previews.

| File | For |
|---|---|
| `UTILITYZER-1.0.0-Windows-Setup.exe` | Windows 10 / 11 (64-bit): installs into **`C:\Program Files\Common Files\VST3`**, the VST3 folder every DAW scans (Windows asks for permission once); nothing else to install |
| `UTILITYZER-1.0.0-Windows.zip` | Windows, the plug-in alone: copy `UTILITYZER.vst3` into `C:\Program Files\Common Files\VST3` |
| `UTILITYZER-1.0.0-macOS.pkg` | macOS 10.13+ (Apple silicon and Intel): installs into **`/Library/Audio/Plug-Ins/VST3`**, the VST3 folder every Mac DAW scans (asks for an administrator password) |
| `UTILITYZER-1.0.0-macOS.zip` | macOS, the plug-in alone: copy `UTILITYZER.vst3` into `/Library/Audio/Plug-Ins/VST3` |
| `UTILITYZER-1.0.0-Linux-x86_64.tar.gz` | Linux x86-64 (Ubuntu 22.04, Mint 21, Debian 12, Fedora 36 or newer): `./install.sh` copies it into `~/.vst3` |
| `UTILITYZER-1.0.0-source.zip` | the complete source code (GPLv3) |
| `SHA256SUMS.txt` | checksums of all of the above |

These builds aren't code-signed yet. **Windows:** SmartScreen may say *"Windows protected your PC"* before the installer runs (More info > Run anyway; the zip has nothing to run), and a Windows 11 PC with Smart App Control turned on blocks unsigned plug-ins from loading. **macOS:** the first time, allow the package in System Settings > Privacy & Security > Open Anyway; with the zip, run the one `xattr` line from the README so your DAW can load the plug-in. Installation, DAW folders and the full manual: see the [README](https://github.com/BlueFrozen/UTILITYZER#readme); changes: [CHANGELOG.md](https://github.com/BlueFrozen/UTILITYZER/blob/main/CHANGELOG.md).

Every file here was built and tested by this repository's CI on Windows, macOS and Linux: the DSP, processor, host and GUI test suites, pluginval at strictness level 10, and install / uninstall tests of the Windows installer and the macOS package. The finished packages are also installed and run on [a list of systems](https://github.com/BlueFrozen/UTILITYZER#where-it-has-been-tested), in a real DAW (Ardour) and with Steinberg's VST3 validator. The finished Windows files were scanned with Microsoft Defender (newest signatures, cloud protection), which found nothing. If your antivirus reports one anyway, see *If your antivirus names a virus* in the [README](https://github.com/BlueFrozen/UTILITYZER#download-and-install).
