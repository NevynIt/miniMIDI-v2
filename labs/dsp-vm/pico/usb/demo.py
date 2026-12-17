"""Stage the sibling USB service without modifying its lab or source tree."""
from pathlib import Path
import json
import shutil
import subprocess

root = Path(__file__).resolve().parents[2]
usb = root.parent / "usb-descriptors"
stage = root / "build-harmony"
for folder in ("firmware", "pico-drive", "src"):
    shutil.copytree(usb / folder, stage / folder, dirs_exist_ok=True)
(stage / "demo").mkdir(exist_ok=True)
shutil.copyfile(root / "pico/usb/start.html", stage / "demo/start.html")
(stage / "demo/README.TXT").write_text(
    "Harmony is running. Open START.HTM or send C4 to Harmony.\r\n"
    "Record the returned MIDI and monitor the stereo USB input. Sweep CC1.\r\n")
build = stage / "build"
build.mkdir(exist_ok=True)
subprocess.run(["c++", "-std=c++17", "src/profile.cpp", "src/main.cpp", "-o", "build/profile"],
               cwd=stage, check=True)
profile = json.loads(subprocess.check_output(
    ["build/profile", "--midi", "1", "2", "miniMIDI Harmony", "Harmony"], cwd=stage))
if profile["errors"]:
    raise ValueError(profile["errors"])
(build / "profile.h").write_text(profile["header"])
image = (build / "harmony.dvr").read_bytes()
(build / "rack.inc").write_text(",".join(map(str, image)))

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
