"""Stage the sibling USB service without modifying its lab or source tree."""
from pathlib import Path
import json
import shutil
import subprocess
import sys

root = Path(__file__).resolve().parents[2]
usb = root.parent / "usb-descriptors"
tide = "--tide" in sys.argv
web = "--web" in sys.argv
stage = root / ("build-tide-web" if web else "build-tide" if tide else "build-harmony")
name = "Glass Tide" if tide else "Harmony"
for folder in (("src",) if web else ("firmware", "pico-drive", "src")):
    shutil.copytree(usb / folder, stage / folder, dirs_exist_ok=True)
(stage / "demo").mkdir(exist_ok=True)
page = root / ("web/tide.html" if tide else "pico/usb/start.html")
shutil.copyfile(page, stage / "demo/start.html")
(stage / "demo/README.TXT").write_text(
    "Glass Tide plays automatically. Monitor the stereo USB input at 48 kHz.\r\n"
    "Open START.HTM to play. The first note takes over. CC80 at 127 restarts.\r\n"
    "TIDE.TXT contains the DSP-VM assembly. Disable MIDI thru.\r\n" if tide else
    "Harmony is running. Open START.HTM or send C4 to Harmony.\r\n"
    "Record the returned MIDI and monitor the stereo USB input. Sweep CC1.\r\n")
build = stage / "build"
build.mkdir(exist_ok=True)
subprocess.run(["c++", "-std=c++17", "src/profile.cpp", "src/main.cpp", "-o", "build/profile"],
               cwd=stage, check=True)
profile = json.loads(subprocess.check_output(
    ["build/profile", "--midi", "1", "2", "miniMIDI " + name, name], cwd=stage))
if profile["errors"]:
    raise ValueError(profile["errors"])
(build / "profile.h").write_text(profile["header"])
src = root / "examples/harmony.rack"
if tide:
    # Reuse the exact MIDI insert with a new shared-panel instrument.
    text = src.read_text()
    start, body = text.split("@part Chimes Keys mix\n")
    route = body[body.index("@route "):]
    src = stage / "demo/TIDE.TXT"
    src.write_text(start + "@part Tide Keys mix\n" + (root / "pico/usb/tide.dsp").read_text() + route)
if tide and not web:
    cmake = stage / "firmware/CMakeLists.txt"
    marker = "MINIMIDI ../demo/start.html ../demo/README.TXT"
    config = cmake.read_text()
    if config.count(marker) != 1:
        raise ValueError("Check USB demo drive integration")
    cmake.write_text(config.replace(marker, marker + " ../demo/TIDE.TXT"))
subprocess.run([root / "build-FIXED16/cli", "pack", src, build / "harmony.dvr"], check=True)
image = (build / "harmony.dvr").read_bytes()
(build / "rack.inc").write_text(",".join(map(str, image)))

if web:
    sys.exit(0)

path = stage / "firmware/device.cpp"
device = path.read_text().replace("TIMER_IRQ_0 + id", "hardware_alarm_get_irq_num(id)")
def replace(marker, value):
    global device
    if device.count(marker) != 1:
        raise ValueError("Check USB kit integration at " + marker)
    device = device.replace(marker, value)

# The USB core is the sole TinyUSB caller. Drain on its millisecond timer
# as well as on incoming USB traffic so an isolated Note Off is returned.
replace('#include "engine.hpp"', '#include "engine.hpp"\nnamespace engine { bool receive(uint8_t *); }')
replace("    pico_drive_mount();", "    pico_drive_mount();\n    patch(1, 1, true);")
replace("            usb.sample();", """            usb.sample();
            uint8_t packet[4];
            for (int i=0; i<64 && engine::receive(packet); ++i)
                if (tud_mounted() && !tud_midi_packet_write(packet))
                    ++stats.drops;""")
path.write_text(device)
