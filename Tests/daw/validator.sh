#!/bin/sh
# Steinberg's own VST3 validator, built from their SDK, with its extensive tests:
#   Tests/daw/validator.sh <UTILITYZER.vst3>
# Needs git, cmake and a C++ compiler; works on Windows (in Git Bash), macOS and Linux.
set -eu
bundle=$1
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
git -c advice.detachedHead=false clone -q --depth 1 --branch v3.8.1_build_84 --recurse-submodules --shallow-submodules https://github.com/steinbergmedia/vst3sdk.git "$work/sdk"

# the other samples need a GUI toolkit; the validator only wants a header from one of them
samples="$work/sdk/public.sdk/samples/vst-hosting"
mv "$samples/editorhost" "$samples/inspectorapp" "$work/"
mv "$samples/audiohost/CMakeLists.txt" "$work/"

cmake -S "$work/sdk" -B "$work/build" -DCMAKE_BUILD_TYPE=Release -DSMTG_ENABLE_VST3_PLUGIN_EXAMPLES=OFF \
	-DSMTG_ENABLE_VSTGUI_SUPPORT=OFF -DSMTG_ENABLE_VST3_HOSTING_EXAMPLES=ON -DSMTG_CREATE_PLUGIN_LINK=OFF \
	-DSMTG_RUN_VST_VALIDATOR=OFF > "$work/cmake.log" 2>&1 || { cat "$work/cmake.log"; exit 1; }
cmake --build "$work/build" --config Release --target validator -j 4 > "$work/build.log" 2>&1 || { tail -50 "$work/build.log"; exit 1; }

validator=$(find "$work/build/bin" -type f \( -name validator -o -name validator.exe \) | head -1)
"$validator" -e "$bundle" > "$work/result.log" 2>&1 && ok=0 || ok=$?
grep -E "Factory Info|vendor|name =|sdkVersion|ERROR|Failed|Result:" "$work/result.log" || true
[ "$ok" -eq 0 ] || { tail -40 "$work/result.log"; exit 1; }
