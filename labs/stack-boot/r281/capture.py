"""One R281 session only. R271 supplies verified route, pause and 4 KiB range guard."""

from routes import r, guard, consoles
from make import *
from time import monotonic_ns as now, sleep
from contextlib import contextmanager


class Bridge(r.Control):
    def ask(self, line):
        ans = super().ask(line)
        if line.startswith("ATTACH 4 "):
            self.g = r.fields(ans)["generation"]
            Bridge.current = self
        return ans


r.Control = Bridge


@contextmanager
def bridge(p):
    assert [
        p.mem(i)
        for i in [
            0x40014004,
            0x4001400C,
            0x40034024,
            0x40034028,
            0x4003402C,
            0x40034030,
        ]
    ] == [2, 2, 67, 52, 112, 769]
    c = Bridge.current
    pins = r.fields(c.ask("PINS 4"))
    assert (pins["tx"], pins["rx"]) == ("26", "27")
    with r.node(r.probe(r.SN), 4) as f:
        sleep(0.1)
        try:
            print(c.ask("UART 4 ON " + c.g))
            sleep(0.05)
            f.reset_input_buffer()
            f.write(b"\nping r281\n")
            ans = f.read(128)
            print(ans)
            assert ans.strip().endswith(b"pong r281 50447350C057631C uart")
            yield f
            print(c.ask("DIAG 4"))
        finally:
            print(c.ask("UART 4 OFF"))


def collect(p, uart, images, code, sy, cases):
    assert p.s == 4
    t = now()
    with r.paused(p):
        halt = now() - t
        ctx = {i: r.core(p, i) for i in [*range(17), 20]}
        assert ctx[16] & 511 == 0 and ctx[20] & 0x3000000 == 0
        orig = r.memory(p, B, 4096)
        assert len(orig) == 4096
        rows = []
        try:
            for n, (variant, fault) in enumerate(cases, 1):
                payload = images[variant]
                if fault == "corrupt":
                    payload = bytes([payload[0] ^ 1]) + payload[1:]
                if fault == "short":
                    payload = payload[:64]
                chunks = []
                if n == 1:
                    chunks = [(B + 1024, code), (B + 3072, bytes(36))]
                if not uart:
                    chunks.append((B, payload))
                start = now()
                for addr, x in chunks:
                    r.memory(p, addr, len(x), x)
                copied = now()
                for addr, x in chunks:
                    assert r.memory(p, addr, len(x)) == x
                verified = now()
                r.write(p, r.DH, 0xA05F000B)
                for i, v in [
                    (0, int(bool(uart))),
                    (1, variant),
                    (2, n),
                    (13, B + 4096),
                    (16, 0x1000000),
                    (15, sy["start"]),
                ]:
                    r.core(p, i, v)
                    assert r.core(p, i) == v
                run = now()
                r.write(p, r.DH, 0xA05F0009)
                if uart:
                    assert uart.write(payload) == len(payload)
                while not p.mem(r.DH) & 0x20000:
                    assert now() - run < 400000000
                previous = ready if n > 1 else start
                ready = now()
                assert r.core(p, 15) == sy["finish"]
                out = r.memory(p, B, 4096)
                assert out[3584:3840] == orig[3584:3840]
                mark = struct.unpack_from("<I", out, 3104)[0]
                assert mark == (0 if fault else n), mark
                pcm = list(struct.unpack_from("<32i", out, 532)) if mark else []
                assert not mark or pcm == expected[variant]
                row = dict(
                    gap=ready - previous,
                    epoch=n,
                    variant=variant,
                    fault=fault,
                    halt=halt if n == 1 else 0,
                    save=start - t - halt if n == 1 else 0,
                    copy=copied - start,
                    verify=verified - copied,
                    setup=run - verified,
                    execute=ready - run,
                    elapsed=ready - start,
                    swd=sum(len(x) for _, x in chunks),
                    uart=len(payload) if uart else 0,
                    pcm=pcm,
                )
                print(n, fault, row["elapsed"], mark)
                rows.append(row)
        finally:
            r.write(p, r.DH, 0xA05F000B)
            assert p.mem(r.DH) & 0x20000
            r.memory(p, B, 4096, orig)
            for i, v in ctx.items():
                if i != 20:
                    r.core(p, i, v)
            assert r.memory(p, B, 4096) == orig and all(
                r.core(p, i) == v for i, v in ctx.items()
            )
            print("scratch and context verified")
    return rows


if __name__ == "__main__":
    guard()
    args = build()
    expected = json.loads(Path("build/expected.json").read_text())
    mode = sys.argv[1]
    assert mode in ("swd", "uart", "fault", "ping")
    consoles()
    with r.route(4) as p:
        cases = [(0, ""), (1, "")]
        if mode == "swd":
            rows = collect(p, None, *args, cases)
        else:
            with bridge(p) as f:
                if mode == "ping":
                    sys.exit()
                if mode == "fault":
                    cases = [(0, "corrupt"), (0, ""), (1, "short"), (1, "")]
                rows = collect(p, f, *args, cases)
    with open(sys.argv[2], "x") as out:
        json.dump(rows, out)
    consoles()
