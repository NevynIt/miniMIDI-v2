#!/usr/bin/env bash
# Build the two-client software model, never the USB clients or firmware.
set -euo pipefail
cd "$(dirname "$0")/.."
stop=/tmp/minimidi-watch-20261219/STOP
test ! -e "$stop" && test ! -L "$stop" || exit 1
b=build/r125/canon
mkdir -p "$b"
git -C ../.. archive 2fc9bb29481d4c89185356f9bc04542cdf105f30 labs/usb-descriptors/r127/{score.hpp,fixture.cpp,bridge.hpp,compare.py} |
  tar -xf - -C "$b" --strip-components=3
git -C ../.. archive a651c54991da2cf1c18c10dcb07f8627369f1658 labs/audio-buffers/r120/{adapter,wire,ring,control,drift}.hpp |
  tar -xf - -C "$b" --strip-components=3
sed -i '1i#include "canon.hpp"' "$b/score.hpp"
sed -i '/log.reserve(t.duration() \* 4);/a\        if (r125::canon(*this)) return;' "$b/score.hpp"
g++ -std=c++17 -Wall -Wextra -Werror -O2 -Ir125 "$b/fixture.cpp" -o "$b/model"
python3 r125/check_canon.py "$b"
for f in canon.csv routes.csv; do
  if [[ "${1:-}" == update ]]; then cp "$b/$f" "r125/fixtures/$f"; fi
  diff -u "r125/fixtures/$f" "$b/$f"
done
