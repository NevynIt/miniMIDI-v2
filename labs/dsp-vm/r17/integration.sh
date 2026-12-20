#!/usr/bin/env bash
# An offline integration fixture only. No deployment.
set -euo pipefail
cd "$(dirname "$0")/.."
b="$PWD/build-r17"
if [[ ${1:-} == --web ]]; then b="$b-web"; fi
u="$b/full/labs/usb-descriptors"
stop() { test ! -e /tmp/minimidi-watch-20261219/STOP; test ! -L /tmp/minimidi-watch-20261219/STOP; }
stop
if [[ ${1:-} != --rebuild ]]; then
    if [[ ${1:-} == --web ]]; then
        mkdir -p "$b"
        python3 tools/fm_table.py "$b/fm.inc"
        python3 r17/prepare.py --web
    else
        bash r17/modules.sh
    fi
    mkdir -p "$b/full"
    # Pages builds run in a clean source archive without the Git database.
    if [[ ${1:-} == --web && -n ${R17_STUDIO_ARCHIVE:-} ]]; then
        tar xmf "$R17_STUDIO_ARCHIVE" -C "$b/full"
    else
        git -C ../.. archive 68a258cb8d291e708386e02ea72895a77140dd26 LICENSE labs/usb-descriptors | tar xmf - -C "$b/full"
    fi
    # GNU make can resolve the SDK cmake/ directory ahead of the actual tool.
    PATH="$(dirname "$(type -P cmake)"):$PATH" make -C "$u" studio-pack > "$b/pack.log" 2>&1
    stop
    python3 r17/integrate.py "$@"
fi
stop
cmake --build "$u/build/studio-sim" --parallel 4 > "$b/sim.log" 2>&1
stop
if [[ ${1:-} == --web ]]; then
    node r17/studio.cjs --web
    exit 0
fi
sed 's/build-r18/build-r17/g; s/in pico2 pico;/in pico2;/' r18/arm.sh > "$b/arm.sh"
bash "$b/arm.sh" native > "$b/elf.log" 2>&1
stop
make -C "$u" test-studio > "$b/rig.log" 2>&1
grep -E 'Unified Studio|Studio passed' "$b/rig.log"
stop
sed 's/build-r18/build-r17/g' r18/covers.sh > "$b/covers.sh"
bash "$b/covers.sh"
stop
node r17/studio.cjs
