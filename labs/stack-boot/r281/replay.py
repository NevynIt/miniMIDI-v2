from make import *
import unicorn as u
from unicorn import arm_const as a


def simulate(data, code, sy):
    results = []
    for i, x in enumerate(data):
        c = u.Uc(u.UC_ARCH_ARM, u.UC_MODE_THUMB | u.UC_MODE_MCLASS)
        c.ctl_set_cpu_model(a.UC_CPU_ARM_CORTEX_M0)
        c.mem_map(B, 4096)
        c.mem_map(0x40054000, 4096)
        c.mem_write(B + 1024, code)
        for epoch, buf in enumerate([bytes(792), x, x], 1):
            c.mem_write(B, buf)
            c.reg_write(a.UC_ARM_REG_SP, B + 4096)
            c.reg_write(a.UC_ARM_REG_R0, 0)
            c.reg_write(a.UC_ARM_REG_R1, i)
            c.reg_write(a.UC_ARM_REG_R2, min(2, epoch))
            c.emu_start(sy["start"] | 1, sy["finish"], count=200000)
            assert c.reg_read(a.UC_ARM_REG_PC) == sy["finish"]
            assert c.mem_read(B + 3104, 4) == struct.pack("<I", 2 if epoch == 2 else 0)
            if epoch == 2:
                results.append(list(struct.unpack("<32i", c.mem_read(B + 532, 128))))
    assert results[0] != results[1] and all(any(y) for y in results)
    return results


if __name__ == "__main__":
    Path("build/expected.json").write_text(json.dumps(simulate(*build())))


def verify():
    expected = json.loads(Path("build/expected.json").read_text())
    records = json.loads(Path("trace.json").read_text())
    for name in ("SWD", "UART", "Recovery"):
        recovery = name == "Recovery"
        assert len(records[name]) == (1 if recovery else 3)
        for rows in records[name]:
            assert [r["fault"] for r in rows] == (
                ["corrupt", "", "short", ""] if recovery else ["", ""]
            )
            for i, r in enumerate(rows):
                v = i // 2 if recovery else i
                assert r["epoch"] == i + 1 and r["variant"] == v
                assert r["pcm"] == ([] if r["fault"] else expected[v])
                assert r["elapsed"] == sum(
                    r[k] for k in ("copy", "verify", "setup", "execute")
                )
                assert r["swd"] == (568 if not i else 0) + (792 if name == "SWD" else 0)
                assert r["uart"] == (
                    0 if name == "SWD" else 64 if r["fault"] == "short" else 792
                )
                assert r.get("gap", r["elapsed"]) >= r["elapsed"] > 0
                if r["fault"] == "short":
                    assert r["execute"] >= 250000000
    old = json.loads((D / "R254/trace.json").read_text())
    for i in range(3):
        trace = old[f"{i+1}-verify"]
        state = ["live"] * 3
        state[i] = "invalid"
        assert any(t["state"] == state for t in trace)
        assert trace[-1]["state"] == ["live"] * 3
    print(
        "16 captures, two Pulse renders, CRC, stale, timeout, retry and R254 simulated peer isolation OK"
    )


if __name__ == "__main__":
    verify()
