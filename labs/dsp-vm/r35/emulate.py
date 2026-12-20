"""A Cortex-M33 CPU model. No real device, mapped media or wall-time claims."""

import os

from pack import BASE, OUT, digest, read_elf
from unicorn import UC_ARCH_ARM, UC_MODE_MCLASS, UC_MODE_THUMB, UC_PROT_READ, Uc
from unicorn import arm_const as arm

OK, BUSY, MISSING, FULL, FRAGMENTED, BAD_IMAGE, BAD_REQUEST = range(7)
ARENA = 0x20000000
STOP = 0x2007C000
CARD = (OUT / "pages.sd").read_bytes()
SEC, SYM = read_elf()


class Board:
    symbols = SYM
    stack = 0x20081F00

    def __init__(self, kit=False, image=CARD, expected=OK):
        self.cpu = c = Uc(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS)
        c.ctl_set_cpu_model(arm.UC_CPU_ARM_CORTEX_M33)
        c.mem_map(ARENA, 0x82000)
        c.mem_map(BASE, 0x20000, UC_PROT_READ)
        c.mem_write(BASE, image)
        c.mem_write(*SEC["host"])
        self.call("start", digest(CARD[65536:]), int(kit), expect=expected)

    def call(self, op, *args, expect=OK):
        if os.path.lexists("/tmp/minimidi-watch-20261219/STOP"):
            raise SystemExit("STOP")
        c = self.cpu
        c.reg_write(arm.UC_ARM_REG_SP, self.stack)
        c.reg_write(arm.UC_ARM_REG_LR, STOP | 1)
        for i in range(4):
            c.reg_write(arm.UC_ARM_REG_R0 + i, args[i] if i < len(args) else 0)
        try:
            c.emu_start(self.symbols[op + "35"] | 1, STOP, timeout=5000000)
            assert c.reg_read(arm.UC_ARM_REG_PC) == STOP, "did not return"
        except Exception:
            print(
                op,
                args,
                "PC",
                hex(c.reg_read(arm.UC_ARM_REG_PC)),
                "LR",
                hex(c.reg_read(arm.UC_ARM_REG_LR)),
            )
            raise
        if op in ("compact", "change", "reserve", "setup"):
            c.ctl_flush_tb()  # Invalidate the emulator's translated Thumb code after setup.
        value = c.reg_read(arm.UC_ARM_REG_R0)
        assert expect is None or value == expect, (op, args, value, expect)
        return value

    def info(self, n):
        return self.call("info", n, expect=None)

    def data(self, name, n):
        return bytes(self.cpu.mem_read(SYM[name], n))

    def runs(self):
        return list(zip(*[self.data("pool", 128)[i::2] for i in range(2)]))

    def play(self, root, first=0, n=160):
        self.call("park", 1)
        self.call("perform", root, first, n)
        self.call("park", 0)
        return self.data("capture", 216 * (first + n))[216 * first :]
