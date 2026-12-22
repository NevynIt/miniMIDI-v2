#!/usr/bin/env bash
# Post-run only. No panel flags, USB or audio access.
set -euo pipefail
cd "$(dirname "$0")/.."
umask 077
stop=/tmp/minimidi-watch-20261219/STOP
guard() { test ! -e "$stop" && test ! -L "$stop" || exit 1; }
guard
kit=build/r143/R122
cmp r143/results/SHA256SUMS "$kit/SHA256SUMS"
(cd "$kit" && sha256sum --quiet -c SHA256SUMS)
python3 -B - <<'PY'
from r122.drain import verify
for good in ("","b04000b07b00b07800","b07b00b07800","b07800"):
    verify(bytes.fromhex(good))
for bad in ("903e7f","803e00","b0407f","b04000","b17800","b07800b07800"):
    try:
        verify(bytes.fromhex(bad))
    except RuntimeError:
        continue
    raise AssertionError(bad)
print("Safety suffix filter · rejected strikes, note offs, pedal down, partial, wrong channel and duplicate")
PY
if [[ -f build/r122/801-A.log ]]; then
    python3 -B r122/report.py | cmp - r122/results/native.txt
    echo "16 native takes rechecked from private logs and PCM"
fi
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
for n in 900 901 902; do
    args=(straight both --long)
    if [[ $n == 900 ]]; then args=(straight midi); fi
    if [[ $n == 902 ]]; then args=(onset both); fi
    for role in C A; do
        guard
        python3 -B "$kit/r127/take.py" "$role" "$n" "${args[@]}" --dir "$work"
    done
    python3 -B "$kit/r127/compare.py" "$work/$n" --separate-hosts
done
guard
if [[ -n ${1:-} ]]; then
    export PLAYWRIGHT_BROWSERS_PATH=${PLAYWRIGHT_BROWSERS_PATH:-/opt/playwright}
    "${PLAYWRIGHT_PYTHON:-/opt/browser-venv/bin/python}" -B r127/page.py "$1"
fi
guard
