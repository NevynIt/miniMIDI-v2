"""Recheck the private native takes. Print aggregate evidence only."""
from array import array
from pathlib import Path
import re
import sys

lab = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(lab / "r127"))
from compare import Trace, compare


def fields(line):
    return {key: int(value) for key, value in re.findall(r"(\w+)=(\d+)", line)}


def onset(src, dst):
    # The full signed-marker and rim-template validation happens in compare.
    samples = array("h", dst.rx)
    rims = [i for i in range(len(samples)//2) if samples[i*2+1] and not samples[i*2-1]]
    gap = []
    for (at, _, _, _), rim in zip(src.by["P"], rims, strict=True):
        click = dst.rx.find(src.tx[at*4:at*4+128])//4
        gap.append(rim-click)
    print(src.role, "sent · right minus left frames", *gap)


def counters(trace):
    timing, midi, play, capture, usb = map(fields, trace.stats.splitlines())
    print(trace.role, "blocks", timing["blocks"], "MIDI accepted/sent", midi["rx"], midi["tx"],
          "max us service/age/copy/fifo/usb", *(timing[k] for k in ("service","age","copy","fifo","usb")),
          "DMA spread/backlog words",timing["skew"], timing["backlog"], "elapsed us", timing["elapsed"])
    if trace.tx:
        print("  USB frames out/in",usb["outFrames"],usb["inFrames"],
              "packets",usb["outPackets"],usb["inPackets"],"feedback 16.16",usb["fbMin"],usb["fbMax"])
        for name, lane in (("play", play), ("record", capture)):
            print(" ",name,"low/high",lane["low"],lane["high"],"47/49",lane["short"],lane["long"])


def take(folder, number):
    a, c = [Trace(folder / f"{number}-{role}") for role in "AC"]
    assert a.kind == c.kind == "NATIVE" and a.run == c.run == str(number)
    print(number, a.mode, a.source, a.ending)
    if a.tx:
        log = (folder/f"{number}.txt").read_text()
        assert all(f"{r} PCM TX period/buffer 96/768 RX 96/768" in log for r in "AC")
    for t in (a, c):
        t.verify_board()
        counters(t)
    try:
        labels = compare(a, c, True)
    except ValueError as exc:
        if number != 803 or "MIDI missing" not in str(exc):
            raise
        assert [x[:3] for x in c.by["N"][:3]] == [(176, 64, 0), (176, 123, 0), (176, 120, 0)]
        assert c.by["N"][2][3] < c.by["M"][0][3]
        print("REJECTED · three pending safety messages before first strike on C")
        return
    print(*labels, sep="\n")
    if a.mode == "onset":
        onset(a, c)
        onset(c,a)
    if a.ending == "long":
        assert all(" ms " not in s for s in compare(a, c, False))
    if a.cut or c.cut:
        assert len(a.by["M"]) == 24 and len(c.by["M"]) == 6
        print("A sent after C cut",len(a.by["M"])-6,"messages")


if __name__ == "__main__":
    folder = Path(sys.argv[1]) if len(sys.argv) > 1 else lab/"build/r122"
    print("R122 wired R9. One Linux host, two native links, client API median/p99/max in ms.")
    print("48 kHz stereo S16_LE. PCM period/buffer 96/768. ADC, DAC and local audio unused.")
    for run in range(801, 817):
        print()
        take(folder, run)
