"""Reproduce the placement matrix and exercise independent rejection reasons."""
import csv
import sys
from fit import Patch, assess, failures, jobs, storage

traces, base = jobs()
assert base == 385024
assert storage()["wav"][:2] == (6902, 3284)


def trial(board, patch, **limits):
    return assess(board, traces[board], base, patch, **limits)


def fits(patch):
    return "".join(b for b in traces if not failures(trial(b, patch)[0]))


for b in traces:
    assert not failures(trial(b, Patch(), active=False)[0])
assert fits(Patch()) == "BC"
assert trial("A", Patch())[1] == 514
assert failures(trial("A", Patch())[0]) == ["job us", "SRAM B"]
assert fits(Patch(fitted=True)) == "BC"
assert fits(Patch(long=True)) == ""
assert failures(trial("C", Patch(long=True))[0]) == ["PSRAM B"]
assert fits(Patch(long=True, fitted=True)) == "C"
assert trial("B", Patch(long=True, fitted=True))[1] == 1
assert fits(Patch(long=True, fitted=True, mbps=10)) == ""
assert fits(Patch(long=True, fitted=True, mbps=40)) == "BC"
assert fits(Patch(swap=True)) == ""
assert fits(Patch(effect=147)) == "C"
assert fits(Patch(effect=148)) == ""
for limit, reason in [({"available": 1}, "return channels"),
                      ({"dma_limit": 4}, "DMA"), ({"bus_limit": 12}, "bus MB/s")]:
    assert failures(trial("C", Patch(), **limit)[0]) == [reason]

out = csv.writer(sys.stdout, lineterminator="\n")
out.writerow(["scenario", "board", "peak_us", "late_slots", "sram_B", "external_B",
              "bus_MBps", "dma", "returns", "verdict"])
for name, p in [("base", Patch()), ("short", Patch()), ("missing", Patch(long=True)),
                ("long10", Patch(True, True, 10)), ("long20", Patch(True, True)),
                ("long40", Patch(True, True, 40)), ("overlap", Patch(swap=True))]:
    for b in traces:
        limits, late = trial(b, p, active=name != "base")
        peak, *rest = [v for v, _ in limits.values()]
        out.writerow([name, b, round(peak, 3), late, *[round(v, 6) for v in rest], " + ".join(failures(limits)) or "fits"])
