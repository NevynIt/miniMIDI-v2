"""One assigned R276 trial only. No flash, system reset or probe update."""

from bench import r, guard, preflight, F, Path, subprocess, hashlib, time, json
from peer import peer
import client, struct, threading, os

B = 0x20020000
N = 0xC000
P = 0x2007F000
out = Path(os.environ.get("OUT", Path(__file__).resolve().parents[1] / "build/r276"))


def mem(p, a, n, data=None):
    # R271 TransferBlock, restricted to a temporary window inside R110 player BSS.
    assert p.s == 2 and B <= a <= a + n <= B + N and not ((a | n) & 3)
    assert data is None or len(data) == n
    p.reg(1, p.reg(3) | 16)
    buf = bytearray()
    while n:
        size = min(56, n, 1024 - a % 1024)
        p.reg(5, a)
        p.d.write(
            1,
            bytes([6, 0, size // 4, 0, 15 if data is None else 13])
            + (data or b"")[:size],
            1000,
        )
        ans = bytes(p.d.read(129, 64, 1000))
        assert ans[:4] == bytes([6, size // 4, 0, 1]), ans[:4]
        if data is None:
            buf.extend(ans[4 : 4 + size])
        else:
            data = data[size:]
        n -= size
        a += size
    return bytes(buf)


def context(p):
    regs = {i: r.core(p, i) for i in [*range(17), 20, 28]}
    assert regs[16] & 511 == 0 and regs[20] & 0x03FFFFFE == 0, regs
    return regs


def ppb(p, a, v):
    assert a in (0xE000ED08, 0xE000E100, 0xE000E180, 0xE000E280)
    p.reg(5, a)
    p.reg(13, v)


def run(p):
    guard()
    preflight(p)
    raw = (out / "ram.bin").read_bytes()
    pulse = (out / "pulse.bin").read_bytes()
    ref = json.loads((F / "R271/profile.json").read_text())["targets"]["cortex-m33"]
    assert hashlib.sha256(pulse).hexdigest() == ref["sha256"]
    sy = {
        row[2]: int(row[0], 16)
        for line in subprocess.check_output(
            ["arm-none-eabi-nm", out / "ram.elf"], text=True
        ).splitlines()
        if len(row := line.split()) == 3
    }
    assert len(raw) < 0x9000 and all(
        B + 256 <= sy[s] < B + 256 + len(raw)
        for s in ("irq", "finish", "park", "start")
    )
    assert B + 256 + len(raw) <= sy["rows"] <= B + 0xA000 - 128 * 76
    digest = hashlib.sha256(raw).hexdigest()
    assert digest == Path(__file__).with_name("approved.sha256").read_text().strip()
    image = (
        struct.pack(
            "<64I",
            B + N,
            *[sy["irq"] + 1 if i == 30 else sy["finish"] + 1 for i in range(1, 64)],
        )
        + raw
    )
    image = image.ljust(N, b"\0")
    print("approved", digest, len(raw), flush=True)
    results = []
    stop = threading.Event()
    with r.paused(p):
        regs = context(p)
        assert not p.mem(0xE000ED04) & 0x94000000
        assert p.mem(0x400D8000) & 0x47000000 == 0x47000000
        reload = p.mem(0xE000E014)
        with peer(p):
            other = r.paused(p)
            other.__enter__()
        changed = False
        running = False
        try:
            with peer(p):
                peerregs = context(p)
            assert all(not p.mem(0x5000000C + 64 * i) & 0x4000000 for i in range(16))
            original = mem(p, B, N)
            scratch = r.memory(p, P, 4096)
            changed = True
            mem(p, B, N, image)
            r.memory(p, P, 4096, pulse)
            assert mem(p, B, N) == image and r.memory(p, P, 4096) == pulse
            guard()
            r.core(p, 20, 1)
            r.core(p, 28, B + 0xA000)
            r.core(p, 13, B + N)
            r.core(p, 16, 0x1000000)
            r.core(p, 15, sy["start"])
            assert (
                r.core(p, 15) == sy["start"]
                and r.core(p, 13) == B + N
                and r.core(p, 20) == 1
            )
            r.write(p, 0xE000E014, 0xFFFFFF)
            r.write(p, 0xE000E018, 0)
            r.write(p, 0xE000E010, 5)
            t = time.monotonic()
            running = True
            r.write(p, r.DH, 0xA05F0001)
            worker = threading.Thread(
                target=client.session, args=(t, stop, results), daemon=True
            )
            worker.start()
            while not p.mem(r.DH) & 0x20000:
                if time.monotonic() - t > 23 or (r.R / "FIRMWARE-STOP").exists():
                    raise RuntimeError("cutoff")
                time.sleep(0.03)
            print("halt", time.monotonic() - t, hex(r.core(p, 15)), flush=True)
            assert r.core(p, 15) == sy["finish"]
            rows = mem(p, sy["rows"], 100 * 76)
            (out / "rows.bin").write_bytes(rows)
            worker.join(1)
            (out / "host.json").write_text(json.dumps(results))
        finally:
            stop.set()
            r.write(p, r.DH, 0xA05F0003)
            try:
                if running:
                    if p.mem(0x5011004C) != 0x20000000 or p.mem(0x50110090) != 0x1D010:
                        r.core(p, 20, 1)
                        r.core(p, 13, B + N)
                        r.core(p, 16, 0x1000000)
                        r.core(p, 15, sy["park"])
                        r.write(p, r.DH, 0xA05F0001)
                        time.sleep(0.025)
                        r.write(p, r.DH, 0xA05F0003)
                    ppb(p, 0xE000E180, 0x4000)
                    ppb(p, 0xE000ED08, 0x20000000)
                    ppb(p, 0xE000E280, 0x4000)
                    ppb(p, 0xE000E100, 0x400C)
                if changed:
                    r.write(p, 0xE000E010, 0)
                    r.write(p, 0xE000E014, reload)
                    r.write(p, 0xE000E018, 0)
                    mem(p, B, N, original)
                    r.memory(p, P, 4096, scratch)
                    assert mem(p, B, N) == original and r.memory(p, P, 4096) == scratch
                    if running:
                        # Reconnect only the verified original USB device pull-up, then BKPT.
                        r.memory(p, P, 4, bytes.fromhex("016000be"))
                        r.core(p, 20, 1)
                        r.core(p, 0, 0x5011004C)
                        r.core(p, 1, 0x20010000)
                        r.core(p, 16, 0x1000000)
                        r.core(p, 15, P)
                        r.write(p, r.DH, 0xA05F0001)
                        for _ in range(50):
                            if p.mem(r.DH) & 0x20000:
                                break
                        r.write(p, r.DH, 0xA05F0003)
                        r.memory(p, P, 4, scratch[:4])
                    for k, v in regs.items():
                        r.core(p, k, v)
                    assert all(r.core(p, k) == v for k, v in regs.items())
                    assert r.memory(p, P, 4) == scratch[:4]
                    print("restored context and both SRAM windows", flush=True)
            finally:
                with peer(p):
                    other.__exit__(None, None, None)
    print("resumed", flush=True)


if __name__ == "__main__":
    guard()
    with r.route(2) as p:
        run(p)
