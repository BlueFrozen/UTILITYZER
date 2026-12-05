#!/bin/sh
# UTILITYZER by AudioColor - macOS packages (run on a Mac):
#   packaging/macos/build_pkg.sh <UTILITYZER.vst3> <version> <output folder> <folder with LICENSE.txt and README.txt>
# Makes UTILITYZER-<version>-macOS.pkg, which installs into /Library/Audio/Plug-Ins/VST3 - the VST3
# folder every Mac DAW scans; the Installer asks for an administrator password, as for any plug-in
# installed there - and UTILITYZER-<version>-macOS.zip with the bundle.
# The bundle is signed ad hoc (Apple silicon needs a signature); with a Developer ID, sign with it
# instead, sign the package with productsign and notarize it.
set -eu
version="$2"
mkdir -p "$3"
# absolute paths: the script changes directory below
vst3="$(cd "$(dirname "$1")" && pwd)/$(basename "$1")"
out="$(cd "$3" && pwd)"
docs="$(cd "$4" && pwd)"
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

mkdir -p "$work/root/Library/Audio/Plug-Ins/VST3" "$work/resources"
cp -R "$vst3" "$work/root/Library/Audio/Plug-Ins/VST3/"
codesign --force --deep --sign - "$work/root/Library/Audio/Plug-Ins/VST3/UTILITYZER.vst3"
codesign --verify --deep --strict "$work/root/Library/Audio/Plug-Ins/VST3/UTILITYZER.vst3"

# Not relocatable: otherwise the Installer looks for a bundle with the same identifier anywhere on
# the disk (a build folder, a copy on the desktop) and "updates" that one instead of installing
# into /Library/Audio/Plug-Ins/VST3.
pkgbuild --analyze --root "$work/root" "$work/components.plist"
i=0
while /usr/libexec/PlistBuddy -c "Print :$i" "$work/components.plist" > /dev/null 2>&1; do
    # (newer pkgbuild versions leave the key out: add it then)
    /usr/libexec/PlistBuddy -c "Set :$i:BundleIsRelocatable false" "$work/components.plist" 2> /dev/null \
        || /usr/libexec/PlistBuddy -c "Add :$i:BundleIsRelocatable bool false" "$work/components.plist"
    i=$((i + 1))
done
plutil -p "$work/components.plist"
pkgbuild --root "$work/root" --component-plist "$work/components.plist" --identifier com.audiocolor.utilityzer.vst3 \
         --version "$version" --install-location / "$work/UTILITYZER-vst3.pkg"

cp "$docs/LICENSE.txt" "$work/resources/LICENSE.txt"
cp "$docs/README.txt" "$work/resources/README.txt"
cat > "$work/distribution.xml" <<XML
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
    <title>UTILITYZER $version by AudioColor</title>
    <readme file="README.txt"/>
    <license file="LICENSE.txt"/>
    <domains enable_anywhere="false" enable_currentUserHome="false" enable_localSystem="true"/>
    <options customize="never" require-scripts="false" hostArchitectures="x86_64,arm64"/>
    <allowed-os-versions><os-version min="10.13"/></allowed-os-versions>
    <choices-outline>
        <line choice="vst3"/>
    </choices-outline>
    <choice id="vst3" visible="false" title="UTILITYZER (VST3)">
        <pkg-ref id="com.audiocolor.utilityzer.vst3"/>
    </choice>
    <pkg-ref id="com.audiocolor.utilityzer.vst3" version="$version" onConclusion="none">UTILITYZER-vst3.pkg</pkg-ref>
</installer-gui-script>
XML
productbuild --distribution "$work/distribution.xml" --package-path "$work" --resources "$work/resources" \
             "$out/UTILITYZER-$version-macOS.pkg"

( cd "$work/root/Library/Audio/Plug-Ins/VST3" && ditto -c -k --keepParent UTILITYZER.vst3 "$work/UTILITYZER.zip" )
mkdir -p "$work/zip/UTILITYZER-$version-macOS"
( cd "$work/zip/UTILITYZER-$version-macOS" && ditto -x -k "$work/UTILITYZER.zip" . && cp "$docs/README.txt" "$docs/LICENSE.txt" . )
cp "$docs/THIRD-PARTY-NOTICES.txt" "$docs/Getting started.txt" "$work/zip/UTILITYZER-$version-macOS/" 2>/dev/null || true
( cd "$work/zip" && ditto -c -k --keepParent "UTILITYZER-$version-macOS" "$out/UTILITYZER-$version-macOS.zip" )
echo "Made $out/UTILITYZER-$version-macOS.pkg and .zip"
