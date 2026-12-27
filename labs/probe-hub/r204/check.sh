#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p build
flags=(-Iinclude -I. -std=c11 -pedantic -Wall -Wextra -Werror -Os -fstack-usage)
src=(runner.c examples/pb.c examples/rr.c examples/call.c)
for name in pb rr call; do
    gcc "${flags[@]}" -c examples/$name.c -o build/$name.o
    gcc "${flags[@]}" -D${name^^} tests/independent.c build/$name.o -o build/$name
    build/$name
done
gcc "${flags[@]}" -c runner.c -o build/runner.o
gcc "${flags[@]}" demo.c build/{pb,rr,call,runner}.o -o build/replay
gcc "${flags[@]}" tests/contract.c build/runner.o -o build/test
build/test
# Consumers only need the public include directory.
g++ -std=c++17 -Wall -Werror -Iinclude -x c++ -fsyntax-only - <<'CPP'
#include <fixture.h>
static_assert(FW_FRAMES == 32 && FW_VERSION == 1 && FW_FIXTURE_VERSION == 1);
CPP
build/replay > build/native.csv
diff -u golden.csv build/native.csv
sed '2s/96438309/96438308/' build/native.csv > build/bad.csv
rc=0
diff -u golden.csv build/bad.csv >build/mismatch.diff || rc=$?
test "$rc" = 1
echo 'PASS standalone PB, RR, Callable, header import, exact PC trace and deliberate mismatch'
if [[ ${1:-} == pc ]]; then exit; fi
gcc -Iinclude -I. -O1 -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie tests/contract.c runner.c -o build/san
build/san
gcc -Iinclude -O1 -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie demo.c "${src[@]}" -o build/san-demo
build/san-demo | diff -u golden.csv -
"${WASM_CC:-/opt/emsdk/upstream/bin/clang}" --target=wasm32 -Oz -fno-builtin -nostdlib -Iinclude "${src[@]}" demo.c \
    -Wl,--no-entry,--export=replay,--export=blocks,--export=field,--strip-all -o build/trace.wasm
node tests/parity.cjs >build/wasm.csv
diff -u golden.csv build/wasm.csv
python3 embed.py
echo 'PASS ASan/UBSan and exact WASM trace'
