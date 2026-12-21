#!/usr/bin/env bash
# Read immutable producer objects. Never builds in another owner's tree.
set -euo pipefail
cd "$(dirname "$0")/.."
test ! -e /tmp/minimidi-watch-20261219/STOP
b=build-r118
mkdir -p "$b"
git -C ../.. archive 7abeff13487f99edf4a90ba75ce760a6afa2f92e:labs apc-emulator/{performance,r68} patchbay/{include,src/engine.cpp} sequencer/{include,src} | tar -C "$b" -xf -
git show 8824ebaa0cff82977492cdd221e902de4811f230:labs/patchbay/r117/rack.hpp >"$b/rack.hpp"
archive=vendor/lua-5.4.8.tar.gz
echo "4f18ddae154e793e46eeab727c59ef1c0c0c2b744e7b94219710d76f530629ae  $archive" | sha256sum --check --quiet
if ! test -x "$b/lua-5.4.8/src/lua"; then
  tar xzf "$archive" -C "$b"
  make -s -C "$b/lua-5.4.8/src" -j4 generic
fi
cd "$b"
record=$(lua-5.4.8/src/lua -E apc-emulator/performance/roles.lua apc-emulator/performance/kit.lua)
[[ "$record" =~ ^ROLES\ [0-7]{64}$ ]]
printf 'inline constexpr char kitDefinition[] = "%s";\n' "$record" >kit_roles.inc
