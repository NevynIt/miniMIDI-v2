#!/usr/bin/env bash
# Offline only. No USB access, playback or deployment.
set -euo pipefail
cd "$(dirname "$0")/.."
build=build/r29
cmake -S r29 -B "$build/host" -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build "$build/host" -j4
python3 - "$build/host/hub_program" <<'PY'
from hashlib import sha256
import base64
import json
import struct
from pathlib import Path
import subprocess
import sys
import tempfile
report = json.loads(Path("r29/results/take.json").read_text())
c = report["stats"][2]
with tempfile.TemporaryDirectory() as work:
    take = Path(work)/"reference"
    subprocess.run([sys.argv[1],str(report["seconds"]),str(c["edit"]),str(c["undo"]),take],check=True)
    data = take.read_bytes()
    assert len(data)==report["seconds"]*72*1500
    assert sha256(data).hexdigest()==report["takeSha256"]
    print("The re-render matches the concert record digest")
    page=Path("web/index.html").read_text()
    trace=base64.b64decode(page.split('id="r29-data">',1)[1].split("</script>",1)[0])
    assert len(trace)==1200*6
    peak=0
    for i,(k,cues,flags,*samples) in enumerate(struct.iter_unpack("<IHH32h",data)):
        assert i==k
        peak=max(peak,abs(min(samples)),max(samples))
        if (k+1)%150==0:
            assert struct.unpack_from("<HHH",trace,(k//150)*6)==(peak,cues,flags)
            peak=0
    print("All 1,200 displayed bins match the re-render")
PY
if [[ "${1:-}" != --arm ]]; then exit 0; fi
: "${PICO_SDK_PATH:?Pico SDK required}"
# Use the same pinned checkout as Probe Hub. Do not fetch or patch the SDK.
src="${TINYUSB_REPO:-/workspace/labs/probe-hub/labs/probe-hub/build/tinyusb-next}"
mkdir -p "$build/tinyusb"
git -C "$src" archive dae3f9a366bfcddbf9dcf1b48d7500286a849539 | tar -xf - -C "$build/tinyusb"
cmake -G Ninja -B "$build/fw" -S r29 -DCMAKE_BUILD_TYPE=Release -DPICO_TINYUSB_PATH="$PWD/$build/tinyusb" -DRIG=ON -DPICO_BOARD=pico
cmake -G Ninja -B "$build/pico2" -S r29 -DCMAKE_BUILD_TYPE=Release -DMODEL=ON -DPICO_BOARD=pico2
for b in fw pico2; do
    cmake --build "$build/$b" -j4
    arm-none-eabi-size "$build/$b/hub_program.elf"
done
sha256sum "$build/fw/hub_program.bin"
