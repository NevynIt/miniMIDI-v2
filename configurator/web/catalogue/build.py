"""Bundle canonical profiles in stable order, retaining the original five first."""
from pathlib import Path
from zipfile import ZipFile, ZipInfo

web = Path(__file__).resolve().parents[1]
original = [web / (source + ".yaml") for source in
            ("examples/pico", "catalogue/pico2", "examples/oled",
             "catalogue/sd", "catalogue/dac")]
extra = sorted(set((web / "catalogue").glob("*.yaml")) - set(original))
with ZipFile(web / "standard.zip", "w") as archive:
    for path in original + extra:
        archive.writestr(ZipInfo(path.name), path.read_bytes())
