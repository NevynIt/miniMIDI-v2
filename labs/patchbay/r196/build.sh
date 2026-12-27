#!/bin/sh
set -eu
cd "$(dirname "$0")"
${EMXX:-/opt/emsdk/upstream/emscripten/em++} rack.cpp -O3 -std=c++17 --no-entry -sSTANDALONE_WASM -sFILESYSTEM=0 -sINITIAL_MEMORY=262144 -sSTACK_SIZE=32768 -sEXPORTED_FUNCTIONS=_buffer,_bytes,_clearRack,_process -o rack.wasm

python3 - <<'PY'
from pathlib import Path
import base64, html
text=lambda p:Path(p).read_text()
monitor=Path('../web/sound.js')
if monitor.exists(): Path('sound.js').write_bytes(monitor.read_bytes())
js='\n'.join(map(text,['sound.js','zip.js','fields.js','app.js']))
page=text('page.in').replace('@@JS@@',js).replace('@@WASM@@',base64.b64encode(Path('rack.wasm').read_bytes()).decode())
Path('index.html').write_text(page.replace('@@LICENSE@@',html.escape(text('LICENSE')+'\n'+text('TOOLS-LICENSE'))))
PY
