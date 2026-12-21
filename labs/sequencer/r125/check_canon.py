"""Compare every MIDI message and stereo frame through the pinned R127 model."""
import csv
from pathlib import Path
import subprocess
import sys
import zlib

out = Path(sys.argv[1])
sys.path.insert(0, str(out))
import compare as r127

notes = [[24000, 54000, 72000, 120000, 150000, 168000],
         [48048, 80448, 96048, 120000, 152448, 168000]]
modes = ("straight", "swap", "left", "right", "mix")
trials = [(m, "both", "full") for m in modes] + [
    ("straight", "A", "full"), ("straight", "C", "full"), ("straight", "both", "long"),
    ("straight", "midi", "cut"), ("onset", "both", "full")]

def check(t, side):
    period = 192000
    gate, v = [(6000, 51), (3600, 101)][side]
    events = []
    active = bytearray(t.blocks * 48)
    for base in range(0, len(active), period):
        for frame, key in zip(notes[side], (62, 65, 69, 62, 65, 62)):
            f = frame + base
            events.extend([(144, key, v, f), (128, key, v, f + gate)])
            active[f:f+gate] = bytes([1]) * gate
            if (t.mode, t.source, t.ending) == trials[0] and base == 0:
                attacks.writerow([t.role, f, f+gate, key, v])
    assert [(s, k, v, us*48//1000) for s,k,v,us in t.by["M"]] == events
    if t.source not in ("both", t.role):
        assert not t.by["P"] and not any(t.tx)
        return
    for at, j, _, _ in t.by["P"]:
        assert at == (765 + j*125 + 37*side)*48
        assert list(r127.array("h", t.tx[4*at:4*at+4])) == [[4096,-1024],[-3072,1536]][side]
        active[at:at+32] = bytes([1])*32
    # Every gap outside the six gates and the signed markers is bit-exact zero.
    assert not any(v for v, allowed in zip(memoryview(t.tx).cast("I"), active) if not allowed)
    mapped = r127.expected(t.tx, t.mode)
    codes = {mapped[4*f:4*(f+32)] for f, *_ in t.by["P"]}
    assert len(codes) == len(t.by["P"]) and all(any(code) for code in codes)

with (out/"routes.csv").open("w") as f, (out/"canon.csv").open("w") as g:
    routes = csv.writer(f, lineterminator="\n")
    attacks = csv.writer(g, lineterminator="\n")
    routes.writerow(["matrix","sources","ending","sender","receiver","midi","tags","tx_crc32","rx_crc32"])
    attacks.writerow(["sender","on_frame","off_frame","key","velocity"])
    for j, (mode, sources, ending) in enumerate(trials):
        pair = []
        for role in "AC":
            prefix = out/f"{j}-{role}"
            subprocess.run([out/"model", role, str(j+1), mode, sources, ending, prefix], check=True)
            t = r127.Trace(prefix)
            if mode != "onset" and sources != "midi":
                check(t, len(pair))
            pair.append(t)
        results = r127.compare(*pair, True)
        for t, peer, result in zip(pair, pair[::-1], results):
            routes.writerow([mode,sources,ending,t.role,peer.role,len(t.by["M"]),len(t.by["P"]),
                             f"{zlib.crc32(t.tx):08x}",f"{zlib.crc32(peer.rx):08x}"])
            print(mode, sources, ending, result)
