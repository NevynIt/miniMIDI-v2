#!/usr/bin/env bash
# Build the derivative firmware, fixture, stock demos, host agent and offline workbench.
# tools/baseline.sh reproduces the separate unmodified reference.
set -euo pipefail
cd "$(dirname "$0")/.."
# A probe-only change must not change the witness string inside a previously
# measured target image. Keep the fixture version tied to its own sources.
target_rev=${TARGET_REV:-$(git log -1 --format=%h --abbrev=12 -- CMakeLists.txt src/target.cpp tools/build.sh)}
yd_rev=${YD_REV:-$(git log -1 --format=%h --abbrev=12 -- CMakeLists.txt src/target.cpp 'src/yd*' tools/build.sh)}
export HUB_REV=${HUB_REV:-$(git log -1 --format=%h --abbrev=12 -- CMakeLists.txt src tools/build.sh ':!src/target.cpp' ':!src/yd*' ':!src/apc.hpp' ':!src/panel*')}
tools/agent.sh
for profile in rescue hub sides bench diagnostic pio1 led run; do
    tools/build.sh "$profile"
done
HUB_REV="$target_rev" tools/build.sh target
HUB_REV="$yd_rev" tools/build.sh yd
HUB_REV=${PANEL_REV:-$(git log -1 --format=%h --abbrev=12 -- CMakeLists.txt src/target.cpp 'src/yd*' 'src/panel*' tools/build.sh)} tools/build.sh panel
for board in pico pico2; do
    tools/build.sh demo "$board"
    picotool info -a "artifacts/probe-hub-$board.uf2" | grep -E "pico_board: +$board$"
done
tools/web.sh
tests/offline.sh
