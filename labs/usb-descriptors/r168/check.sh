#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
export PLAYWRIGHT_BROWSERS_PATH=${PLAYWRIGHT_BROWSERS_PATH:-/opt/playwright}
py=${BROWSER_PYTHON:-/opt/browser-venv/bin/python}
b=build/r168
mkdir -p "$b"
bash r168/build.sh | tee "$b/build.txt"
node r168/live.cjs | tee "$b/live.txt"
"$py" -B r168/test.py | tee "$b/browser.txt"
"$py" -B tests/studio_sim.py artifacts/miniMIDI-Studio.html | tee "$b/legacy.txt"
sha256sum artifacts/miniMIDI-Studio.html "$b"/r164/build/{studio.wasm,check.wasm,Return.mmp} "$b"/{hybrid,local,worker,wire}.mmp | tee "$b/hashes.txt"
