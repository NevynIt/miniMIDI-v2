#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
base=${BASE:-/mnt/data/Firmware}
(cd "$base"; sha256sum -c "$OLDPWD/pins"; for n in 252 253;do (cd R$n; sha256sum --quiet -c SHA256SUMS);done; cd R252;sha256sum --quiet -c golden.sha256)
node prepare.mjs
node schema.mjs >schema.json
node test.mjs
node cli.mjs profile.json | diff -u golden.json -
python3 - <<'PY'
from pathlib import Path
s=Path('page.html').read_text()
for key,path in [('VALIDATOR','admission.mjs'),('INPUTS','inputs.json'),('PROFILE','profile.json')]:
 s=s.replace(key,Path(path).read_text().strip())
Path('index.html').write_text(s)
PY
