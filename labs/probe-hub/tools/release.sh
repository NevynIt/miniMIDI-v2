#!/usr/bin/env bash
# Build the derivative firmware, fixture, stock demos, host agent and offline workbench.
# tools/baseline.sh reproduces the separate unmodified reference.
set -euo pipefail
cd "$(dirname "$0")/.."
export HUB_REV=${HUB_REV:-$(git log -1 --format=%h --abbrev=12 -- CMakeLists.txt src tools/build.sh)}
tools/agent.sh
for profile in rescue hub diagnostic pio1 led run target; do
    tools/build.sh "$profile"
done
for board in pico pico2; do
    tools/build.sh demo "$board"
    picotool info -a "artifacts/probe-hub-$board.uf2" | grep -E "pico_board: +$board$"
done
tools/web.sh
tests/offline.sh
