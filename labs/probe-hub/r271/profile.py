"""Rebuild both RAM payloads from pinned exports. Offline by default."""

import hashlib, json, struct, subprocess, sys, tempfile
from pathlib import Path

ROOT = Path("/mnt/data/Firmware")
HERE = Path(__file__).resolve().parent


def sha(data):
    return hashlib.sha256(data).hexdigest()


def verify():
    if not __debug__:
        raise RuntimeError("Assertions required")
    for n, h in [
        ("R252", "df6cdafcac97072fe654dbb150ac858b9e3e31aaedb092a8a62c4c4360662fb8"),
        ("R234", "24103cd7a57a4162e0ccd9c5eeb0146300e24f9f81f7241902104927ab1fea1f"),
    ]:
        d = ROOT / n
        assert sha((d / "SHA256SUMS").read_bytes()) == h
        subprocess.run(["sha256sum", "--quiet", "-c", "SHA256SUMS"], cwd=d, check=True)
    sys.path.insert(0, str(ROOT / "R234"))


def payload(s):
    import linker

    cpu, base, mhz = {
        2: ("cortex-m33", 0x2007F000, 144),
        4: ("cortex-m0plus", 0x20018000, 125),
    }[s]
    name = cpu + "-context-20018000"
    ref = (ROOT / f"R234/out/{name}.json").read_bytes()
    report = json.loads((ROOT / "R252/out/report.json").read_text())
    j = report["images"][name]
    assert sha(ref) == j["image_sha256"]
    k = j["peak_case"]
    events, level, gate = report["cases"][k]
    assert len(events) == 4 and j["counts"][k] == max(j["counts"])
    image = linker.link(
        (ROOT / "R213/r213/pulse.json").read_bytes(), cpu, "context", base
    )
    old = json.loads(ref)
    assert image["bytes"] <= 1024
    for key, r in image["copy"].items():
        expected = bytearray.fromhex(old["copy"][key]["hex"])
        for fix in old["relocations"]:
            if fix["section"] == key and fix["type"] == "R_ARM_ABS32":
                struct.pack_into(
                    "<I", expected, fix["offset"], image["symbols"][fix["symbol"]]
                )
        assert expected.hex() == r["hex"]
    sym = image["symbols"]
    a = bytearray(4096)
    for r in [*image["copy"].values(), *image["bind"]]:
        i = r["address"] - base
        a[i : i + len(r["hex"]) // 2] = bytes.fromhex(r["hex"])
    a[1856:1892] = struct.pack("<QIIII", 0, 48000, 32, base + 1880, 4) + bytes.fromhex(
        "".join(events)
    )
    defs = dict(
        level=level,
        gate=gate,
        result=base + 2048,
        block=base + 1856,
        scratch=base + 1920,
        entry=sym["port234"],
        **{x: sym[x] for x in ("state", "table", "blocks213")},
    )
    with tempfile.TemporaryDirectory() as d:

        def run(*cmd):
            return subprocess.check_output(
                ["arm-none-eabi-" + cmd[0], *cmd[1:]], cwd=d, text=True
            )

        run(
            "as",
            "-mcpu=" + cpu,
            *[f"--defsym={x}={v}" for x, v in defs.items()],
            HERE / "bench.S",
            "-o",
            "b.o",
        )
        run("ld", "-Ttext", hex(base + 1024), "-e", "start", "b.o", "-o", "b")
        run("objcopy", "-O", "binary", "b", "b.bin")
        code = Path(d, "b.bin").read_bytes()
        assert len(code) <= 832
        a[1024 : 1024 + len(code)] = code
        finish = int(
            next(
                x.split()[0]
                for x in run("nm", "b").splitlines()
                if x.endswith(" finish")
            ),
            16,
        )
        asm = run("objdump", "-d", "b")
        assert asm.count("\tbeq") == 33 and asm.count("\tbl\t") == 16
    return (
        bytes(a),
        sym,
        dict(
            cpu=cpu,
            base=base,
            mhz=mhz,
            finish=finish,
            case=k,
            sha256=sha(a),
            image=image["bytes"],
            harness=len(code),
            counts=[0, 64, 64, 64, 64, 1 + j["observed"]],
            source=j["image_sha256"],
        ),
    )


if __name__ == "__main__":
    verify()
    for s in (2, 4):
        print(payload(s)[2])
