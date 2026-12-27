"""Offline execution of the idle linked pilot. Counter is an explicit test double."""

from pathlib import Path
import struct, hashlib, subprocess, csv, json
import unicorn as u
from unicorn import arm_const as a

F = Path("/mnt/data/Firmware")
B = 0x2007F000
sy = {
    r[2]: int(r[0], 16)
    for line in subprocess.check_output(
        ["arm-none-eabi-nm", "build/load.elf"], text=True
    ).splitlines()
    if len(r := line.split()) == 3
}


def run(pilot=False):
    m = u.Uc(u.UC_ARCH_ARM, u.UC_MODE_THUMB | u.UC_MODE_MCLASS)
    m.ctl_set_cpu_model(a.UC_CPU_ARM_CORTEX_M33)
    for p in (B, 0xE000E000, 0x50000000):
        m.mem_map(p, 4096)
    blob = bytearray(
        Path("pilot/template.bin" if pilot else "build/payload.bin").read_bytes()
    )
    struct.pack_into("<IIII", blob, 3328, B + 3424, 0, B + 3476, 0)
    m.mem_write(B, bytes(blob))
    m.reg_write(a.UC_ARM_REG_SP, B + 4096)
    ticks = 0

    def read(c, kind, addr, size, value, data):
        nonlocal ticks
        ticks += 120
        c.mem_write(addr, struct.pack("<I", 0xFFFFFF - ticks))

    overlap = []
    pcm = []

    def store(c, kind, addr, size, value, data):
        if B + 776 <= addr < B + 1856:
            overlap.append([hex(addr), hex(value)])
        if B + 648 <= addr < B + 776:
            pcm.append(struct.unpack("<i", struct.pack("<I", value & 0xFFFFFFFF))[0])

    m.hook_add(u.UC_HOOK_MEM_WRITE, store)
    m.hook_add(u.UC_HOOK_MEM_READ, read, begin=0xE000E018, end=0xE000E018)
    try:
        m.emu_start(sy["start"] | 1, sy["finish"], count=1000000)
    except u.UcError as ex:
        assert pilot and ex.errno == u.UC_ERR_WRITE_UNMAPPED
        pc = m.reg_read(a.UC_ARM_REG_PC)
        assert pc == B + 372 and [x[0] for x in overlap] == [
            hex(B + i) for i in [776, 780, 784]
        ]
        return dict(
            pc=hex(pc), overwrites=overlap, sha256=hashlib.sha256(blob).hexdigest()
        )
    assert (
        not pilot
        and not overlap
        and len(pcm) == 1024
        and m.reg_read(a.UC_ARM_REG_PC) == sy["finish"]
    )
    rows = list(struct.iter_unpack("<8I", m.mem_read(B + 2048, 1024)))
    return rows, pcm, hashlib.sha256(blob).hexdigest()


def admit(voices, events, cycles, bound):
    if voices != 1 or events > 4:
        return "outside profile"
    if cycles > 57600:
        return "PB overrun"
    if bound is None:
        return "no justified bound"
    return "unqualified"


def report():
    q = json.loads((F / "R276/profile.json").read_text())
    assert (
        not q["strict"]
        and not q["iso"]
        and (q["mhz"], q["frames"], q["rate"]) == (144, 32, 48000)
    )
    for k, f in [
        ("binary", "bin/ram.bin"),
        ("trace", "results/rows.bin"),
        ("host", "results/host.json"),
    ]:
        assert q[k] == hashlib.sha256((F / "R276" / f).read_bytes()).hexdigest()
    g = json.loads((F / "R275/profile.json").read_text())
    assert g["case"] == 20 and not g["strict"] and len(g["rows"]) == 64
    pilot = run(True)
    rows, pcm, digest = run()
    prior = list(csv.reader((F / "R282/build/native.csv").read_text().splitlines()))
    trace = []
    for i, row in enumerate(rows):
        y = pcm[i * 32 : (i + 1) * 32]
        if i < 4:
            assert y == list(map(int, prior[i][13:76:2])), (i, y[:3])
        else:
            n = [(i * 32 + j) % 160 for j in range(32)]
            assert y == [
                (min(t, 160 - t) - 40) * 40 + 1500 * (j >= 16) for j, t in enumerate(n)
            ]
        h = 2166136261
        for x in y:
            h = ((h ^ x) * 16777619) & 0xFFFFFFFF
        assert row[5] == h and row[7] == (i == 16) == (row[1] > 57600)
        assert row[6] == (0 if i == 16 else max(map(abs, y))) and bool(row[2]) == (
            i != 16
        )
        trace.append(
            dict(
                block=i,
                pcm=y,
                hash=h,
                deferred=bool(row[7]),
                events=[1, 0, 1, 0][i] if i < 4 else 4,
            )
        )
    refuse = [
        admit(*x)
        for x in [
            (2, 4, 0, None),
            (1, 5, 0, None),
            (1, 4, 57601, None),
            (1, 4, 57600, None),
        ]
    ]
    assert refuse == [
        "outside profile",
        "outside profile",
        "PB overrun",
        "no justified bound",
    ]
    return dict(
        schema="miniMIDI.g03-hold/1",
        strict=False,
        physicalCycles=None,
        source="Unicorn M33 with simulated timer",
        pilot=pilot,
        sha256=digest,
        trace=trace,
        refusals=refuse,
    )


if __name__ == "__main__":
    data = report()
    Path("build/report.json").write_text(json.dumps(data, indent=2) + "\n")
    print(data["pilot"])
    print(
        "Corrected idle simulation",
        data["sha256"],
        "32 blocks, 1024 verified words, RR skipped at 16, recovered at 17. Physical unqualified.",
    )
