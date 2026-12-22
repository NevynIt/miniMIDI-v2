#!/usr/bin/env bash
# R143 only. Offline, plus optional muted validation of the local static site.
set -euo pipefail
cd "$(dirname "$0")/.."
umask 077
ulimit -c 0
stop=/tmp/minimidi-watch-20261219/STOP
guard() { test ! -e "$stop" && test ! -L "$stop" || exit 1; }
guard
b=build/r143
mkdir -p "$b"
bash r127/check.sh >"$b/baseline.log" 2>&1 || { tail -18 "$b/baseline.log"; exit 1; }
grep -E 'signed wire fixture|287975040|ASan|Mock sysfs|Rejected' "$b/baseline.log"
guard
bash r143/panel.sh
guard
bash r143/nodes.sh
guard
python3 -B r143/rehearse.py >"$b/paired.txt"
cmp "$b/paired.txt" r143/results/paired.txt
tail -6 "$b/paired.txt"
guard
bash r143/pack.sh >"$b/pack.log" 2>&1 || { tail -18 "$b/pack.log"; exit 1; }
cmp r143/results/SHA256SUMS "$b/R122/SHA256SUMS"
(cd "$b" && sha256sum -c ../../r143/results/files.sha256)
guard
if [[ -n ${1:-} ]]; then
    export PLAYWRIGHT_BROWSERS_PATH=${PLAYWRIGHT_BROWSERS_PATH:-/opt/playwright}
    "${PLAYWRIGHT_PYTHON:-/opt/browser-venv/bin/python}" -B r127/page.py "$1"
fi
guard
