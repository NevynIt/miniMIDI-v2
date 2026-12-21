#!/usr/bin/env bash
# Run offline. All temporary outputs stay outside every checkout.
set -euo pipefail
ulimit -c 0
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
node r98/pack.mjs "$work/release"
for path in stage/{BANK.BIN,LICENSE.TXT} flash/BANK.BIN vectors.json mmb1.hpp; do
    cmp "r98/$path" "$work/release/$path"
done
(cd "$work/release" && sha256sum --quiet -c SHA256SUMS)
bash r98/wasm.sh >"$work/reader.js"
cmp r98/reader.js "$work/reader.js"
node r98/check.mjs "$work/release"

# Pin the same Live mapping and host Lua source as the R9 baseline. Do not
# depend on a sibling checkout's generated headers, build cache or branch.
pin=7abeff13487f99edf4a90ba75ce760a6afa2f92e
git -C ../.. archive "$pin" labs/{apc-emulator/{performance,r66/files.hpp,r68/drums.hpp},lua-runtime/vendor/lua-5.4.8.tar.gz,patchbay/{include,src/engine.cpp},sequencer/{include,src}} | tar -xf - -C "$work"
apc="$work/labs/apc-emulator"
roles=$(cd "$apc" && bash performance/roles.sh)
printf 'inline constexpr char kitDefinition[] = "%s";\n' "$roles" >"$work/kit_roles.inc"
g++ -std=c++20 -O1 -g -Wall -Wextra -Werror -no-pie -fsanitize=address,undefined \
    -fno-sanitize-recover=all -DPATCHBAY_FIXED16 -I"$work/release" -I"$work" \
    -I"$apc/performance" -I"$work/labs/patchbay/include" -I"$work/labs/sequencer/include" \
    r98/check.cpp "$work/labs/patchbay/src/engine.cpp" "$work/labs/sequencer/src/"{editor,player,transport,record}.cpp -o "$work/check"
(cd "$work/release" && "$work/check")

# Compile for Alpha's CPU. This is a relocatable object, not a firmware link.
arm-none-eabi-g++ -mcpu=cortex-m33 -mthumb -std=c++17 -Os -Wall -Wextra -Werror \
    -fno-exceptions -fno-rtti -I"$work/release" -c r98/example.cpp -o "$work/example.o"
arm-none-eabi-size "$work/example.o"
