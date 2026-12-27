#!/bin/bash
set -euo pipefail
ulimit -c 0
src=$(cd "$(dirname "$0")";pwd)
d=/mnt/data/Crossing-1.5
t=${1:-$(mktemp -d)}
mkdir -p "$t/log"
cd "$t"; t=$PWD
export PYTHONDONTWRITEBYTECODE=1 PYTHONPATH=/workspace/labs/probe-hub/labs/probe-hub/build/yd-pre-console/emul
export UNICORN_PATH=$PYTHONPATH CHROME=/opt/playwright/chromium-1161/chrome-linux/chrome
for i in R17{7,8,9} R18{0..4};do (cd "$d/$i"; sha256sum --quiet -c SHA256SUMS); done
cp -a "$d"/R18{0..4} .
cp -a "$d/R177" r177
cp -a "$d/R178" R178
cp -a "$d/R179" R179
linux15(){ cd R180; bash build.sh; for a in armhf arm64; do cmp crossing15-$a.tar.gz build/crossing15-$a.tar.gz;done; }
studio(){ cd R181/source; MISSING="$PWD/Missing.mmp" bash r181/verify.sh "$PWD/R178" "$PWD/../rebuilt"; cmp ../rebuilt/Studio.html ../Studio.html; }
room(){ cd R182; bash verify.sh exchange; }
four(){ cd R183; export WORK=$PWD/work CROSSING=$PWD; mkdir "$WORK"; bash verify.sh; for b in waveshare_rp2040_pizero r9_weact waveshare_rp2040_zero yd163; do bash emu.sh "$b"; cmp "$WORK/$b/release.uf2" "firmware/$b.uf2"; done; }
hub(){ cd R184; bash build.sh; sed "s|cd /mnt/data/Crossing-1.5/R178|cd $t/R178|" test.sh | bash -e; cmp WS34641-R184.uf2 build/WS34641-R184.uf2; }
pids=()
for job in linux15 four hub studio room; do
 ( "$job"; echo PASS ) > log/$job.txt 2>&1 & pids+=($!)
done
rc=0
for id in "${pids[@]}"; do wait "$id" || rc=1;done
exit "$rc"
