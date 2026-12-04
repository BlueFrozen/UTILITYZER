**UTILITYZER 1.0.0 by AudioColor** - a free master-bus analyzer and utility (VST3) for Windows, macOS and Linux.

| File | For |
|---|---|
| `UTILITYZER-1.0.0-Windows-Setup.exe` | Windows 10 / 11 (64-bit): installs for your user, **no administrator rights**; can also install into the system VST3 folder (for FL Studio and Renoise) with Windows' permission |
| `UTILITYZER-1.0.0-Windows.zip` | Windows, the plug-in alone: copy `UTILITYZER.vst3` into a VST3 folder |
| `UTILITYZER-1.0.0-macOS.pkg` | macOS 10.13+ (Apple silicon and Intel): installs into `~/Library/Audio/Plug-Ins/VST3`, no administrator password |
| `UTILITYZER-1.0.0-macOS.zip` | macOS, the plug-in alone |
| `UTILITYZER-1.0.0-Linux-x86_64.tar.gz` | Linux: `./install.sh` copies it into `~/.vst3` |
| `UTILITYZER-1.0.0-source.zip` | the complete source code (GPLv3) |
| `SHA256SUMS.txt` | checksums of all of the above |

The installers aren't code-signed yet: Windows SmartScreen may say *"Windows protected your PC"* (More info > Run anyway), and macOS may need a right-click > Open for the package. The zip downloads avoid both. Installation, DAW folders and the full manual: see the [README](https://github.com/BlueFrozen/UTILITYZER#readme); changes: [CHANGELOG.md](https://github.com/BlueFrozen/UTILITYZER/blob/main/CHANGELOG.md).

Every file here was built and tested by this repository's CI on Windows, macOS and Linux: the DSP, processor, host and GUI test suites, pluginval at strictness level 10, and an install / uninstall test of the Windows installer.
