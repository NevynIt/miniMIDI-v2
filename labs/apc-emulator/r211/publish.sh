#!/bin/bash
set -eu
cd "$(dirname "$0")"
bash wasm.sh
mkdir -p ../web/pixels
install -m644 index.html fixture/LICENSE build/pixel.wasm build/start.rgb ../web/pixels/
