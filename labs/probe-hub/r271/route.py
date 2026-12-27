"""R9 only. Explicit live reservation required. No reset or flash commands."""

from pathlib import Path
import contextlib, sys, struct, time, subprocess
import usb.core, usb.util

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "bringup"))
from check import probe, node, Control, lock, fields, idle, SYS, attr

R = Path("/workspace/miniMIDI-v2/labs/orchestration/rounds")
SN = "50444668805F701C"
routes = {2: ("5-1", "A1257247063E2178", 6), 4: ("3-1", "50447350C057631C", 28)}


def guard():
    if (
        not __debug__
        or (R / "FIRMWARE-STOP").exists()
        or "Active R271 by probe-hub (2a695496219b)"
        not in subprocess.check_output(
            ["python3", R / "rounds.py", "status"], text=True
        )
    ):
        raise RuntimeError("No reservation")
    for s, (path, uid, _) in routes.items():
        assert attr(SYS / path, "serial") == uid


def word(n):
    return struct.pack("<I", n)


class Dap:
    def __init__(self, d, s):
        self.d, self.s = d, s

    def cmd(self, packet):
        self.d.write(1, packet, 1000)
        data = bytes(self.d.read(129, 64, 1000))
        assert data[:2] == bytes([packet[0], int(packet[0] in (2, 5))]), data.hex()
        return data[2:]

    def reg(self, req, v=None):
        data = self.cmd(bytes([5, 0, 1, req]) + (word(v) if v is not None else b""))
        assert data[0] == 1, data.hex()
        return int.from_bytes(data[1:5], "little")

    def mem(self, a):
        self.reg(5, a)
        return self.reg(15)

    def identify(self):
        for pkt in [
            b"\x02\x01",
            b"\x11" + word(1000000),
            b"\x04\x00\x40\x00\x00\x00",
            b"\x13\x00",
            bytes([18, 208])
            + b"\xff" * 7
            + b"\xbc\xe3\xff"
            + struct.pack("<4I", 0x6209F392, 0x86852D95, 0xE3DDAFE9, 0x19BC0EA2),
            bytes([18, 12, 160, 1]),
            bytes([18, 72]) + b"\xff" * 8 + b"\0",
        ]:
            self.cmd(pkt)
        a = self.s == 2
        if not a:
            v = 0x01002927
            self.cmd(
                bytes([29, 3, 8, 153, 133, 41])
                + word(v)
                + bytes([v.bit_count() % 2, 0])
            )
        dp = self.reg(2)
        print("P", self.s, "DP", hex(dp))
        assert dp == (0x4C013477 if a else 0xBC12477)
        self.reg(0, 30)
        self.reg(8, 0)
        self.reg(4, 0x50000000)
        assert any(self.reg(6) & 0xA0000000 == 0xA0000000 for _ in range(64))
        self.reg(8, 0x2DF0 if a else 0xF0)
        print("AP", hex(self.reg(15)))
        self.reg(8, 0x2D00 if a else 0)
        self.old = self.reg(3), self.reg(7)
        self.reg(1, 0x03800042 if a else 0x23000052)
        chip, cpu = self.mem(0x40000000), self.mem(0xE000ED00)
        print(hex(chip), hex(cpu))
        assert (chip, cpu) == (
            (0x20004927, 0x411FD210) if a else (0x20002927, 0x410CC601)
        )
        path, uid, _ = routes[self.s]
        dev = usb.core.find(bus=int(path[0]), address=int(attr(SYS / path, "devnum")))
        assert dev.serial_number == uid
        usb.util.dispose_resources(dev)
        desc = b"".join(word(self.mem(0x50100100 + i)) for i in range(0, 36, 4))
        print("serial match", uid.encode("utf-16le") in desc)
        assert uid.encode("utf-16le") in desc
        print(
            "DHCSR",
            hex(self.mem(0xE000EDF0)),
            "watchdog",
            hex(self.mem(0x400D8000 if a else 0x40058000)),
        )


@contextlib.contextmanager
def route(s):
    guard()
    dev = probe(SN)
    assert dev.path == "7-1"
    path, uid, clk = routes[s]
    with lock(SN), lock(SN, 2), node(dev, 0) as port:
        c = Control(dev, 2)
        c.port = port
        time.sleep(0.13)
        port.reset_input_buffer()

        def ask(cmd):
            return fields(c.ask(cmd))

        idle(ask)
        pins = ask(f"PINS {s}")
        assert [int(pins[x]) for x in ("swclk", "swdio")] == [clk, clk + 1]
        d = usb.core.find(
            bus=7,
            address=int(attr(SYS / dev.path, "devnum")),
            idVendor=0x2E8A,
            idProduct=12,
        )
        assert d.serial_number == SN
        g = ask(f"ATTACH {s} SWD {uid}")["generation"]
        try:
            ask(f"SELECT {s} {g}")
            usb.util.claim_interface(d, 0)
            p = Dap(d, s)
            try:
                p.identify()
                yield p
            finally:
                try:
                    if hasattr(p, "old"):
                        p.reg(1, p.old[0])
                        p.reg(5, p.old[1])
                finally:
                    p.cmd(b"\x03")
        finally:
            usb.util.dispose_resources(d)
            ask("DESELECT")
            ask(f"DETACH {s}")
            idle(ask)
            print("idle")


if __name__ == "__main__":
    with route(int(sys.argv[1])):
        pass

DH = 0xE000EDF0


def write(p, a, v):
    assert a in (DH, DH + 4, DH + 8, 0xE000E010, 0xE000E014, 0xE000E018, 0xE000ED30)
    p.reg(5, a)
    p.reg(13, v)


def core(p, i, v=None):
    if v is not None:
        write(p, DH + 8, v)
    write(p, DH + 4, i | (0x10000 if v is not None else 0))
    assert p.mem(DH) & 0x10000
    return p.mem(DH + 8)


@contextlib.contextmanager
def paused(p):
    assert p.mem(DH) & 0x20003 == 0 and p.mem(0xE000ED30) == 0
    assert p.mem(0x400D8000 if p.s == 2 else 0x40058000) & 0x2000000
    write(p, DH, 0xA05F0003)
    try:
        assert p.mem(DH) & 0x20000
        yield
    finally:
        write(p, DH, 0xA05F0003)
        write(p, 0xE000ED30, 3)
        write(p, DH, 0xA05F0001)
        write(p, DH, 0xA05F0000)
        assert not p.mem(DH) & 0x20003


def memory(p, a, n, data=None):
    base = 0x2007F000 if p.s == 2 else 0x20018000
    assert (
        base <= a <= a + n <= base + 4096
        and n % 4 == 0
        and (data is None or len(data) == n)
    )
    p.reg(1, p.reg(3) | 16)
    buf = b""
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
            buf += ans[4 : 4 + size]
        else:
            data = data[size:]
        n -= size
        a += size
    return buf
