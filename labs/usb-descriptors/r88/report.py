"""Measure linked binaries and verify UF2, FAT12 and USB descriptors without a device."""

from pathlib import Path
import array
import hashlib
import json
import re
import struct
import subprocess
import sys

b = Path("build/r88")
out = Path("r88/results")
out.mkdir(parents=True, exist_ok=True)
sha = lambda data: hashlib.sha256(data).hexdigest()


def extract(disk):
    assert disk[510:512] == b"\x55\xaa"
    assert len(disk) == int.from_bytes(disk[19:21], "little") * 512
    fatlen = int.from_bytes(disk[22:24], "little") * 512
    fat = disk[512 : 512 + fatlen]
    assert fat == disk[512 + fatlen : 512 + 2 * fatlen]
    root = 512 + 2 * fatlen
    e = disk[root + 32 : root + 64]
    assert e[:11] == b"START   HTM" and e[11] & 1
    cluster, n = struct.unpack_from("<HI", e, 26)
    data = bytearray()
    while cluster < 0xFF8:
        assert 2 <= cluster < 4096 and len(data) < n
        at = root + 1024 + (cluster - 2) * 512
        data += disk[at : at + 512]
        entry = int.from_bytes(fat[cluster * 3 // 2 : cluster * 3 // 2 + 2], "little")
        cluster = (entry >> 4 if cluster % 2 else entry) & 4095
    assert n <= len(data)
    return bytes(data[:n])


def unpack(uf2, pico):
    assert len(uf2) % 512 == 0
    payload = bytearray()
    for i in range(0, len(uf2), 512):
        a, b, flags, addr, n, seq, total, family = struct.unpack_from("<8I", uf2, i)
        assert a == 0xA324655 and b == 0x9E5D5157 and flags & 0x2000 and n == 256
        assert struct.unpack_from("<I", uf2, i + 508)[0] == 0xAB16F30
        if not pico and i == 0:
            assert (
                family == 0xE48BFF57 and addr == 0x10FFFF00
            )  # RP2350 compatibility block
            continue
        assert family == (0xE48BFF56 if pico else 0xE48BFF59)
        assert addr == 0x10000000 + len(payload) and addr + n <= 0x101F0000
        payload += uf2[i + 32 : i + 32 + n]
    return payload


def tree(name):
    mini = name == "solo"
    p = json.loads(
        (b / "solo.json" if mini else Path("build/studio/profile.json")).read_text()
    )
    d = p["config"]
    assert d[2] + 256 * d[3] == len(d)
    ids = set()
    eps = {}
    desc = []
    while d:
        assert len(d) >= d[0] >= 2
        x, d = d[: d[0]], d[d[0] :]
        desc.append(x)
        if x[1] == 4:
            ids.add(x[2])
            itf = x[2]
            assert x[8] < len(p["strings"])
        if x[1] == 5:
            assert x[2] not in eps
            eps[x[2]] = (x[3], x[4] + 256 * x[5], itf)
    assert ids == set(range(7 if mini else 8))
    assert len(eps) == (7 if mini else 10)
    if mini:
        assert p["device"][10:12] == [136, 64]
        assert set(eps) == {129, 131, 4, 132, 5, 6, 134} and eps[129] == (13, 96, 1)
        assert desc[3][6] == 46 and desc[4][4:6] == [5, 5]
        assert desc[5][8] == 1 and desc[9][10] == 1 and desc[10][-2:] == [2, 16]
        assert sum(d[0] for d in desc[1:13]) == 118
        assert [5, 36, 6, 2, 3] in desc and [5, 36, 1, 0, 3] in desc
        ms = desc.index([9, 4, 5, 0, 1, 1, 3, 0, 8]) + 1
        assert sum(d[0] for d in desc[ms:-3]) == desc[ms][5] == 36
        assert desc[ms + 1 : ms + 3] == [
            [6, 36, 2, 1, 1, 9],
            [9, 36, 3, 2, 2, 1, 1, 1, 9],
        ]
        assert desc[-4] == [5, 37, 1, 1, 1]

    def tx(n, over):
        return 1000 + over + 8354 * (31 + 10 * (56 * n // 6)) // 1000

    periodic = sum(
        tx(n, 9107 if attr == 3 else 7268 if addr > 127 else 6265)
        for addr, (attr, n, _) in eps.items()
        if attr != 2
    )
    dpram = 384 + sum(
        ((n + 63) // 64) * 64 * (2 if attr == 2 else 1) for attr, n, _ in eps.values()
    )
    if not mini:
        assert (periodic, dpram) == (p["periodic_ns"], p["dpram"])
    return p, dict(
        configBytes=len(p["config"]),
        interfaces=len(ids),
        directions=len(eps),
        endpoints={f"{k:02x}": v for k, v in eps.items()},
        dpram=dpram,
        periodicNs=periodic,
    )


def measure(board, mode):
    pico = board == "pico"
    path = b / f"{mode}-{board}"
    file = path / "mm_usb.elf"
    data = file.with_suffix(".bin").read_bytes()
    uf = file.with_suffix(".uf2").read_bytes()
    raw = unpack(uf, pico)
    assert raw[: len(data)] == data and len(raw) - len(data) < 256
    names = subprocess.check_output(["arm-none-eabi-nm", file], text=True)
    symbols = {
        name: int(addr, 16)
        for addr, name in re.findall(r"^(\w+) \w (__\w+)$", names, re.M)
    }
    ram = symbols["__end__"] - 0x20000000
    reserved = symbols["__StackOneTop"] - symbols["__HeapLimit"]
    heap = symbols["__HeapLimit"] - symbols["__end__"]
    unmapped = (264 if pico else 520) * 1024 - (ram + reserved + heap)
    assert unmapped == 4096 and reserved == 12288
    assert "tud_audio_tx_done_pre_load_cb" in names and "lua_pcallk" in names
    if mode != "stock":
        assert (
            "watchdog_enable" in names and b"!R80 BOOTSEL" in data and b"REBOOT" in data
        )
    if mode in ("solo", "both"):
        readable = subprocess.check_output(["arm-none-eabi-nm", "-C", file], text=True)
        for label in ("r88::Player::render(", "starter::wave<"):
            hits = [row for row in readable.splitlines() if label in row]
            assert len(hits) == 1 and hits[0].startswith("200"), hits
        assert b"miniMIDI Solo" in data and solo_disk.rstrip(bytes(1)) in data
        assert bytes(solo["config"]) in data and bytes(solo["device"]) in data
    if mode != "solo":
        assert bytes(full["config"]) in data and bytes(full["device"]) in data
    disk = (path / "mm_usb_drive/drive_image.img").read_bytes()
    assert disk.rstrip(bytes(1)) in data
    start = extract(disk)
    if mode == "solo":
        assert disk == solo_disk and start == Path("r88/START.HTM").read_bytes()
    elif mode == "both":
        assert (
            b"profile solo" in start and start == (b / "studio/START.HTM").read_bytes()
        )
    else:
        assert start == Path("build/studio/START.HTM").read_bytes()
    (b / f"{mode}-start.htm").write_bytes(start)
    return dict(
        flash=len(data),
        linkedRam=ram,
        stacks=reserved,
        ramWithStacks=ram + reserved,
        heapSpan=heap,
        unmapped=unmapped,
        beforeProjects=0x1F0000 - len(data),
        uf2Bytes=len(uf),
        sha256=sha(uf),
        startBytes=len(start),
        driveInFlash=len(disk.rstrip(bytes(1))),
    )


solo_disk = (b / "solo_drive.img").read_bytes()
solo, one = tree("solo")
full, two = tree("studio")
pcm = (b / "test.s16").read_bytes()
samples = array.array("h", pcm)
if sys.byteorder != "little":
    samples.byteswap()
assert (
    len(samples) == 48000
    and not any(samples[: 32 * 48])
    and not any(samples[960 * 48 :])
)
assert max(samples) < 32767 and min(samples) > -32768
for a, z in [(40, 150), (260, 350), (660, 735)]:
    assert any(samples[a * 48 : z * 48])
report = dict(
    studio=two,
    solo=one,
    mono=dict(
        frames=len(samples),
        peak=max(map(abs, samples)),
        nonzero=sum(x != 0 for x in samples),
        sha256=sha(pcm),
    ),
)
for board in ("pico", "pico2"):
    rows = {m: measure(board, m) for m in ["stock", "guard", "solo", "both"]}

    def diff(a, z):
        return {k: rows[a][k] - rows[z][k] for k in ["flash", "linkedRam"]}

    report[board] = {
        **rows,
        "recovery": diff("guard", "stock"),
        "selection": diff("both", "guard"),
        "total": diff("both", "stock"),
        "saving": diff("guard", "solo"),
    }
    for mode, row in rows.items():
        print(
            board,
            mode,
            row["flash"],
            row["linkedRam"],
            row["heapSpan"],
            row["startBytes"],
        )
print("USB", one["dpram"], one["periodicNs"], report["mono"])
(out / "sizes.json").write_text(json.dumps(report, indent=2) + "\n")
