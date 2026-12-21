#!/usr/bin/env bash
# Use the lab's existing Lua release on the host. No firmware interpreter.
set -euo pipefail
out=build/live
lua=$out/lua-5.4.8/src/lua
if [[ ! -x "$lua" ]]; then
  archive=../lua-runtime/vendor/lua-5.4.8.tar.gz
  echo "4f18ddae154e793e46eeab727c59ef1c0c0c2b744e7b94219710d76f530629ae  $archive" | sha256sum --check --quiet
  mkdir -p "$out"
  tar xzf "$archive" -C "$out"
  make -s -C "$out/lua-5.4.8/src" -j4 generic >&2
fi
exec "$lua" -E performance/roles.lua "$@"
