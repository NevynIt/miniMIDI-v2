#!/usr/bin/env bash
# In an exported handoff. No lab, SDK or code generator needed.
set -euo pipefail
cd "$(dirname "$0")"
b=$(mktemp -d)
trap 'rm -rf "$b"' EXIT
c++ -std=c++20 -Wall -Wextra -Werror -O2 -fno-exceptions -fno-rtti -c runtime/engine.cpp -o "$b/engine.o"
c++ -std=c++17 -Wall -Wextra -Werror -O2 -Iruntime reference/example.cpp "$b/engine.o" -o "$b/example"
"$b/example"
c++ -std=c++17 -Wall -Wextra -Werror -O2 -Iruntime -DHOST reference/take.cpp "$b/engine.o" -o "$b/render"
"$b/render" >"$b/check.pcm" 2>"$b/check.txt"
cmp "$b/check.pcm" reference/ref.pcm
grep 'trace db7d47f5' "$b/check.txt"
sha256sum "$b/check.pcm"
