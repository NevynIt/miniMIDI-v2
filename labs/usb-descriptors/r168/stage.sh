#!/usr/bin/env bash
# Prepare a self-contained handoff. Consume but never modify the shared release.
set -euo pipefail
cd "$(dirname "$0")/.."
dest=${1:-/mnt/data/miniMIDI-parity/R168}
base=/mnt/data/miniMIDI-parity/R164/baseline
v=build/r168/r164
mkdir -p "$dest"/{baseline,inputs,tests,artifacts,projects,results,reference}
cp "$base"/../results/{events.csv,baseline.sha256,check.txt,sanitize.txt} "$dest/results/"
cp "$v"/reference/{Crossing.mmp,actions.inc} "$dest/reference/"
cp "$base"/{COMMON,build-record,one-minimidi}.md "$dest/baseline/"
git -C ../.. archive 1b2d4337a27f7948a8b3abcedb1964254c9f8c37 labs/virtual-rig/r164 > "$dest/inputs/r164.tar"
git -C ../.. show 2135009f55b1ae708fd3b76b2b631fc13e95f750:labs/usb-descriptors/artifacts/miniMIDI-Studio.html > "$dest/inputs/Studio-shell.html"
(cd "$dest/inputs" && sha256sum r164.tar Studio-shell.html > SHA256SUMS)
cp artifacts/{miniMIDI-Studio.html,NOTICES.txt} "$dest/artifacts/"
cp tests/{studio_sim,studio_browser}.py "$dest/tests/"
cp -R r168 "$dest/"
cp "$v"/reference/Crossing.mmp "$v"/build/{After,Return,Missing}.mmp "$dest/projects/"
cp "$v"/reference/LICENSE.txt "$dest/"
cp r168/README.md "$dest/"
if [[ -f r168/build-record.md ]]; then sed 's|](results/|](r168/results/|g;s|](../artifacts/|](artifacts/|g;s|](../web/|](web/|g' r168/build-record.md > "$dest/build-record.md"; fi
git rev-parse HEAD > "$dest/REVISION"
cd "$dest"
python3 - <<'PY'
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED
from pathlib import Path
with ZipFile('miniMIDI-Studio-Crossing.zip','w',ZIP_DEFLATED) as z:
    for name in ['artifacts/miniMIDI-Studio.html','README.md','LICENSE.txt','artifacts/NOTICES.txt',
                 'projects/Crossing.mmp','projects/After.mmp','projects/Return.mmp']:
        f=ZipInfo(Path(name).name,(2026,12,22,0,0,0))
        f.external_attr=0o644 << 16
        z.writestr(f,Path(name).read_bytes(),compress_type=ZIP_DEFLATED)
PY
find . -type f ! -path './SHA256SUMS' ! -path './build/*' -print0 | sort -z | xargs -0 sha256sum > SHA256SUMS
sha256sum --quiet --check SHA256SUMS
