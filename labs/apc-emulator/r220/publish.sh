#!/bin/bash
set -eu
cd "$(dirname "$0")"
bash wasm.sh
mkdir -p ../web/gestures
install -m644 index.html inputs.txt dep/LICENSE build/panel.wasm ../web/gestures/
