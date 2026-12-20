"""Reproduce the evidence and handoff tables offline. This never accesses USB."""

import argparse
import csv
import gzip
import hashlib
import io
import re
import subprocess
import sys
from pathlib import Path

from evidence import BUILD, proof, reference

ROOT = Path(__file__).resolve().parent
RESULTS = ROOT / "results"
NAMES = ("script", "pair", "chain", "direct", "fused")


def rows(path):
    with path.open(newline="") as stream:
        return list(csv.DictReader(stream))


def table(name, records, save):
    buf = io.StringIO()
    w = csv.DictWriter(buf, fieldnames=records[0].keys(), lineterminator="\n")
    w.writeheader()
    w.writerows(records)
    dest = RESULTS / name
    if save:
        dest.write_text(buf.getvalue())
    else:
        assert dest.read_bytes() == buf.getvalue().encode(), f"{name} changed"


def baseline():
    old = rows(ROOT.parent / "spread/results/bench.csv")
    solo = [
        r for r in old if (r["mode"], r["board"], r["check"]) == ("0", "A", "fixed")
    ]
    assert [(r["voices"], r["work"], r["late"]) for r in solo] == [
        ("18", "625", "0"),
        ("21", "698", "171"),
    ]
    for r in solo:
        ref = reference(int(r["voices"]))[: int(r["slots"]) * 64]
        h = 2166136261
        for i in range(0, len(ref), 2):
            h = ((h ^ int.from_bytes(ref[i : i + 2], "little")) * 16777619) & 0xFFFFFFFF
        assert f"{h:08x}" == r["hash"]
    old = rows(ROOT.parent / "r33/results/bench.csv")
    for n, mhz, job in [(18, 120, 422), (30, 150, 551)]:
        digest = hashlib.sha256(reference(n)[600 * 64 :]).hexdigest()
        assert any(
            r["image"] == "fm33"
            and r["sha256"] == digest
            and int(r["hz"]) == mhz * 1000000
            and int(r["work"]) == job
            for r in old
        )
        if n == 18:
            assert digest == solo[0]["sha256"]
    print("R22 solo and R33 baselines matched.")


def replay(takes):
    raw = gzip.decompress((RESULTS / "timing.bin.gz").read_bytes())
    assert (
        hashlib.sha256(raw).hexdigest()
        == "348d96c422320c3f751e65fc083405c3955f489bd4a2c59892455d2eebc7484f"
    )
    offset = 0
    assert len({r["time"] for r in takes}) == len(takes) == 124
    for t in takes:
        n = int(t["slots"]) * 8
        values = proof(t, raw[offset : offset + n])
        assert all(t[k] == str(v) for k, v in values.items()), t["time"]
        offset += n
        assert t["vm"] == "2140" and t["program"] == "7120"
        if t["bus"] == "0":
            # The selected hot path actually fetched from the requested address space.
            assert (int(t["accesses"]) != 0) == (t["data"] == "1" or t["text"] == "1")
    assert offset == len(raw) == 330948 * 8
    good = sum(r["end"] == "complete" and r["late"] == "0" for r in takes)
    stalled = sum(r["end"] == "overrun" for r in takes)
    assert (good, stalled) == (88, 32)
    print(
        f"{len(takes)} trace and capture digests matched, {sum(int(t['samples']) for t in takes):,} samples, {offset // 8:,} timed jobs."
    )
    print(
        f"{good} on time, {len(takes) - good - stalled} complete but late, {stalled} ring stops."
    )


def group(takes, mode, text=0, data=0, bus=0, voices=None):
    key = tuple(map(str, (mode, text, data, bus)))
    return [
        t
        for t in takes
        if t["hz"] == "150000000"
        and tuple(t[k] for k in ("mode", "text", "data", "bus")) == key
        and (voices is None or int(t["requested"]) == voices)
    ]


def limits(takes):
    result = []
    for i, name in enumerate(NAMES):
        trials = group(takes, i)
        ontime = [t for t in trials if t["end"] == "complete" and t["late"] == "0"]
        strict = [t for t in ontime if t["slow"] == "0"]
        best = max(int(t["requested"]) for t in strict)
        lead = max(int(t["requested"]) for t in ontime)
        first = min(int(t["requested"]) for t in trials if t["late"] != "0")
        assert best + 1 in [int(t["requested"]) for t in trials if t["slow"] != "0"]
        assert first == lead + 1
        for v in {best, best + 1, lead, first}:
            assert sum(int(t["requested"]) == v for t in trials) >= 2, (name, v)
        top = group(takes, i, voices=best)
        single = group(takes, i, voices=1)
        full = group(takes, i, voices=30)
        row = {
            "engine": name,
            "oneVoiceRenderUs": max(int(t["synth"]) for t in single),
            "strictVoices": best,
            "strictPeakUs": max(int(t["work"]) for t in top),
            "withLeadVoices": lead,
            "firstLateVoices": first,
            "stackWatermarkBytes": max(int(t["stack"]) for t in trials),
            "strictExampleUTC": top[0]["time"],
            "example30UTC": full[0]["time"],
            "example30End": full[0]["end"],
            "example30Slots": full[0]["slots"],
        }
        result.append(row)
        print(
            f"{name:6s}  strict {best:2d}  with lead {lead:2d}  first late {first:2d}"
        )
    return result


def matrix(takes):
    result = []
    for m, v in [(0, 1), (1, 8)]:
        for text, data in [(0, 0), (0, 1), (1, 0), (1, 1)]:
            for bus in range(4):
                sel = group(takes, m, text, data, bus, v)
                worst = max(sel, key=lambda t: int(t["work"]))
                if bus == 0:
                    assert int(worst["late"]) == 0
                if bus >= 2:
                    assert all(
                        (t["end"] == "overrun") == bool(text or data) for t in sel
                    )
                result.append(
                    {
                        "engine": NAMES[m],
                        "voices": v,
                        "interpreter": ("SRAM", "flash")[text],
                        "instructions": ("SRAM", "flash")[data],
                        "dma": ("idle", "sram", "flash", "both")[bus],
                        "takes": len(sel),
                        "minPeakUs": min(int(t["work"]) for t in sel),
                        "maxPeakUs": worst["work"],
                        "longJobs": worst["slow"],
                        "late": worst["late"],
                        "slots": worst["slots"],
                        "end": worst["end"],
                        "worstUTC": worst["time"],
                    }
                )
    return result


def model(takes):
    # A hypothetical synchronous copy, on top of worst observed SRAM-path work.
    result = []
    for mode, v in [(2, 24), (2, 30), (3, 30), (4, 30)]:
        sel = group(takes, mode, voices=v)
        t = max(sel, key=lambda r: int(r["work"]))
        for rate in (10, 20, 40):
            amount = 2048
            transfer = amount / rate
            left = 2000 / 3 - int(t["work"]) - transfer
            result.append(
                {
                    "model": "8MiB serial copy, no overlap",
                    "engine": NAMES[mode],
                    "voices": v,
                    "takeUTC": t["time"],
                    "peakUs": t["work"],
                    "bytesPerSlot": amount,
                    "assumedMBps": rate,
                    "copyUs": f"{transfer:.1f}",
                    "remainingUs": f"{left:.1f}",
                }
            )
    return result


def placement():
    elf = BUILD / "trial.elf"
    ld = (BUILD / "trial.elf.map").read_text()
    names = subprocess.check_output(
        ["arm-none-eabi-nm", "-CS", "--defined-only", elf], text=True
    )
    symbols = {}
    for line in names.splitlines():
        if m := re.match(r"^([0-9a-f]{8}) ([0-9a-f]{8}) [a-zA-Z] (.*)", line):
            symbols[m[3]] = (int(m[1], 16), int(m[2], 16))
    needles = [
        "VM::execute(bool)",
        "VM::executeFlash(bool)",
        "scriptRam",
        "pairRam",
        "scriptFlash",
        "pairFlash",
        "VM::resolveChain()",
        "r16::render(",
        "r16::(anonymous namespace)::direct(",
        "r16::fused(",
        "::voice<2>(",
        "::wave(unsigned long)::table",
        "::node",
        "::lane",
        "::staging",
        "::records",
        "::capture",
        "::recovery()",
    ]
    result = []
    for key in needles:
        [(symbol, (addr, size))] = [(k, v) for k, v in symbols.items() if key in k]
        flash = "Flash" in key
        lower, upper = (0x10100000, 0x10102000) if flash else (0x20000000, 0x20080000)
        assert lower <= addr < addr + size <= upper, key
        result.append(
            {
                "area": "XIP" if flash else "SRAM",
                "symbol": symbol,
                "address": hex(addr),
                "bytes": size,
            }
        )
    for key in (".r16_ram", ".r16_xip", ".r16_data"):
        assert re.search(
            r"^ " + re.escape(key) + r" +0x[0-9a-f]+ +0x", ld, re.MULTILINE
        )
    assert result[0]["bytes"] == result[1]["bytes"] == 6020
    obj = BUILD / "CMakeFiles/trial.dir/fused.cpp.o"
    refs = subprocess.check_output(["arm-none-eabi-objdump", "-r", obj], text=True)
    fused = next(
        block for block in refs.split("\n\n") if "FOR [.text._ZN3r165fused" in block
    )
    assert fused.count("R_ARM_") == 1 and re.search(
        "000000e0 R_ARM_ABS32 +.*wave.*table", fused
    )
    return result


if __name__ == "__main__":
    if not __debug__:
        raise RuntimeError("Run checks without -O")
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--images", action="store_true")
    p.add_argument("--save", action="store_true", help="Regenerate derived tables only")
    opt = p.parse_args()
    takes = rows(RESULTS / "bench.csv")
    assert (BUILD / "script.dsp").read_bytes() == (RESULTS / "script.dsp").read_bytes()
    baseline()
    replay(takes)
    for label, fn in (("limits", limits), ("matrix", matrix), ("psram", model)):
        table(label + ".csv", fn(takes), opt.save)
    if opt.images:
        from session import local

        local()
        table("placement.csv", placement(), opt.save)
        sizes = subprocess.check_output([sys.executable, ROOT / "footprint.py"])
        assert sizes == (RESULTS / "footprint.csv").read_bytes()
        print(
            "Pinned binaries, linker addresses, FM table relocation and 5 offline re-links matched."
        )
