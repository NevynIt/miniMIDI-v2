#!/usr/bin/env bash
set -euo pipefail
out=$(realpath -m "${1:?Supply the static demo directory}")
cd "$(dirname "$0")"
mkdir -p "$out"
em++ -std=c++17 -Wall -Wextra -Werror -O3 -I../../include lab.cpp ../D01/listen.cpp \
  --no-entry -sSINGLE_FILE -sENVIRONMENT=web -sMODULARIZE -sEXPORT_NAME=WindowsLab \
  -sEXPORTED_FUNCTIONS=_restart,_step,_stamp,_sample,_position,_small_bytes,_music_bytes,_render \
  -o "$out/windows.js"
cp style.css app.js lab.cpp ../D01/listen.cpp ../../include/minimidi/windows.hpp "$out/"
python3 - "$out" <<'PY'
from pathlib import Path
from html import escape
import sys
from zipfile import ZipFile, ZIP_DEFLATED

out = Path(sys.argv[1])
page = Path('index.html').read_text()
for name in ['listen.cpp', 'lab.cpp']:
    page = page.replace('@@'+name+'@@', escape((out/name).read_text()))
(out/'index.html').write_text(page)
with ZipFile(out/'windows-demo.zip', 'w', compression=ZIP_DEFLATED) as z:
    for name in ['LICENSE', 'include/minimidi/windows.hpp', 'examples/D01/listen.cpp',
                 'examples/D01/examples.cpp', 'examples/README.md', 'examples/build.sh',
                 'examples/check.cjs']:
        z.write('../../'+name, name)
    for name in ['README.md','build.sh','app.js','style.css','index.html','lab.cpp','verify.py']:
        z.write(name, 'examples/windows-demo/'+name)
PY
chmod 644 "$out"/{index.html,style.css,app.js,lab.cpp,listen.cpp,windows.hpp,windows.js,windows-demo.zip}
