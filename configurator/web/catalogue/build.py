"""Rebuild the distributed archive directly from the five YAML sources."""
from pathlib import Path
from zipfile import ZipFile, ZipInfo

web = Path(__file__).resolve().parents[1]
with ZipFile(web / "standard.zip", "w") as archive:
    for source in ("examples/pico", "catalogue/pico2", "examples/oled",
                   "catalogue/sd", "catalogue/dac"):
        path = web / (source + ".yaml")
        archive.writestr(ZipInfo(path.name), path.read_bytes())
