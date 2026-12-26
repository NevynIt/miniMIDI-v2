#!/bin/bash
set -eo pipefail
cd "$(dirname "$0")"
if [[ -f SHA256SUMS ]];then sha256sum --quiet -c SHA256SUMS;fi
if [[ -d base ]];then export BASE="$PWD/base";fi
bash build.sh
bash test.sh |tee build/checks.txt
if [[ -f WS34641-R177.uf2 ]]; then cmp WS34641-R177.uf2 build/WS34641-R177.uf2;fi
