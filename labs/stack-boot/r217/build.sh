set -eu
cd "$(dirname "$0")"
base=${BASE:-/mnt/data/Firmware}
for n in 204 209; do (cd "$base/R$n"; sha256sum --quiet -c SHA256SUMS); done
grep -q 1ce55d19b1374744b0a157f0f4a245b5cda60c47 "$base/R204/REVISION"
grep -q d1f718a124df9ffffc58fb7a2256e99c3d111e20 "$base/R209/REVISION"
mkdir -p build
flags=(-I"$base/R204/include" -I"$base/R209/include" -std=c11 -Wall -Wextra -Werror -pedantic)
src=(registry.c "$base/R209/comm.c")
gcc "${flags[@]}" -Os -DNATIVE "${src[@]}" demo.c -o build/demo
build/demo <actions.txt >build/native.csv
/opt/emsdk/upstream/bin/clang "${flags[@]}" -Oz --target=wasm32 -nostdlib -fno-builtin "${src[@]}" demo.c -Wl,--no-entry,--export=field,--export=step,--strip-all -o build/tree.wasm
