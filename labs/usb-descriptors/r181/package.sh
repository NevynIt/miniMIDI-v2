#!/bin/bash
set -euo pipefail
a=${1:-/mnt/data/Crossing-1.5/R178}
d=${2:-/mnt/data/Crossing-1.5/R181}
(cd "$a"; sha256sum --quiet -c SHA256SUMS)
(cd "$d"; sha256sum --quiet -c "$OLDPWD/r181/evidence/files.txt")
mkdir -p "$d"/{source/{artifacts,r168},evidence}
mkdir -p "$d/source/R178"
cp -R "$a/." "$d/source/R178/"
cp -R r181 "$d/source/"
cp r168/{board.js,boards-test.js,view.html} "$d/source/r168/"
cp artifacts/{miniMIDI-Studio.html,NOTICES.txt} "$d/source/artifacts/"
cp build/r181/Missing.mmp "$d/source/"
cp "$a"/pack/GM/{GPL-2,NOTICE}.txt "$d/"
cp "$a"/{LICENSE,android-delta.txt,drum-power.csv} "$d/"
cp r181/{README.md,build-record.md} "$d/"
cp r181/evidence/* "$d/evidence/"
git rev-parse HEAD > "$d/REVISION"
cd "$d"
python3 - <<'PY'
from pathlib import Path
from zipfile import ZipFile,ZipInfo,ZIP_DEFLATED
from hashlib import sha256
files=sorted(p for p in Path('.').rglob('*') if p.is_file() and p not in [Path('SHA256SUMS'),Path('Studio-1.5.zip')])
with ZipFile('Studio-1.5.zip','w') as archive:
    for p in files:
        info=ZipInfo(str(p),(2026,12,24,0,0,0))
        info.external_attr=(p.stat().st_mode & 0xffff)<<16
        archive.writestr(info,p.read_bytes(),compress_type=ZIP_DEFLATED)
files.append(Path('Studio-1.5.zip'))
Path('SHA256SUMS').write_text(''.join(f'{sha256(p.read_bytes()).hexdigest()}  {p}\n' for p in files))
PY
sha256sum --quiet -c SHA256SUMS
unzip -tq Studio-1.5.zip
