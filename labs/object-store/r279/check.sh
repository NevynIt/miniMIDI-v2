#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
b=${FIRMWARE:-/mnt/data/Firmware}
echo "7673a6238d09a149444e4a22d8506fcead448170dfea70f809279e8df2a5ee19  $b/R269/SHA256SUMS
17f76f1cd78594cdacc0961fc4b392c6f0ac8225679b5801f8202a9e003b19f2  $b/R238/SHA256SUMS"|sha256sum --quiet -c -
for n in 269 238; do (cd "$b/R$n";sha256sum --quiet -c SHA256SUMS);done
sha256sum --quiet -c inputs.sha
w=$(mktemp -d)
trap 'rm -rf "$w"' EXIT
cp *.csv replay.py embed.py view.html "$w/"
(cd "$w";python3 replay.py "$b" > evidence.txt;python3 embed.py)
for x in evidence.txt calls.json latency.csv index.html;do cmp "$x" "$w/$x";done
echo PASS archived captures and synthetic comparison
