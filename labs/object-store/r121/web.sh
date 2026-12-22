#!/bin/bash
# Browser uses the actual R115 renderer and public R98 Reed, no private audio.
set -euo pipefail
cd "$(dirname "$0")"
b=$1/r121
mkdir -p "$b"
git -C ../../.. archive 3f43acb258aa labs/mmedia/r115/{alpha,take}.js labs/mmedia/r98/{read.js,reader.js,stage/BANK.BIN} |tar xC "$b"
cat > "$b/preview.js" <<'JS'
import {sampled,simulated} from './labs/mmedia/r115/take.js';
import {readBank} from './labs/mmedia/r98/read.js';
import encoded from './labs/mmedia/r98/stage/BANK.BIN';
const bank=Uint8Array.from(atob(encoded),c=>c.charCodeAt(0));
export function render(hybrid,edited) {
  const patch=edited?{attack:127,release:0}:{attack:5,release:38};
  return hybrid?simulated(patch):sampled(readBank(bank).get(8),patch);
}
JS
/workspace/labs/mmedia/labs/mmedia/node_modules/.bin/esbuild "$b/preview.js" --bundle --global-name=night121 --target=es2020 --loader:.BIN=base64 --minify --outfile="$b/preview.min.js"
