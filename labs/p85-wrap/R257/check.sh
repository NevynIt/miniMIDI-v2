#!/bin/bash
set -eu
cd "$(dirname "$0")"
p=${FIRMWARE:-/mnt/data/Firmware}
(cd "$p"; sha256sum -c "$OLDPWD/pins"; for i in 204 207 209 215 240; do (cd R$i; sha256sum --quiet -c SHA256SUMS); done)
mkdir -p out
inc=(-Iportable -I../portable -I"$p/R204/include" -I"$p/R207" -I"$p/R209/include" -I"$p/R215" -I"$p/R240" -Wall -Wextra -Werror)
em=/opt/emsdk/upstream/emscripten
for mode in native wasm; do
 cc=gcc; cxx=g++; opts=(-O1 -fsanitize=address,undefined -fno-sanitize-recover=all); link=(-no-pie -o out/native)
 if [[ $mode == wasm ]];then cc=$em/emcc; cxx=$em/em++; opts=(-Os); link=(-sSINGLE_FILE -sMODULARIZE -sEXPORT_NAME=Replay -sENVIRONMENT=node,web -o out/demo.js); fi
 objs=()
 for src in "$p"/{R209/comm,R240/action,R207/memory,R215/async215}.c; do
 o=out/$mode-$(basename "$src").o; objs+=("$o")
 "$cc" -std=c11 "${inc[@]}" "${opts[@]}" -c "$src" -o "$o"
 done
 "$cxx" -std=c++17 -fno-exceptions -fno-rtti "${inc[@]}" "${opts[@]}" replay.cpp "${objs[@]}" "${link[@]}"
 if [[ $mode == native ]];then out/native >out/native.csv; else node -e "require('./out/demo.js')()" >out/wasm.csv; fi
 sha256sum out/$mode.csv; test "$(sha256sum out/$mode.csv | cut -d" " -f1)" = "$(cat golden.sha)"
done
cmp out/native.csv out/wasm.csv
for cpu in cortex-m0plus cortex-m33; do
 arm-none-eabi-g++ -mcpu="$cpu" -mthumb -Os -std=c++17 -fno-exceptions -fno-rtti -fstack-usage "${inc[@]}" -c replay.cpp -o out/$cpu.o
 arm-none-eabi-size out/$cpu.o
 arm-none-eabi-objdump -s -j .data out/$cpu.o|tail -1|sed "s/ *$//"
 sort -k2nr -t$'\t' out/$cpu.su|head -4
done
sha256sum out/*.o out/demo.js
python3 - <<'PY'
from pathlib import Path
Path('out/i02.html').write_text(Path('page.html').read_text().replace('/*module*/',Path('out/demo.js').read_text()))
PY
