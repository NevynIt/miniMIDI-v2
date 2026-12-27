from route import *
# Post-run only. Recheck retained EP0 UID via SWD while native USB service is suspended.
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
    desc = b"".join(word(self.mem(0x50100100 + i)) for i in range(0, 36, 4))
    print("serial match", uid.encode("utf-16le") in desc)
    assert uid.encode("utf-16le") in desc
    print(
        "DHCSR",
        hex(self.mem(0xE000EDF0)),
        "watchdog",
        hex(self.mem(0x400D8000 if a else 0x40058000)),
    )
