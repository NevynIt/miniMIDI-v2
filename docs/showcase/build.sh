#!/usr/bin/env bash
# Run in a clean source archive with the Labs toolchain. Output goes to build/site.
set -euo pipefail
cd "$(dirname "$0")/../.."
export PATH="/usr/local/bin:/usr/bin:$PATH"
out="$PWD/build/site"
mkdir -p build
mkdir "$out"  # Never mix old assets or a developer's files into a release.
touch "$out/.nojekyll"
cp LICENSE "$out/"

(cd labs/dsp-vm && bash tools/web.sh)
(cd labs/sequencer && make web)
(cd labs/patchbay && bash tools/web.sh)
(cd labs/lua-runtime && make web)

# Ship the public browser builds, including fonts, offline companions and notices.
for lab in dsp-vm sequencer patchbay lua-runtime; do
    cp -R "labs/$lab/dist" "$out/$lab"
done

# Ship browser-only outputs. Keep device tools, fixture logs and recordings out.
(cd labs/audio-buffers && bash build-web.sh)
cp -R labs/audio-buffers/build/site "$out/audio-buffers"
sed -i 's|https://ai.dweomyr.it/minimidi|https://nevynit.github.io/miniMIDI-v2/|g' "$out/audio-buffers/app.js"
(cd labs/apc-emulator && make web/surfaces/stock.js)
(cd labs/virtual-rig && make assets)
for lab in apc-emulator virtual-rig; do
    cp -R "labs/$lab/web" "$out/$lab"
done
cp labs/apc-emulator/GRIDPICO-LICENSE "$out/apc-emulator/GRIDPICO-LICENSE.txt"
cp labs/virtual-rig/docs/GRIDPICO-LICENSE "$out/virtual-rig/GRIDPICO-LICENSE.txt"
(cd labs/sequencer && /opt/browser-venv/bin/python tests/jump.py)
cp labs/sequencer/build/r03/jump.html "$out/sequencer/"
(cd labs/sequencer && /opt/browser-venv/bin/python r04/page.py)
cp labs/sequencer/build/r04/Glasshouse.html "$out/sequencer/"

# Render the sweep from the committed traces without the optional desktop kit.
(cd labs/dsp-vm && mkdir -p build-r05 && ln -s ../r05/results build-r05/native && python3 r05/view.py)
sed 's|<link rel="stylesheet" href="kit.css" data-ve-kit>|<meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><link rel="stylesheet" href="sweep.css">|' \
    labs/dsp-vm/build-r05/Sweep.src.html > "$out/dsp-vm/sweep.html"
cp docs/showcase/sweep.css "$out/dsp-vm/"

# Use the reviewed Vite build in the network-free gallery container. Keep the
# cover sheets and credits in one place. Never publish a user's library.
mkdir -p "$out/mmedia/assets"
cp labs/mmedia/artifacts/index.html labs/mmedia/public/{credits.txt,soundfonts-[012].png} "$out/mmedia/"
cp labs/mmedia/artifacts/assets/{index-*.js,index-*.css,spessasynth_processor.min-*.js} "$out/mmedia/assets/"

# Studio bundles its companion files as blob URLs. The USB profile server stays private.
mkdir "$out/studio"
cp labs/usb-descriptors/artifacts/miniMIDI-Studio.html "$out/studio/index.html"
cp labs/usb-descriptors/artifacts/{First-Light.html,Studio.html,apc.html,NOTICES.txt} "$out/studio/"

# Explicit list so the physical workbench and its socket client stay off Pages.
mkdir "$out/probe-hub"
cp -R labs/probe-hub/licenses labs/probe-hub/web/{style.css,probe.js,probe.wasm,view.js} "$out/probe-hub/"
sed 's|href="./" style="color:inherit">Back to bench|href="../" style="color:inherit">All labs|' \
    labs/probe-hub/web/simulator.html > "$out/probe-hub/index.html"

# Only reviewed browser snapshots. The two workbenches need no Python server on Pages.
demo=docs/showcase/demos
mkdir "$out/stack-boot" "$out/object-store"
cp "$demo"/stack-boot/{index.html,style.css,app.js,models.json} "$out/stack-boot/"
cp "$demo"/object-store/{index.html,mark.svg} "$out/object-store/"
cp "$demo"/sequencer/{Afterimage,Afterimage-AB}.html "$out/sequencer/"
cp "$demo/virtual-rig/Stack.html" "$out/virtual-rig/"
cp "$demo/audio-buffers/tape.html" "$out/audio-buffers/"
cp "$demo/probe-hub/inspector.html" "$out/probe-hub/"

# These interactive diagrams stand alone. Keep research and module links on GitHub.
sed '/<link .*https:\/\/fonts\./d' labs/probe-hub/docs/bench-map.html > "$out/probe-hub/wiring.html"
repo=https://github.com/NevynIt/miniMIDI-v2/blob/main
sed -e "s|href=\"firmware-research/|href=\"$repo/docs/firmware-research/|g" \
    -e "s|'\.\./firmware/|'$repo/firmware/|g" docs/firmware-atlas.html > "$out/atlas.html"

cp docs/showcase/index.html docs/showcase/sets{,-it}.png docs/showcase/*.jpg "$out/"
cp labs/sequencer/web/fonts/{Space.woff2,Space-LICENSE.txt} "$out/"
python3 docs/showcase/navigation.py "$out"
python3 docs/showcase/landings.py --public "$out"
