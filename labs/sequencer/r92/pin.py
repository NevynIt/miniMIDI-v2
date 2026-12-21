"""Read the completed R06 MIDI router by object ID. No checkout or network."""
from pathlib import Path
import subprocess

pin = "abd3ff60a6b21580c3ae4ae60e6d6bc8fa299aa4"
root = Path("build/r92")
for path in ("include/patchbay/engine.hpp", "src/engine.cpp"):
    data = subprocess.check_output(["git", "show", f"{pin}:labs/patchbay/{path}"])
    target = root / path
    target.parent.mkdir(exist_ok=True, parents=True)
    if not target.exists() or target.read_bytes() != data:
        target.write_bytes(data)
print("R06 Patchbay", pin)
