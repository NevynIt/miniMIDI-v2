#!/bin/bash
# Offline verification only. No target access.
set -euo pipefail
cd "$(dirname "$0")"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cp profile.json trace.html "$tmp"
python3 -B report.py
diff -u "$tmp/profile.json" profile.json
cmp "$tmp/trace.html" trace.html
OUT="$tmp/build" bash build.sh >"$tmp/build.log" 2>&1 || { tail -12 "$tmp/build.log"; exit 1; }
test "$(sha256sum "$tmp/build/ram.bin"|cut -d' ' -f1)" = "$(cat approved.sha256)"
arm-none-eabi-size "$tmp/build/ram.elf"
echo 'PASS pinned R271 Pulse, exact RAM binary, verified host and device trace, profile and page'
