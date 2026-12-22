#!/usr/bin/env bash
# Extract immutable inputs into an ignored directory. No checkout or network changes.
set -euo pipefail
cd "$(dirname "$0")/.."
[[ ! -e /tmp/minimidi-watch-20261219/STOP && ! -L /tmp/minimidi-watch-20261219/STOP ]]
apc=7abeff13487f99edf4a90ba75ce760a6afa2f92e
bank=afd6c86643137193e262bf1ee7957ff1668a95de
out=$PWD/build-r99
mkdir -p "$out"
git -C ../.. archive "$apc" labs/{apc-emulator/{performance,web/live,web/preview.js,web/apc-key-25.js,r66/files.hpp,r68/drums.hpp},lua-runtime/vendor/lua-5.4.8.tar.gz,patchbay/{include,src},sequencer/{include,src},usb-descriptors/{pico-drive,src,r50,r80}} | tar xf - -C "$out"
git -C ../.. archive "$bank" labs/mmedia/{LICENSE,src/samples.js,r46/originals.js,r46/manifest.json,r98} | tar xf - -C "$out"
cd "$out/labs/apc-emulator"
mkdir -p build/live
record=$(bash performance/roles.sh)
[[ $record =~ ^ROLES\ [0-7]{64}$ ]]
printf 'inline constexpr char kitDefinition[] = "%s";\n' "$record" > build/live/kit_roles.inc
patch --silent -p1 < "$out/../r99/live.patch"
cp "$out/../r99/player.hpp" ../mmedia/r98/mmb1.hpp performance/
cd ../mmedia
if [[ ! -e "$out/bank" ]]; then node r98/pack.mjs "$out/bank"; fi
cmp "$out/bank/stage/BANK.BIN" r98/stage/BANK.BIN
cmp "$out/bank/flash/BANK.BIN" r98/flash/BANK.BIN
cmp "$out/bank/vectors.json" r98/vectors.json
cp "$out/bank/embedded.hpp" ../apc-emulator/performance/
