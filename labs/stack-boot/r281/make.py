import json, zlib, sys, struct, subprocess
from pathlib import Path

D = Path("/mnt/data/Firmware")
sys.path.insert(0, str(D / "R236"))
from encode import encode

B = 0x20018000


def build():
    for line in Path("pins").read_text().splitlines():
        h, f = line.split()
        import hashlib

        assert hashlib.sha256((D / f).read_bytes()).hexdigest() == h
        subprocess.run(
            ["sha256sum", "--quiet", "-c", "SHA256SUMS"], cwd=(D / f).parent, check=True
        )
    im = json.loads((D / "R234/out/cortex-m0plus-context-20018000.json").read_text())
    assert im["base"] == B and im["bytes"] == 792 and im["cpu"] == "cortex-m0plus"
    s = im["symbols"]
    a = bytearray(encode(im)[-1024:][:792])
    struct.pack_into("<I", a, s["table"] - B, s["A"])
    assert s["step213"] == B + 356 and struct.unpack_from("<I", a, 356) == (1,)
    data = [bytes(a)]
    struct.pack_into("<I", a, 356, 3)
    data.append(bytes(a))
    constants = dict(
        INIT=s["init213"],
        PORT=s["port234"],
        TABLE=s["table"],
        STATE=s["state"],
        CRC0=zlib.crc32(data[0]),
        CRC1=zlib.crc32(data[1]),
    )
    assert all(
        B < i < B + 392 and i & 1 for i in [constants["INIT"], constants["PORT"]]
    )
    d = Path("build")
    d.mkdir(exist_ok=True)
    (d / "catalog.h").write_text(
        "".join(f"#define {k} {v}u\n" for k, v in constants.items())
    )
    for i, x in enumerate(data):
        (d / f"pulse{i}.bin").write_bytes(x)

    def run(cmd):
        return subprocess.check_output(("arm-none-eabi-" + cmd).split(), text=True)

    run(
        "gcc -mcpu=cortex-m0plus -mthumb -Wall -Werror -Os -ffreestanding -nostdlib -Ibuild -Wl,-Ttext=0x20018400,-e,start worker.c -lc -o build/worker.elf"
    )
    run("objcopy -O binary build/worker.elf build/worker.bin")
    sy = {
        v[2]: int(v[0], 16)
        for l in run("nm build/worker.elf").splitlines()
        if len(v := l.split()) == 3
    }
    code = (d / "worker.bin").read_bytes()
    assert (
        len(code) % 4 == 0
        and len(code) <= 2048
        and all(B + 1024 <= sy[k] < B + 1024 + len(code) for k in ["start", "finish"])
    )
    return data, code, sy


if __name__ == "__main__":
    print(len(build()[1]))
