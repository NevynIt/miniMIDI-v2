#!/usr/bin/env bash
# Offline proof. The browser test uses the already running web/ host, muted.
set -euo pipefail
cd "$(dirname "$0")/.."
stop=/tmp/minimidi-watch-20261219/STOP
running() { [[ ! -e $stop && ! -L $stop ]]; }
running
out=build/r135
mkdir -p "$out"
bash r135/build.sh
running
bash r135/build.sh fast direct
running
bash r105/test.sh > "$out/r105-test.txt"
tail -3 "$out/r105-test.txt"
bash r135/native.sh fast
running
bash r135/direct.sh fast | tee "$out/direct.txt"
running
bash r135/web.sh fast
node r135/parity.cjs | tee "$out/parity.txt"
running
bash r135/sanitize.sh | tee "$out/sanitized.txt"
running
export R135_URL=${R135_URL:-"http://$(hostname -I | awk '{print $1}'):8103/"}
for asset in index.html library.js desk.js library.css replay.json LICENSE.txt; do
    curl -fsS --noproxy '*' "${R135_URL}r135/$asset" | cmp - "web/r135/$asset"
done
node r135/browser.cjs | sed -E 's# http://.*$##' | tee "$out/host.txt"
running
python3 r101/check.py safe r105 r135 r135-raw | tee "$out/images.txt"
cat "$out"/{results,direct,parity,sanitized,host,images}.txt > "$out/evidence.txt"
sha256sum web/r135/{library.js,replay.json} >> "$out/evidence.txt"
echo "Report in $out/evidence.txt"
