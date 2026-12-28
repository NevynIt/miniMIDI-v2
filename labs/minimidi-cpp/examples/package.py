"""Bundle the windows pilot without build products or sibling applications."""
from pathlib import Path
import sys
from zipfile import ZipFile, ZIP_DEFLATED

root = Path(__file__).resolve().parents[1]
with ZipFile(sys.argv[1], "w", compression=ZIP_DEFLATED) as archive:
    for name in (
        "LICENSE", "include/minimidi/windows.hpp", "examples/README.md",
        "examples/D01/examples.cpp", "examples/D01/listen.cpp",
        "examples/build.sh", "examples/check.cjs",
    ):
        archive.write(root / name, name)
