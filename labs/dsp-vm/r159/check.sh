#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
b=build-r159
bash r159/prepare.sh
flags=(-std=c++17 -Wall -Wextra -Werror -O2)
for src in example test meter;do
    c++ "${flags[@]}" r159/"$src".cpp "$b/engine.o" -o "$b/$src"
done
"$b/example"
"$b/test"
echo 'desktop render 4 voices per 48 frames, median / p99 / max us / checksum'
"$b/meter"
c++ "${flags[@]}" -DHOST r159/take.cpp "$b/engine.o" -o "$b/ref"
"$b/ref" > "$b/ref.pcm" 2> "$b/ref.txt"
cat "$b/ref.txt"
echo '4833e3930323775e8f6932ebf2bae0712b9a7593e1dfaceac5aba6254ca7740d  build-r159/ref.pcm' | sha256sum -c
grep -q 'trace db7d47f5' "$b/ref.txt"
c++ "${flags[@]}" -DHOST -DLARGE r159/take.cpp "$b/engine.o" -o "$b/large"
"$b/large" 127 >"$b/large.pcm" 2>"$b/large.txt"
cat "$b/large.txt"
cmp "$b/ref.pcm" "$b/large.pcm"
grep -q 'trace db7d47f5' "$b/large.txt"
python3 - <<'PY'
import array
a=array.array('h',open('build-r159/ref.pcm','rb').read())
assert len(a)==96000 and a[-4800:].count(0)==4800 and a[::2]!=a[1::2]
print('stereo 48000 frames, peak',max(map(abs,a)),'final 50 ms silent')
PY
if [[ ${1:-} == --host ]];then exit;fi
c++ -std=c++20 -Wall -Wextra -Werror -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -no-pie \
  -Iinclude -I"$b" r159/{test,engine}.cpp -o "$b/san"
"$b/san" >"$b/san.txt"
echo 'ASan + UBSan passed'
bash r159/arm.sh
bash r159/wasm.sh
node r159/browser.cjs
