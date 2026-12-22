#!/usr/bin/env bash
# Run from the staged folder. No devices or sound output.
set -euo pipefail
ulimit -c 0
cd "$(dirname "$0")"
b=results
mkdir -p "$b"
flags=(-Wall -Wextra -Werror -fno-exceptions -fno-rtti -Iruntime -Irack)
src=(runtime/src/*.cpp)
if [[ "$*" == sanitize ]];then
 flags+=(-O1 -g -no-pie -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer)
 b=asan
 mkdir -p "$b"
else
 flags+=(-O2)
fi
g++ -std=c++20 "${flags[@]}" -c rack/engine.cpp -o "$b/rack.o"
g++ -std=c++17 "${flags[@]}" "${src[@]}" check.cpp -o "$b/check"
g++ -std=c++17 "${flags[@]}" "${src[@]}" example.cpp -DHOST "$b/rack.o" -o "$b/demo"
"$b/check" > "$b/controls.csv"
g++ -std=c++17 "${flags[@]}" "${src[@]}" follow.cpp -o "$b/follow"
"$b/follow" > "$b/follow.txt"
cat "$b/follow.txt"
tail -4 "$b/controls.csv"
"$b/demo" create "$b/ref.bin" "$b/full.pcm" > "$b/trace.csv"
"$b/demo" reload "$b/ref.bin" "$b/reload.pcm" > "$b/restart.csv"
python3 verify.py "$b"
g++ -std=c++17 "${flags[@]}" files.cpp -o "$b/files"
(cd "$b" && ./files)
if [[ "$*" != all ]];then exit;fi
export PATH="$PATH:/opt/emsdk/upstream/emscripten"
em++ -std=c++20 -O3 -fno-exceptions -fno-rtti -Iruntime -Irack "${src[@]}" rack/engine.cpp example.cpp \
  --no-entry -sSTANDALONE_WASM -sFILESYSTEM=0 -sSTACK_SIZE=32768 -sINITIAL_MEMORY=4194304 \
  -sEXPORTED_FUNCTIONS=_start,_pcm,_eventTrace,_footprint,_archive,_archiveBytes -o "$b/take.wasm"
node wasm.cjs "$b"
em++ -std=c++17 -O2 -Iruntime "${src[@]}" follow.cpp -sSINGLE_FILE -sASSERTIONS=1 -sSTACK_SIZE=131072 -sENVIRONMENT=node -o "$b/follow.cjs"
node "$b/follow.cjs" > "$b/wasm-follow.txt"
cmp "$b/wasm-follow.txt" "$b/follow.txt"
for target in m0 m33; do
  cpu=cortex-m33
  if [[ $target == m0 ]];then cpu=cortex-m0plus;fi
  arm-none-eabi-g++ -mcpu="$cpu" -mthumb -mfloat-abi=soft -std=c++20 -Os -ffunction-sections \
    -fdata-sections -fno-exceptions -fno-rtti -Iruntime -Irack -DARM "${src[@]}" rack/engine.cpp example.cpp \
    -nostartfiles -Tbare.ld -Wl,--gc-sections,-u,pcm,-u,archive,-u,eventTrace,-u,footprint,-Map,"$b/$target.map" \
    -o "$b/$target.elf"
  arm-none-eabi-size "$b/$target.elf"
  arm-none-eabi-objcopy -O binary "$b/$target.elf" "$b/$target.bin"
  python3 -B arm.py "$b" "$target"
done
