from profile import *
import unicorn as u
from unicorn import arm_const as arm


def outputs(a, base, sym, s):
    def get(x, n):
        return struct.unpack_from("<%dI" % n, a, sym[x] - base)

    assert get("blocks213", 1) == (1,)
    assert get("state", 3) == (32, 2048, 1) if s == 2 else get("state", 3) == (32, 0, 0)
    assert get("A", 32) == (0,) * 16 + ((3000 if s == 2 else 0),) * 16
    assert get("B", 32) == (0,) * 32
    assert a[3584:3840] == bytes(256)


def emulate(s):
    data, sym, m = payload(s)
    b = m["base"]
    c = u.Uc(u.UC_ARCH_ARM, u.UC_MODE_THUMB | u.UC_MODE_MCLASS)
    c.ctl_set_cpu_model(
        arm.UC_CPU_ARM_CORTEX_M33 if s == 2 else arm.UC_CPU_ARM_CORTEX_M0
    )
    c.mem_map(b, 4096)
    c.mem_map(0xE000E000, 4096)
    c.mem_write(b, data)
    c.reg_write(arm.UC_ARM_REG_SP, b + 4096)
    counts = []

    def step(cpu, pc, size, user):
        if pc >= b + 1024 and cpu.mem_read(pc, 2) == b"\x25\x68":
            counts.append(0)
        elif pc >= b + 1024 and cpu.mem_read(pc, 2) == b"\x23\x68":
            counts[-1] = -counts[-1] - 1
        elif counts and counts[-1] >= 0:
            counts[-1] += 1

    c.hook_add(u.UC_HOOK_CODE, step)
    c.emu_start((b + 1024) | 1, m["finish"], count=300000)
    assert c.reg_read(arm.UC_ARM_REG_PC) == m["finish"]
    outputs(c.mem_read(b, 4096), b, sym, s)
    print("P", s, "intervals", len(counts), "first pass", [-x - 1 for x in counts[:6]])
    assert [-x - 1 for x in counts] == m["counts"] * 64


if __name__ == "__main__":
    verify()
    for s in (4, 2):
        emulate(s)
