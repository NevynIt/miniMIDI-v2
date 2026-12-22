#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
for suite in native wasm arm graph compare; do
  echo "=== $suite"
  bash r157/build.sh "$suite"
done
node r157/follow.cjs
if [[ -f performance/build.sh ]]; then
  bash performance/build.sh native
  node performance/parity.cjs
  node r101/parity.cjs
  node r135/parity.cjs
  node tests/octave.cjs
fi
node r157/browser.cjs
