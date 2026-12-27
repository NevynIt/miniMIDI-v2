#!/usr/bin/env bash
# Run in a clean Git checkout with the Labs toolchain. Output goes to build/site.
set -euo pipefail
cd "$(dirname "$0")/../.."
export PATH="/usr/local/bin:/usr/bin:$PATH:/opt/emsdk/upstream/emscripten"
out="$PWD/build/site"
mkdir -p build
mkdir "$out"  # Never mix old assets or a developer's files into a release.
touch "$out/.nojekyll"
cp LICENSE "$out/"

# Ship the public browser builds, including fonts, offline companions and notices.
for lab in dsp-vm sequencer patchbay lua-runtime; do
    cp -R "labs/$lab/dist" "$out/$lab"
done

# Ship browser-only outputs. Keep device tools, fixture logs and recordings out.
cp -R labs/audio-buffers/build/site "$out/audio-buffers"
sed -i 's|https://ai.dweomyr.it/minimidi|https://nevynit.github.io/miniMIDI-v2/|g' "$out/audio-buffers/app.js"
for asset in core.js APC-Live.html; do
    test -s "labs/apc-emulator/web/live/$asset" || { echo "Run make -C labs/apc-emulator live first" >&2; exit 1; }
done
cp -R labs/virtual-rig/web "$out/virtual-rig"
# The dependency explorer and dispatch information stay on authenticated Labs.
mkdir "$out/apc-emulator"
tar --exclude='./firmware' --exclude='./contracts' -C labs/apc-emulator/web -cf - . | tar -C "$out/apc-emulator" -xf -
cp -R labs/contract-design/web "$out/contracts"
# Preserve links and direct downloads from the previous gallery layout.
cp -R "$out/contracts" "$out/apc-emulator/contracts"
sed -i '/href="\.\/firmware\//d' "$out/apc-emulator/index.html"
cp labs/apc-emulator/GRIDPICO-LICENSE "$out/apc-emulator/GRIDPICO-LICENSE.txt"
cp labs/virtual-rig/docs/GRIDPICO-LICENSE "$out/virtual-rig/GRIDPICO-LICENSE.txt"

# Use the reviewed Vite build in the network-free gallery container. Keep the
# cover sheets and credits in one place. Never publish a user's library.
mkdir -p "$out/mmedia/assets"
cp labs/mmedia/artifacts/index.html labs/mmedia/public/{credits.txt,soundfonts-[012].png} "$out/mmedia/"
cp labs/mmedia/artifacts/assets/{index-*.js,index-*.css,worker-*.js,spessasynth_processor.min-*.js} "$out/mmedia/assets/"
cp labs/mmedia/artifacts/assets/{recorder,media241,catalog263,library272}.html "$out/mmedia/assets/"

# Studio bundles its companion files as blob URLs. The USB profile server stays private.
mkdir "$out/studio"
cp labs/usb-descriptors/artifacts/miniMIDI-Studio.html "$out/studio/index.html"
cp labs/usb-descriptors/artifacts/{First-Light.html,Studio.html,apc.html,NOTICES.txt} "$out/studio/"

# Explicit list so the physical workbench and its socket client stay off Pages.
mkdir "$out/probe-hub"
cp -R labs/probe-hub/licenses labs/probe-hub/web/{style.css,probe.js,probe.wasm,view.js} "$out/probe-hub/"
sed 's|href="./" style="color:inherit">Back to bench|href="../" style="color:inherit">All labs|' \
    labs/probe-hub/web/simulator.html > "$out/probe-hub/index.html"

# Package the static demos without their lab servers.
demo=docs/showcase/demos
mkdir "$out/stack-boot" "$out/object-store"
cp labs/virtual-rig/build/{r21/Stack,r48/Rehearsal,r89/Patch-views}.html "$out/virtual-rig/"
mkdir "$out/virtual-rig/r164"
cp labs/virtual-rig/r164/build/Crossing.html "$out/virtual-rig/r164/index.html"
(
    cd labs/stack-boot/r28
    python3 - "$out/stack-boot" <<'PYTHON'
import gzip, json, sys
from pathlib import Path
from runpy import run_path
from serve import models, sampler

dest = Path(sys.argv[1])
model = models()
assert len(model["cases"]) == 24
(dest / "models.json").write_text(json.dumps(model))
(dest / "sampler.pcm").write_bytes(sampler())
(dest / "switchback.pcm").write_bytes(gzip.decompress(Path("web/switchback.pcm.gz").read_bytes()))
# Match the browser-only projection served by Stack Boot. Do not copy raw bench traces.
halo = Path("../r104")
bars = run_path(str(halo / "verify.py"))["project"]()
template = (halo / "r104.html").read_text()
assert "/*take*/[]" in template
(dest / "r104.html").write_text(template.replace("/*take*/[]", json.dumps(bars)))
PYTHON
    cp ../r126/{r126.html,results/gaps.wasm} ../r137/r137.html \
        ../r144/{r144.html,r144.js,results/quartet.wasm} "$out/stack-boot/"
    cp web/{index.html,style.css,app.js,sound.js} ../r{40,41,44}/r*.{html,js} "$out/stack-boot/"
    # Pages runs only the local WASM rehearsal, even if a bridge is injected.
    sed -i -e 's/^const local=typeof window.alphaCommand.*$/const local=true;/' \
        -e '/if(!local)return window.alphaCommand(line);/d' "$out/stack-boot/r144.js"
    ! grep -q 'alphaCommand' "$out/stack-boot/r144.js" || exit 1
    # Browser simulations and their reviewed, read-only replay data.
    stack="$out/stack-boot"
    cp ../r205/{r205.html,boot205.wasm,boot205.c} ../r212/{r212.html,compiler.mjs} \
        ../r216/{r216.html,bios216.wasm} ../r217/{r217.html,tree217.wasm} \
        ../r253/{r253.html,allocator.mjs,images.mjs} \
        ../r{236,254,255,281}/r*.html "$stack/"
    cp ../r216/bios.c "$stack/bios216.c"
    cp ../r236/golden.json "$stack/trace236.json"
    for round in 254 255 281; do
        cp "../r$round/trace.json" "$stack/trace$round.json"
    done
    mkdir -p "$out/stack-boot/"{results,full/results}
    cp ../r40/results/cases.json ../r41/results/times.json ../r44/results/r44.json "$out/stack-boot/results/"
    cp ../r41/full/results/times.json "$out/stack-boot/full/results/"
    cp ../r73/results/times.json "$out/stack-boot/uart.json"
)
cp "$demo/object-store/index.html" labs/object-store/web/mark.svg "$out/object-store/"
cp labs/probe-hub/web/inspector.html "$out/probe-hub/"
python3 labs/probe-hub/tools/wiring.py "$out/probe-hub/wiring-explorer.html"

# These interactive diagrams stand alone. Keep research and module links on GitHub.
sed '/<link .*https:\/\/fonts\./d' labs/probe-hub/docs/bench-map.html > "$out/probe-hub/wiring.html"
repo=https://github.com/NevynIt/miniMIDI-v2/blob/main
sed -e "s|href=\"firmware-research/|href=\"$repo/docs/firmware-research/|g" \
    -e "s|'\.\./firmware/|'$repo/firmware/|g" docs/firmware-atlas.html > "$out/atlas.html"

cp docs/showcase/index.html docs/showcase/sets{,-it}.png docs/showcase/*.jpg "$out/"
cp labs/sequencer/web/fonts/{Space.woff2,Space-LICENSE.txt} "$out/"
python3 docs/showcase/extras.py "$out"
python3 docs/showcase/standalone.py "$out"
python3 docs/showcase/navigation.py "$out"
python3 docs/showcase/landings.py --public "$out"
python3 -B -c 'from docs.showcase.extras import check_public; from pathlib import Path; check_public(Path("build/site"))'
