#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
export BASE=${BASE:-/mnt/data/Firmware}
p=$BASE
(cd "$p";sha256sum --quiet -c "$OLDPWD/pins")
inc=()
for i in 204 205 206 207 208 209 213 217 225 226 234 236 237 254 282;do
 (cd "$p/R$i";sha256sum --quiet -c SHA256SUMS)
 inc+=(-I"$p/R$i" -I"$p/R$i/include")
done
mkdir -p build
cp "$p"/R254/build/stage.{elf,bin} build/
flags=(-fPIC -O2 -Wall -Wextra -Werror "${inc[@]}")
for f in lanes.c "$p"/{R254/identity,R205/boot205,R217/registry,R206/clock,R207/memory,R225/transform,R226/mix,R237/link}.c;do
 gcc -std=c11 "${flags[@]}" -c "$f" -o build/$(basename "$f").o
done
g++ -std=c++17 "${flags[@]}" -I"$p/R213/r35" -I"$p/R213/r213" -shared voice.cpp "$p"/R213/{r213/voice,r35/envelope}.cpp build/*.c.o -o build/gate.so
node source.cjs
export PYTHONPATH="$p/R254:$p/R236:/workspace/labs/dsp-vm/labs/dsp-vm/build-r132/tools:${PYTHONPATH:-}"
for i in 0 1 2 3;do python3 -B replay.py "$i";done
sha256sum -c golden.sha256
python3 - <<'PY'
import json,base64
from pathlib import Path
runs=[]
for i in range(4):
 r=json.loads(Path(f'build/{i}.json').read_text())
 r['audio']=base64.b64encode(Path(f'build/{i}.pcm').read_bytes()).decode()
 runs.append(r)
Path('build/index.html').write_text(Path('page.html').read_text().replace('/*SOUND*/',Path('sound.js').read_text()).replace('RUN_DATA',json.dumps(runs,separators=(',',':'))))
PY
