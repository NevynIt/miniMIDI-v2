#!/usr/bin/env bash
# Run from a checkout with the pinned sibling sources. No deployment.
set -euo pipefail
ulimit -c 0
cd "$(dirname "$0")/.."
b=build/r26
bash r26/build.sh
g++ -g -O1 -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie \
  -ffp-contract=off -std=c++20 -Wall -Wextra -Werror -I"$b" r26/test.cpp -o "$b/test"
"$b/test"
python3 r26/parity.py >"$b/traces.json"
cmp "$b/traces.json" r26/results/traces.json
python3 r26/report.py --retained | cmp - r26/results/times.json
echo "Native / WASM parity and retained timing checks passed"
python3 r26/page.py
export PLAYWRIGHT_BROWSERS_PATH="${PLAYWRIGHT_BROWSERS_PATH:-/opt/playwright}"
"${BROWSER_PYTHON:-/opt/browser-venv/bin/python}" r26/browser.py
