"""Pair only the two desktop firmware fixtures. No panel path or device file."""
from contextlib import ExitStack
import os
import json
from array import array
from pathlib import Path
import socket
import subprocess
import sys
import tempfile

LAB = Path(__file__).resolve().parents[1]
BIN = LAB / "build/r143"
sys.path.insert(0, str(LAB / "r127"))
from compare import Trace, compare
from take import STOP


def example(trace):
    # Four beats of Charlie's actual virtual IN buffer, retaining 20 ms of lead.
    # Encode only the nonzero spans for the offline lab page.
    pcm = array("h", trace.rx)
    first = next(i for i,v in enumerate(pcm) if v) // 2
    clip = pcm[2*(first-960):2*(first-960+24000)]
    spans = []
    for ch in range(2):
        lane = clip[ch::2]
        i = 0
        while i < len(lane):
            if not lane[i]:
                i += 1
                continue
            start = i
            while i < len(lane) and lane[i]:
                i += 1
            spans.append([ch, start, lane[start:i].tolist()])
    assert len(spans) == 8 and spans[0][1] - spans[4][1] == 144
    (BIN / "clip.json").write_text(json.dumps(spans, separators=(",",":")))
    (BIN / "clip.pcm").write_bytes(clip.tobytes())


def trial(run, matrix="straight", sources="both", ending="full", ppm=0, fault="none"):
    if os.path.lexists(STOP):
        sys.exit("STOP")
    with tempfile.TemporaryDirectory(dir=BIN) as temp, ExitStack() as stack:
        path = Path(temp)
        processes = []
        # Sole link between the two firmware instances, replacing the PIO/DMA wires.
        for role, wire in zip("CA", socket.socketpair()):
            with wire, (path / (role+".txt")).open("w") as log:
                fd = wire.fileno()
                args = [BIN / ("node-"+role), str(fd), str(run), matrix, sources, ending,
                        str(ppm if role == "A" else -ppm), fault]
                p = stack.enter_context(subprocess.Popen(args, cwd=path, pass_fds=(fd,),
                                                         stdout=log, stderr=log))
                processes.append(p)
                stack.callback(p.kill)
        codes = [p.wait(timeout=20) for p in processes]
        logs = [(path / (role+".txt")).read_text() for role in "CA"]
        if fault == "busy":
            assert codes == [1, 1] and all("idle mismatch" in s and "ARMED" not in s for s in logs), logs
            print("Both clients rejected a nonzero synthetic output enable before arm.")
            return
        if fault == "corrupt":
            assert codes == [1, 1] and all("hold: early stop" in s for s in logs), logs
            print("Both clients rejected corrupted block 1900 via early DONE.")
            return
        if any(codes):
            raise RuntimeError("\n".join(logs))
        a,c = [Trace(path / role) for role in "AC"]
        assert a.kind == c.kind == "PAIRED"
        print(f"PAIRED {run} · {matrix} {sources} {ending} · USB SOF rate A {ppm:+} ppm C {-ppm:+} ppm")
        if fault == "fixed":
            rejects(a,c,"board faults")
            print("Fixed 48 frames/SOF with feedback ignored rejected for FIFO faults on")
            for t in (a,c):
                print(t.role, t.stats.splitlines()[2])
            return
        results = compare(a,c,True)
        print(*results, sep="\n")
        for t in (a,c):
            assert f"elapsed={(t.blocks-1)*1000}" in t.stats
            if sources != "midi":
                print(t.role, *t.stats.splitlines()[2:], sep=" · ")
            else:
                print(t.role, t.stats.splitlines()[1])
        if ending == "long":
            assert all("304 codes" in s for s in results)
            assert all(" ms " not in s for s in compare(a,c,False))
        if matrix == "onset":
            assert all("-144/-144/-144" in s for s in results)
            example(c)
        return a,c


def rejects(a,c,reason):
    try:
        compare(a,c,True)
    except ValueError as exc:
        if reason in str(exc):
            return
        raise
    raise AssertionError("accepted "+reason)


def negative(a,c):
    stats = a.stats
    for before, after, reason in [
        ("R127 A", "R127 C", "wrong desk"),
        ("outPackets=7999", "outPackets=0", "wire frame count"),
        ("fbMin=3145683", "fbMin=3200000", "feedback limit"),
        ("high=217", "high=385", "FIFO range"),
        ("late=0", "late=1", "board late"),
        ("service=0", "service=751", "copy/age/service"),
    ]:
        assert before in stats
        a.stats = stats.replace(before, after)
        rejects(a,c,reason)
    a.stats = stats
    a.tx, c.rx = bytes(len(a.tx)), bytes(len(c.rx))
    rejects(a,c,"missing active source")
    print("Rejected exchanged stats, fake packet count, inverted feedback, invalid FIFO, late block, slow service and a missing source.")


if __name__ == "__main__":
    print("R143 offline · two memory DCDs · virtual time · ms median/p99/max at client API")
    for run, options in enumerate(("straight midi", "straight midi cut", "straight A", "straight C",
                                   "straight both", "swap both", "left both", "right both", "mix both",
                                   "straight both long", "onset both"), 801):
        a,c = trial(run, *options.split())
        if run == 805:
            negative(a,c)
    trial(812, ending="long", ppm=300)
    trial(813, ending="long", ppm=-300)
    trial(814, ending="long", ppm=300, fault="fixed")
    trial(815, fault="corrupt")
    trial(816, fault="busy")
