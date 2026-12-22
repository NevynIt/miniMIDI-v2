#!/usr/bin/env bash
# Read local Git objects only. All generated files stay in the lab build tree.
set -euo pipefail
cd "$(dirname "$0")"
test ! -e /tmp/minimidi-watch-20261219/STOP && test ! -L /tmp/minimidi-watch-20261219/STOP
out=$PWD/../build-r130
mkdir -p "$out"
extract() { git -C ../../.. archive "$@" | tar xf - -C "$out"; }
if [[ ${1:-} != full ]]; then
    extract 8824ebaa0cff82977492cdd221e902de4811f230 labs/patchbay/r117/{lanes,rack,mix,worker}.hpp
    extract a1457522b30fe1f3f12ef38b5ea24832a5b68085 labs/dsp-vm/r119/{alpha,workers}.hpp
    extract a651c54991da2cf1c18c10dcb07f8627369f1658 labs/audio-buffers/r120/{adapter,control,wire,ring}.hpp
    touch "$out/.lanes"
fi
[[ ${1:-} != lanes ]] || exit 0
extract d51f31f6a6595ac9feeeeb34ebe6e0b87d3764c9 labs/sequencer/r125/fixtures/{trade.csv,played-grid.json,delta.json}
extract 3e51dc1857a76ee8c4a7ca0192a71ab9c0dfe433 labs/{apc-emulator/{performance,r66/files.hpp,r68/drums.hpp,r101},lua-runtime/vendor/lua-5.4.8.tar.gz,patchbay/{include,src},sequencer/{include,src}}
extract afd6c86643137193e262bf1ee7957ff1668a95de labs/mmedia/r98/{stage/BANK.BIN,stage/LICENSE.TXT,flash/BANK.BIN}
(cd "$out/labs/apc-emulator" && bash r101/build.sh prepare && cmp r101/r99/BANK.BIN ../mmedia/r98/flash/BANK.BIN)
python3 -B score.py
touch "$out/.inputs"
