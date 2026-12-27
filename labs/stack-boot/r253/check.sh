set -eo pipefail
cd "$(dirname "$0")"
export BASE=${BASE:-/mnt/data/Firmware}
python3 catalog.py | diff -u images.mjs -
cmp compiler.mjs "$BASE/R212/compiler.mjs"
node cli.mjs nodes.json | diff -u golden.json -
node test.mjs
