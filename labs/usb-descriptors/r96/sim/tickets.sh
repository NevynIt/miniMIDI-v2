#!/usr/bin/env bash
# Optional peer check, using a local commit only.
set -euo pipefail
cd "$(dirname "$0")/../.."
stop=/tmp/minimidi-watch-20261219/STOP
test ! -e "$stop" && test ! -L "$stop"
mkdir -p build/r96/tickets
git show bd415ab266b6482bb2d41e90c43be4e5b069e98a:labs/audio-buffers/r97/speaker.hpp >build/r96/tickets/speaker.hpp
make --no-print-directory build/r79/captures.inc
g++ -std=c++20 -Wall -Wextra -Werror -O2 -Ibuild/r79 -Ibuild/r96/tickets r96/sim/tickets.cpp -o build/r96/tickets/test
build/r96/tickets/test
