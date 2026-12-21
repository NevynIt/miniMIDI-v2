#!/usr/bin/env bash
# Optional consumer check. Link the frozen R101 disabled profile only.
# No USB enumeration, deployment, host controller, speaker or SD.
set -euo pipefail
cd "$(dirname "$0")"
test ! -e /tmp/minimidi-watch-20261219/STOP
here=$PWD
out=$PWD/../build-r100/link
pin=3e51dc1857a76ee8c4a7ca0192a71ab9c0dfe433
mkdir -p "$out"
git -C ../../.. archive "$pin" labs/{apc-emulator/{performance,web/live,web/preview.js,web/apc-key-25.js,r66/files.hpp,r68/drums.hpp,r101},lua-runtime/vendor/lua-5.4.8.tar.gz,sequencer/{include,src},patchbay/{include,src},usb-descriptors/{pico-drive,r50,r80,src}} | tar xf - -C "$out"
cd "$out/labs/apc-emulator"
# The same directory is reused. Force a rebuild after Git restores old mtimes.
touch r101/player.hpp
bash r101/build.sh
python3 r101/check.py safe | tee "$out/before.txt"
test ! -e /tmp/minimidi-watch-20261219/STOP
cp "$here/sessions.hpp" r101/
patch --silent -p1 < "$here/r101.patch"
test ! -e /tmp/minimidi-watch-20261219/STOP
bash r101/build.sh
python3 r101/check.py safe | tee "$out/check.txt"
python3 - "$out" <<'PYTHON'
from pathlib import Path
import re
import sys
out = Path(sys.argv[1])
rows = ["source,flash,staticSRAM,linkerGap,UF2SHA256"]
for label, name in (("R101", "before"), ("R100", "check")):
    line = (out / (name + ".txt")).read_text().strip()
    match = re.fullmatch(r"safe flash (\d+) static SRAM (\d+) gap (\d+) sha256 ([0-9a-f]{64})", line)
    if not match:
        raise SystemExit(f"Unexpected {label} report {line!r}")
    rows.append(",".join([label, *match.groups()]))
(out / "links.csv").write_text("\n".join(rows) + "\n")
PYTHON
