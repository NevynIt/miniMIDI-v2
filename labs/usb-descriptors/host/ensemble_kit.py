"""Bundle just the code and inputs needed to build Ensemble on a clean machine."""

from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile

root = Path(__file__).resolve().parents[1]
files = [
    "Makefile",
    "ENSEMBLE.md",
    "artifacts/apc.html",
    "artifacts/APC-keys.pdf",
    "artifacts/duet.json",
    "artifacts/first-light.mp3",
    "artifacts/First-Light.html",
    "artifacts/ensemble-results.json",
    "artifacts/NOTICES.txt",
    "host/ensemble.py",
    "host/showcase.py",
    "tests/check_showcase.py",
    "host/ensemble_kit.py",
    "host/ensemble_tour.py",
    "host/console.py",
    "host/run.py",
    "host/export.py",
    "host/check_fx.py",
    "tests/ensemble.cpp",
    "tests/check_ensemble.py",
    "tests/midi_ensemble.py",
    "tests/read_ensemble.py",
]
with ZipFile(root / "build/Ensemble-source.zip", "w", ZIP_DEFLATED) as kit:
    kit.write(root.parent.parent / "LICENSE", "Ensemble/LICENSE")
    for folder in ("engine/duet", "firmware", "pico-drive", "src", "ensemble"):
        for p in (root / folder).rglob("*"):
            if p.is_file() and not p.is_symlink() and "__pycache__" not in p.parts:
                files.append(str(p.relative_to(root)))
    for path in sorted(set(files)):
        kit.write(root / path, "Ensemble/labs/usb-descriptors/" + path)
    kit.writestr(
        "Ensemble/README.txt",
        "Open labs/usb-descriptors/ENSEMBLE.md. Run make ensemble and make test-ensemble from that directory.\n",
    )
