#!/bin/bash
set -eu
cd "$(dirname "$0")"
bash build.sh
mkdir -p ../web/actions
install -m644 index.html build/apc.wasm ../GRIDPICO-LICENSE ../../../LICENSE ../web/actions/
