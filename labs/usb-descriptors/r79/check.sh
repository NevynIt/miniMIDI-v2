#!/usr/bin/env bash
# Offline only. No server, USB, audio, mounting, picotool or debug adapter.
set -euo pipefail
cd "$(dirname "$0")/.."
stop=/tmp/minimidi-watch-20261219/STOP
check_request() {
    if [[ -e "$stop" || -L "$stop" ]]; then echo STOP; exit 1; fi
}
check_request
make test hub-target
check_request
for src in test replay; do
    "${CXX:-c++}" -std=c++20 -O1 -g -Ibuild/r79 -Wall -Wextra -Wpedantic -Werror \
      -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie -fno-omit-frame-pointer \
      "r79/$src.cpp" -o "build/r79/$src-san"
    check_request
    "build/r79/$src-san" >"build/r79/$src-san.log"
done
build/r79/replay >build/r79/native.log
cmp build/r79/{native,replay-san}.log
echo 'Sanitized and optimized traces agree.'
