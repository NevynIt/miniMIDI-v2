"""Distribute the APC players, simulator and dependencies."""
import json
import os
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED

lab = Path(__file__).resolve().parents[1]
root = lab.parents[1]
web = lab / "web"
usb = web / "standard/usb"
project = json.loads((usb / "project.json").read_text())
dest = usb / "miniMIDI-APC.zip"
sdk = Path(os.environ["PICO_SDK_PATH"])
tiny = Path(os.environ["PICO_TINYUSB_PATH"])

with ZipFile(dest.with_suffix(".part"), "w", ZIP_DEFLATED) as z:
    def include(folder, files):
        for name in files.split():
            path = (folder / name).resolve()
            z.write(path, path.relative_to(root))

    include(root, "LICENSE")
    include(root / "configurator/native-loader", "boot.hpp receiver.cpp identity.c CMakeLists.txt build-designer.sh boards/waveshare_rp2350_usb_c.h")
    include(lab / "usb-host", "panel.hpp main.cpp CMakeLists.txt tusb_config.h test.cpp build.sh waveshare.cmake standalone.cpp standalone.hpp speaker.hpp status.hpp replay.py")
    include(lab.parent / "stack-boot/r163", "captures.inc")
    include(lab / "tests", "usb-replay.mjs usb-touch.cjs")
    include(lab, "r135/keys.hpp r66/files.hpp r68/drums.hpp")
    include(lab / "performance", "panel.hpp controls.hpp kit.hpp song.hpp music.hpp")
    include(lab.parent / "patchbay", "include/patchbay/engine.hpp src/engine.cpp")
    include(lab.parent / "sequencer", """include/mini/cues.hpp include/mini/detail/state.hpp
        include/mini/sequencer.hpp src/editor.cpp src/internal.hpp src/record.cpp src/player.cpp src/transport.cpp""")
    include(web, "apc-key-25.js standard/captions.js standard/model.js")
    include(web / "standard/native", "abi.hpp module.hpp group.js protocol.js link-project.js")
    include(usb, """index.html live.css live.js io.js labels.js ports.js instrument.wasm project.json
        apc-live-pico.uf2 apc-live-pico2.uf2 apc-live-waveshare-rp2350-usb-c.uf2 apc-standalone-waveshare-rp2350-usb-c.uf2
        apc-host-pico.uf2 apc-host-pico2.uf2""")
    for filename, code in project["files"].items():
        assert Path(filename).name == filename
        if (usb / filename).is_file():
            assert code == (usb / filename).read_text()
        z.writestr(str((usb / filename).relative_to(root)), code)
    z.write(sdk / "LICENSE.TXT", "licenses/Pico-SDK.txt")
    z.write(sdk / "lib/tinyusb/LICENSE", "licenses/TinyUSB-device.txt")
    z.write(tiny / "LICENSE", "licenses/TinyUSB-host.txt")
    z.write(lab / "usb-host/README.md", "README.md")
dest.with_suffix(".part").replace(dest)
