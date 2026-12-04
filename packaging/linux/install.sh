#!/bin/sh
# UTILITYZER by AudioColor - installs the VST3 plug-in for the current user (no root):
#   ./install.sh               copy UTILITYZER.vst3 into ~/.vst3
#   ./install.sh --uninstall   remove it again
set -eu
here=$(cd "$(dirname "$0")" && pwd)
dest="${HOME}/.vst3"
bundle="UTILITYZER.vst3"

if [ "${1:-}" = "--uninstall" ]; then
    if [ -d "${dest}/${bundle}" ]; then
        rm -rf "${dest:?}/${bundle}"
        echo "Removed ${dest}/${bundle}"
    else
        echo "UTILITYZER is not installed in ${dest}"
    fi
    exit 0
fi

if [ ! -d "${here}/${bundle}" ]; then
    echo "${bundle} not found next to this script" >&2
    exit 1
fi
mkdir -p "${dest}"
rm -rf "${dest:?}/${bundle}"
cp -R "${here}/${bundle}" "${dest}/"
echo "Installed ${dest}/${bundle}"
echo "Rescan plug-ins in your DAW and look for UTILITYZER (by AudioColor) among the VST3 effects."
