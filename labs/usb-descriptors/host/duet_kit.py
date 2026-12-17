"""Bundle the standalone Duet and USB host builds."""

from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile

root = Path(__file__).resolve().parents[1]
files = [
    "Makefile",
    "DUET.md",
    "USB-HOST.md",
    "artifacts/apc.html",
    "tests/check_apc.py",
    "tests/check_apc_live.py",
    "artifacts/APC-keys.png",
    "artifacts/APC-keys.pdf",
    "artifacts/host-startup.wav",
    "artifacts/miniMIDI-host-pico.uf2",
    "artifacts/miniMIDI-host-pico2.uf2",
    "engine/duet/LICENSE",
    "host/console.py",
    "host/run.py",
    "host/duet.py",
    "host/check_fx.py",
    "artifacts/duet-fx.wav",
    "host/export.py",
    "host/duet_kit.py",
    "tests/check_duet.py",
    "artifacts/duet.json",
    "artifacts/duet.wav",
    "artifacts/duet-results.json",
    "artifacts/miniMIDI-duet.uf2",
    "artifacts/NOTICES.txt",
]
with ZipFile(root / "artifacts/miniMIDI-duet.zip", "w", ZIP_DEFLATED) as kit:
    for folder in ("engine/duet", "firmware", "pico-drive", "src", "usb-host"):
        for p in sorted((root / folder).rglob("*")):
            if p.is_file() and not p.is_symlink() and "__pycache__" not in p.parts:
                files.append(str(p.relative_to(root)))
    for path in sorted(set(files)):
        kit.write(root / path, "Duet/" + path)
