#!/bin/bash
# Keep the immutable R38 work and its exact R37 dependency under build.
set -euo pipefail
cd "$(dirname "$0")/.."
stop=/tmp/minimidi-watch-20261219/STOP
test ! -e "$stop" && test ! -L "$stop" || exit 125
w="$PWD/build/r67"
mkdir -p "$w/up" "$w/build/r38/upstream"
git -C ../.. archive 3a5842d90eb6d7d2e18a6e1bc8073befa8800748 labs/probe-hub/r38 | tar xf - -C "$w/up" --strip-components=3
git -C ../.. archive 827357d5287d2acb5d210ab2d373a57d53906498 labs/audio-buffers/{src,r37} | tar xf - -C "$w/build/r38/upstream" --strip-components=2
python3 -B "$w/up/inputs.py"
d="$w/build/r38"
g++ -std=c++20 -Wall -Wextra -Werror -I"$d" -I"$d/upstream/src" -I"$d/upstream/r37" "$w/up/check.cpp" -o "$w/check38"
"$w/check38"
python3 -B "$w/up/analyze.py"
