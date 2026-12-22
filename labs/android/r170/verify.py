"""Check both packages, exported resources and the exact Android render."""
from pathlib import Path
import hashlib, zipfile

def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

with zipfile.ZipFile("out/Crossing-arm64-v8a.apk") as arm, zipfile.ZipFile("out/Crossing-x86_64.apk") as emu:
    for apk, abi in ((arm, "arm64-v8a"), (emu, "x86_64")):
        name = f"lib/{abi}/libcrossing.so"
        assert apk.read(name) == Path("out",name).read_bytes()
        assert apk.read("assets/Crossing.mmp") == Path("deps/reference/Crossing.mmp").read_bytes()
        assert apk.read("assets/index.html") == Path("assets/index.html").read_bytes()
        assert all(not n.endswith((".p12",".jks",".key")) for n in apk.namelist())
        f = Path(apk.filename)
        print(f.name, f.stat().st_size, sha(f))
    for name in set(arm.namelist()) | set(emu.namelist()):
        if not name.startswith(("META-INF/","lib/")):
            assert arm.read(name)==emu.read(name), name
    print("Byte-identical DEX, resources, manifest, complete UI, factory project and notices across ABIs")
for row in Path("deps/results/baseline.sha256").read_text().splitlines():
    expected, name = row.split()
    if name.startswith("build/"):
        for target in ("android","host"):
            actual = Path("out",target,Path(name).name)
            assert sha(actual)==expected, str(actual)
            print(target,actual.name,actual.stat().st_size,expected)
