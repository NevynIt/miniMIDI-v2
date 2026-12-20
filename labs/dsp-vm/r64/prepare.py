"""Only copies under build-r64 get accessors. Use the actual Studio lookup functions."""
import math
import subprocess
from pathlib import Path

b = Path("build-r64")
src = Path("../usb-descriptors/ensemble/dsp-vm/src")
for name, accessor in (
    ("vm", "dsp::Phase pitch(unsigned key) { return dsp::usbPitch[key]; }"),
    ("native", "dsp::Sample fm(dsp::Phase p) { return dsp::wave(p); }"),
):
    path = name + ".cpp"
    (b / path).write_text((src / path).read_text() + "\nnamespace starter { " + accessor + " }\n")

# Match Studio's 90% FM waveform exactly. Only the delta storage differs.
points = [round(0.9 * 32768 * math.sin(math.tau * i / 256)) for i in range(256)]
(b / "compact.inc").write_text(",".join(map(str, points)) + "\n")
duo = Path("examples/duo.rack").read_text()
assert duo.startswith("@instrument Keys 2 b3 0 oldest 1 0") and duo.count("mul x, 0.2 ") == 1
for n, mode in [(2, "duo"), (1, "solo"), (8, "eight"), (8, "quiet")]:
    text = duo.replace("Keys 2 b3", f"Keys {n} b3")
    if mode == "quiet":
        text = text.replace("mul x, 0.2 ", "mul x, 0.0625 ")
    source = b / (mode + ".rack")
    source.write_text(text)
    binary = source.with_suffix(".dvr")
    subprocess.run([b / "packer/cli", "pack", source, binary], check=True)
    source.with_suffix(".inc").write_text(",".join(map(str, binary.read_bytes())) + "\n")
