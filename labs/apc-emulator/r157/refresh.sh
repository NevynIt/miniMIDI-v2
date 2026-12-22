#!/usr/bin/env bash
# Existing APC lab, with prepared R135 fixtures. No transport/device access.
set -euo pipefail
cd "$(dirname "$0")/.."
bash performance/build.sh web
bash r101/web.sh
bash r135/web.sh fast
make surfaces
bash r157/build.sh web
bash pocket/wasm.sh
# Preserve the separately published P85 mirror and each existing WebView shell.
python3 - <<'PY'
from pathlib import Path
import base64, re
wasm=base64.b64encode(Path("pocket/out/pocket.wasm").read_bytes()).decode()
for target in ["web/pocket/index.html","web/p85-wrap/index.html"]:
    path=Path(target)
    result,count=re.subn(r'WASM="[A-Za-z0-9+/=]+"','WASM="'+wasm+'"',path.read_text())
    assert count==1
    path.write_text(result)
PY
