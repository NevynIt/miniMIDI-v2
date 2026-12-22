#!/bin/bash
# Build the pin from a committed checkout into a new absolute directory.
set -euo pipefail
cd "$(dirname "$0")"
dest=${1:-/mnt/data/miniMIDI-parity/R161}
[[ $dest == /* && ! -e $dest && ! -L $dest ]]
git diff --exit-code HEAD -- .
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
b=$d/handoff
mkdir -p "$b"/{bin,projects}
git -C ../../.. archive HEAD:labs/object-store/r161 | tar xC "$b"
git rev-parse HEAD > "$b/REVISION"
bash inputs.sh "$b/deps"
bash fat.sh "$b/deps"
cp -R "$b/deps/." "$d/"
cd "$b"
c++ -std=c++17 -Os -Wall -Wextra -Werror -fno-exceptions -fno-rtti -Iruntime example.cpp -o bin/example
(cd fixtures && ../bin/example) | cmp results/reference.txt -
bash suite.sh "$d" release | cmp results/integration.txt -
bash exchange.sh "$d" release | cmp results/exchange.txt -
cp "$d"/release/{pack,prepare,exchange,exchange.js,exchange.cjs} bin/
cp "$d"/release/{Full,USB,Relay,Return}.mmp projects/
cp deps/LICENSE .
find . -type f ! -name SHA256SUMS -print0 | LC_ALL=C sort -z | xargs -0 sha256sum > SHA256SUMS
sha256sum --quiet -c SHA256SUMS
mkdir "$dest"
cp -R . "$dest/"
