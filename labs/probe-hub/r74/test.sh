#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
test ! -e /tmp/minimidi-watch-20261219/STOP || exit 125
mkdir -p build/r74
common=(-std=c++17 -Wall -Wextra -Werror -DHUB_FOUR -Isrc r74/check.cpp src/core.cpp src/dap.cpp)
g++ "${common[@]}" -O2 -o build/r74/check
build/r74/check
test ! -e /tmp/minimidi-watch-20261219/STOP || exit 125
g++ "${common[@]}" -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie -o build/r74/san
build/r74/san
