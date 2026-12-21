#!/usr/bin/env bash
# Extract immutable, local Git inputs. No sibling checkout or device needed.
set -euo pipefail
cd "$(dirname "$0")"
test ! -e /tmp/minimidi-watch-20261219/STOP
base=7abeff13487f99edf4a90ba75ce760a6afa2f92e
bank=afd6c86643137193e262bf1ee7957ff1668a95de
layer=81454abfb2fb455463564aca1fdb264067389f1a
out=$PWD/../build-r117
mkdir -p "$out"
extract() {
    local revision=$1
    shift
    git -C ../../.. archive "$revision" "$@" | tar xf - -C "$out"
}
extract "$base" labs/{apc-emulator/{performance,r68/drums.hpp},lua-runtime/vendor/lua-5.4.8.tar.gz,sequencer/{include,src}}
extract "$bank" labs/mmedia/{LICENSE,r98/mmb1.hpp,r98/stage/BANK.BIN}
extract "$layer" labs/dsp-vm/r99/{player.hpp,live.patch}
extract 35957d078a6834d0a0dd67839cedad6585deef77 labs/audio-buffers/r120/{wire,control,adapter}.hpp
cd "$out/labs/apc-emulator"
mkdir -p build/live
roles=$(bash performance/roles.sh)
[[ "$roles" =~ ^ROLES\ [0-7]{64}$ ]]
printf 'inline constexpr char kitDefinition[] = "%s";\n' "$roles" > build/live/kit_roles.inc
patch --silent -p1 < ../dsp-vm/r99/live.patch
cp ../dsp-vm/r99/player.hpp ../mmedia/r98/mmb1.hpp performance/
python3 -B - <<'PY'
from pathlib import Path
from zlib import crc32
bank=Path('../mmedia/r98/stage/BANK.BIN').read_bytes()
assert len(bank)==64648 and crc32(bank)==0xbf5ab681
Path('build/live/bank.inc').write_text(',\n'.join(','.join(map(str,bank[i:i+32])) for i in range(0,len(bank),32)))
PY
touch "$out/.inputs"
