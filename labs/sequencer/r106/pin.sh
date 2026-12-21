#!/usr/bin/env bash
# Materialize only the upstream headers, fixed bank and role generator.
# Uses local immutable Git objects. No sibling checkout or device activity.
set -euo pipefail
cd "$(dirname "$0")/.."
case "${1:-}" in
  r101) rev=3e51dc1857a76ee8c4a7ca0192a71ab9c0dfe433 ;;
  r105) rev=64061fdd9210dfe88fb06931cbe32bf4b68a3c8a ;;
  *) exit 2 ;;
esac
out="build/r106/$1"
mkdir -p "$out"
git -C ../.. archive "$rev" labs/apc-emulator/{performance,r66/files.hpp,r68/drums.hpp,r101/{player.hpp,build.sh,r96/host.hpp,r97/speaker.hpp,r99}} labs/lua-runtime/vendor/lua-5.4.8.tar.gz labs/patchbay/{include,src/engine.cpp} | tar -xf - -C "$out" --strip-components=1
(cd "$out/apc-emulator" && bash r101/build.sh prepare)
# Public, synthetic R98 reference bytes. No card or storage services.
git show afd6c86643137193e262bf1ee7957ff1668a95de:labs/mmedia/r98/stage/BANK.BIN >"$out/reference.bin"
python3 - "$out" <<'PY'
from pathlib import Path
import sys, zlib
p = Path(sys.argv[1])
b = (p / 'reference.bin').read_bytes()
assert len(b) == 64648 and zlib.crc32(b) == 0xbf5ab681
(p / 'reference.inc').write_text('\n'.join(','.join(map(str, b[i:i+32])) + ',' for i in range(0, len(b), 32)))
PY
echo "$rev" > "$out/pinned"
