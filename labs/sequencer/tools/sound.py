"""Prepare the USB lab's Fixed16 Keys tables and validated USB profile in our build tree."""
import json
from pathlib import Path
import subprocess

usb = Path("../usb-descriptors").resolve()
out = Path("build/voice")
out.mkdir(parents=True, exist_ok=True)
for component in ["src", "dsp-vm", "host", "tests"]:
    dest = out / component
    if not dest.is_symlink():
        dest.symlink_to(usb/component, target_is_directory=True)
subprocess.run(["make", "-f", usb/"Makefile", "-j4", "build/keys.hpp", "build/profile",
                "build/studio-test"], cwd=out, check=True)
subprocess.run(["build/studio-test"], cwd=out, check=True)
result = subprocess.check_output(["build/profile", "--midi", "1", "2",
                                  "miniMIDI Sequencer", "Night Train"], cwd=out)
profile = json.loads(result)
assert not profile["errors"] and profile["channels"] == 2 and profile["midiPorts"] == 1
# Keep the USB lab's private prototype VID. Give this additional composite its own PID.
old = profile["device"]
assert old[8:12] == [254, 202, 82, 64]
new = old[:10]+[17,65]+old[12:]
def array(numbers):
    return "{" + ",".join(map(str,numbers)) + "}"
header = profile["header"].replace(array(old),array(new))
assert array(new) in header
(out/"build/profile.h").write_text(header)
print("Sequencer CAFE:4111, Fixed16, 48 kHz stereo. USB budget",profile["dpram"],"B")
