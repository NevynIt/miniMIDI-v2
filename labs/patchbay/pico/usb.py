"""Stage the sibling lab's USB profile and unmodified TinyUSB callbacks in the build tree."""
import json
import subprocess
import sys
from pathlib import Path

usb, profile_exe, dest = map(Path, sys.argv[1:])
profile = json.loads(subprocess.check_output([profile_exe, "--midi", "2", "2",
                                             "miniMIDI Night Ferry", "Ferry A", "Ferry B"]))
if profile["errors"] or profile["channels"] != 2 or profile["midiPorts"] != 2:
    raise SystemExit("Failed to generate stereo USB profile")
(dest / "profile.h").write_text(profile["header"])
(dest / "profile.json").write_text(json.dumps(profile, indent=2))
source = (usb / "firmware/device.cpp").read_text()
# Leave the original callbacks intact, including the endpoint close workaround.
# Lifecycle is different here. Closing the page must not shut down the piece.
begin = source.index("uint8_t const* tud_descriptor_device_cb()")
end = source.index("void tud_cdc_line_state_cb", begin)
assert "tud_audio_tx_done_pre_load_cb" in source[begin:end]
(dest / "usb-callbacks.inc").write_text(source[begin:end])
