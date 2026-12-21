#!/usr/bin/env bash
# No APC sources required to regenerate the two artifacts.
set -euo pipefail
cd "$(dirname "$0")/.."
test ! -e /tmp/minimidi-watch-20261219/STOP
echo "5a8d84785ba4920b1a0fb113df653f69d2f9ce2807ab19ab8fcccaf882a21f1e  r07/afterglow.sqc" |sha256sum --check --quiet
archive=vendor/lua-5.4.8.tar.gz
echo "4f18ddae154e793e46eeab727c59ef1c0c0c2b744e7b94219710d76f530629ae  $archive" |sha256sum --check --quiet
b=build-r107
mkdir -p "$b"
if [[ ! -x "$b/lua-5.4.8/src/lua" ]]; then
  tar xzf "$archive" -C "$b"
  make -s -C "$b/lua-5.4.8/src" -j4 generic
fi
"$b/lua-5.4.8/src/lua" -E r107/export.lua "$b/afterglow.hpp" "$b/attacks.csv"
for file in afterglow.hpp attacks.csv; do
  if [[ ${1:-} == --write ]]; then cp "$b/$file" r107/; else cmp "$b/$file" "r107/$file"; fi
done
