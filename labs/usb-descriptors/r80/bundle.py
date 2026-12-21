"""Reproducible, flat download for a Windows or Unix terminal."""

from pathlib import Path
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED
from upload import inspect_uf2, sha

uf2 = Path("artifacts/miniMIDI-WeAct-Studio.uf2")
files = {
    uf2.name: uf2.read_bytes(),
    "upload.py": Path("r80/upload.py").read_bytes(),
    "README.md": Path("r80/README.md").read_bytes(),
}
inspect_uf2(files[uf2.name])
files["SHA256SUMS.txt"] = "".join(
    f"{sha(data).hex()}  {name}\n" for name, data in files.items()
).encode()
out = uf2.with_suffix(".zip")
with ZipFile(out, "w") as archive:
    for name, data in files.items():
        info = ZipInfo(name, (2026, 12, 20, 0, 0, 0))
        info.external_attr = (0o100755 if name.endswith(".py") else 0o100644) << 16
        archive.writestr(info, data, compress_type=ZIP_DEFLATED, compresslevel=9)
with ZipFile(out) as archive:
    assert not archive.testzip()
    assert {name: archive.read(name) for name in archive.namelist()} == files
print(out, out.stat().st_size, "bytes", sha(out.read_bytes()).hex())
