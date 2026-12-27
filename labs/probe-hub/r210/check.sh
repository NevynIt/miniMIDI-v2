#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p build
flags=(-Iinclude -std=c11 -Wall -Wextra -Werror -pedantic)
gcc "${flags[@]}" -Os -fstack-usage -c control.c -o build/control.o
gcc "${flags[@]}" -Os -Itests/t05 tests/contract.c tests/t05/runner.c build/control.o -o build/test
build/test
gcc "${flags[@]}" -Os demo.c build/control.o -o build/replay
build/replay >build/native.csv
diff -u golden.csv build/native.csv
g++ -std=c++17 -Iinclude -Wall -Werror -x c++ - -x none build/control.o -o build/import <<'CPP'
#include "control.h"
int main(){ hc_port p{}; return hc_attach(&p,1,1,48000); }
CPP
build/import
echo 'PASS C++17 consumer and exact native CSV'
if [[ ${1:-} == pc ]]; then exit; fi
san=(-O1 -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie)
gcc "${flags[@]}" "${san[@]}" -Itests/t05 control.c tests/contract.c tests/t05/runner.c -o build/san
build/san
gcc "${flags[@]}" "${san[@]}" control.c demo.c -o build/san-demo
build/san-demo |diff -u golden.csv -
bash wasm.sh
node tests/parity.cjs >build/wasm.csv
diff -u golden.csv build/wasm.csv
python3 embed.py
echo 'PASS ASan/UBSan and exact WASM CSV'
