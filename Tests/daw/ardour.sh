#!/bin/sh
# UTILITYZER in a real DAW: records two tracks in Ardour, puts the plug-in on one of them, saves, opens the
# session again and exports it. The other track holds the same audio upside down, so whatever the plug-in
# shouldn't change - and any latency the DAW isn't told exactly - shows up in the difference.
#   Tests/daw/ardour.sh <UTILITYZER.vst3>
# Needs ardour (8 or newer), xvfb and python3-numpy. Works in a folder of its own, with a home of its own.
set -eu
here=$(cd "$(dirname "$0")" && pwd)
bundle=$(cd "$1" && pwd)
lua=$(ls /usr/bin/ardour*-lua | head -1)
export_=$(ls /usr/bin/ardour*-export | head -1)
scanner=$(ls /usr/lib*/ardour*/ardour-vst3-scanner /usr/lib/*/ardour*/ardour-vst3-scanner 2>/dev/null | head -1)
echo "$(basename "$lua" -lua): $("$export_" --version 2>/dev/null | head -1)"

work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
export HOME="$work/home"
unset XDG_CONFIG_HOME XDG_CACHE_HOME || true
version=$(basename "$lua" -lua)
mkdir -p "$HOME/.vst3" "$HOME/.config/$version/scripts"
cp -r "$bundle" "$HOME/.vst3/UTILITYZER.vst3"
cp "$here/test_signal.lua" "$HOME/.config/$version/scripts/"
cat > "$HOME/.config/$version/config" <<XML
<?xml version="1.0" encoding="UTF-8"?>
<Ardour><Config><Option name="use-vst3" value="1"/></Config></Ardour>
XML

quiet() { grep -v "functor\|time domain\|Falling back\|^\* " || true; }

# the DAW's own scan (it only believes a scan that is newer than the plug-in)
sleep 1.1
LD_LIBRARY_PATH=$(dirname "$scanner") xvfb-run -a "$scanner" -q -f "$HOME/.vst3/UTILITYZER.vst3"

xvfb-run -a "$lua" "$here/record.lua" "$work/recorded" 2>&1 | quiet
test -f "$work/recorded/s.ardour"

# scene <name> <mode> [parameter=value ...]: a copy of the recording with the plug-in on track A, exported
scene() {
	name=$1; shift
	cp -r "$work/recorded" "$work/$name"
	xvfb-run -a "$lua" "$here/scene.lua" "$work/$name" "$@" > "$work/$name.log" 2>&1 || { cat "$work/$name.log"; exit 1; }
	quiet < "$work/$name.log" | sed "s/^/  $name: /"
	grep -q "^saved" "$work/$name.log"
	# (Ardour 8.4's export tool crashes now and then, in a session without any plug-in just as often: again, then)
	for try in 1 2 3 4 5 6 7 8; do
		if xvfb-run -a "$export_" -b float -s 48000 -o "$work/$name.wav" "$work/$name" s > "$work/$name.export.log" 2>&1; then return; fi
	done
	cat "$work/$name.export.log"
	exit 1
}
scene dry dry
scene off null
scene gain-automation "automate:Gain:0.5:0.75"
scene pitch-at-0 null "Pitch On=1"
if grep -q "^latency: 0," "$work/pitch-at-0.log"; then
	# newer versions of Ardour pass a parameter that can't be automated (PITCH's switch) on through the plug-in's
	# window only, and there is no window here
	echo "PITCH can't be switched on from a script in this version: its part is left out"
	rm "$work/pitch-at-0.wav"
else
	for a in 0.0 0.2 0.4 0.6 0.8 1.0; do
		scene "up-3-algorithm-$a" alone "Pitch On=1" "Pitch=0.625" "Pitch Algorithm=$a"
	done
	scene gain-automation-pitch-on "automate:Gain:0.5:0.75" "Pitch On=1"
	scene pitch-automation "automate:Pitch:0.5:0.791667" "Pitch On=1"
	scene switching switch
fi

python3 "$here/compare.py" "$work"
