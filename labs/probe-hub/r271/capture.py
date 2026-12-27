"""One bounded R271 run. Invoke only with the live reservation."""

from route import *
from replay import outputs, emulate, payload, verify
import json


def collect(p, s, image, sym, m):
    b = m["base"]
    pll, clk = (0x40050000, 0x40010000) if s == 2 else (0x40028000, 0x40008000)
    regs = [p.mem(i) for i in [pll, pll + 8, pll + 12, clk + 60, clk + 64, clk + 68]]
    assert (
        regs == [0x80000001, 120, 0x52000, 1, 65536, 2]
        if s == 2
        else regs == [0x80000001, 125, 0x62000, 1, 256, 2]
    )
    tick = 0xE000E010
    with paused(p):
        assert p.mem(tick) & 7 == 0 and p.mem(tick + 8) in (0, 0xFFFFFF)
        reload = p.mem(tick + 4)
        if s == 2:
            assert p.mem(0x2007BCD0) == b
        ctx = {i: core(p, i) for i in [*range(17), 20] + ([28] if s == 2 else [])}
        assert ctx[16] & 511 == 0 and ctx[20] & 0x3000000 == 0
        orig = memory(p, b, 4096)
        assert len(orig) == 4096
        try:
            memory(p, b, 4096, image)
            assert memory(p, b, 4096) == image
            write(p, DH, 0xA05F000B)
            if s == 2:
                core(p, 28, b + 3840)
            core(p, 13, b + 4096)
            core(p, 16, 0x1000000)
            core(p, 15, b + 1024)
            assert core(p, 13) == b + 4096 and core(p, 15) == b + 1024
            write(p, tick + 4, 0xFFFFFF)
            write(p, tick + 8, 0)
            write(p, tick, 5)
            assert p.mem(tick) & 7 == 5
            t = time.monotonic_ns()
            write(p, DH, 0xA05F0009)
            while not p.mem(DH) & 0x20000:
                assert time.monotonic_ns() - t < 50000000
            elapsed = time.monotonic_ns() - t
            assert core(p, 15) == m["finish"], hex(core(p, 15))
            assert core(p, 13) == b + 4096
            out = memory(p, b, 4096)
        finally:
            write(p, DH, 0xA05F000B)
            assert p.mem(DH) & 0x20000
            write(p, tick, 0)
            write(p, tick + 4, reload)
            write(p, tick + 8, 0)
            memory(p, b, 4096, orig)
            for i, v in ctx.items():
                if i != 20:
                    core(p, i, v)
            assert memory(p, b, 4096) == orig
            assert all(core(p, i) == v for i, v in ctx.items())
        print("scratch and registers checked")
    outputs(out, b, sym, s)
    rows = list(struct.iter_unpack("<6I", out[2048:3584]))
    assert len(rows) == 64 and all(0 < min(row) <= max(row) < 10000 for row in rows)
    return dict(**m, clockRegisters=regs, elapsedNs=elapsed, rows=rows)


if __name__ == "__main__":
    verify()
    s = int(sys.argv[1])
    emulate(s)
    args = payload(s)
    with route(s) as p:
        result = collect(p, s, *args)
    print(result["elapsedNs"], [(min(x), max(x)) for x in zip(*result["rows"])])
    Path(f"p{s}.json").write_text(json.dumps(result, indent=1) + "\n")
