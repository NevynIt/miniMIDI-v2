"""Independent post-run check. No device or network access."""
from array import array
from bisect import bisect_right
from collections import defaultdict
from pathlib import Path
import argparse
import math
import statistics
import sys


def require(ok, text):
    if not ok:
        raise ValueError(text)


class Trace:
    def __init__(self, path):
        with path.with_suffix(".log").open() as f:
            (self.kind, self.role, self.run, self.mode, self.source, self.ending,
             self.seed, sent, got) = f.readline().split()
            self.by = defaultdict(list)
            for line in f:
                us, kind, a, b, d = line.split()
                self.by[kind].append((int(a), int(b), int(d), int(us)))
        self.tx = path.with_suffix(".out").read_bytes()
        self.rx = path.with_suffix(".in").read_bytes()
        self.stats = path.with_suffix(".stats").read_text()
        self.blocks = 40000 if self.ending == "long" else 8000
        self.cut = self.ending == "cut" and self.role == "C"
        require(len(self.tx) == 4*int(sent) and len(self.rx) == 4*int(got), "truncated PCM")
        for key, n in (("W", sent), ("R", got)):
            total = 0
            for offset, size, _, _ in self.by[key]:
                require(offset == total and size > 0, "PCM log gap")
                total += size
            require(total == int(n), "PCM length mismatch")
        if self.source != "midi":
            require(min(int(got), int(sent)) > self.blocks*48 - 24000, "incomplete capture")
        else:
            require(not self.tx and not self.rx, "MIDI run unexpectedly opened audio")

    def verify_board(self):
        if self.kind != "NATIVE":
            return
        rows = [dict(col.split("=") for col in line.split() if "=" in col)
                for line in self.stats.splitlines()]
        require(len(rows) == 5, "incomplete board statistics")
        for key, want in (("state", 2), ("good", self.blocks), ("blocks", self.blocks), ("run", int(self.run))):
            require(int(rows[0][key]) == want, f"{self.role} {key} mismatch")
        for row, keys in zip(rows, ("bad late flags missed over750", "loss malformed rejected stale drops badBatch writeFault",
                                     "faults", "faults")):
            for key in keys.split():
                require(int(row[key]) == 0, f"{self.role} board {key}={row[key]}")
        require(int(rows[0]["copy"]) < 50 and int(rows[0]["age"]) < 1000, "R120 copy/age")
        if self.source != "midi":
            for row in rows[2:4]:
                require(int(row["primes"]) == 1, "unexpected FIFO restart")
            require(int(rows[4]["fbMin"]) >= 47<<16 and int(rows[4]["fbMax"]) <= 49<<16, "feedback limit")
            for key in ("outFrames","inFrames"):
                require(abs(int(rows[4][key])-48*self.blocks) < 12000, "wire frame count")

    def when(self, key, sample):
        a = self.by[key]
        i = bisect_right(a, (sample, 10**9, 0, 0))-1
        require(i >= 0 and a[i][0] <= sample < a[i][0]+a[i][1], "unlogged sample")
        return a[i][3]


def report(values):
    seq = sorted(values)
    return "/".join(f"{n/1000:.3f}" for n in
                    (statistics.median(seq), seq[math.ceil(0.99*len(seq))-1], seq[-1]))


def expected(raw, mode):
    if mode == "straight":
        return raw
    samples = array("h", raw)
    left, right = samples[::2], samples[1::2]
    if mode == "swap":
        samples[::2], samples[1::2] = right, left
    elif mode == "left":
        samples[1::2] = array("h", [0])*len(right)
    elif mode == "right":
        samples[::2] = array("h", [0])*len(left)
    elif mode == "mix":
        samples[::2] = samples[1::2] = array("h", (int((l+r)/2) for l, r in zip(left, right)))
    else:
        raise ValueError(mode)
    return samples.tobytes()


def path(src, dst, same_host):
    direction = f"{src.role}→{dst.role}"
    outgoing = src.by["M"]
    incoming = dst.by["N"]
    releases = [(176, 64, 0), (176, 123, 0), (176, 120, 0)]
    onset=src.mode=="onset"
    event_count=2*len(src.by["P"]) if onset else (6 if src.cut else 24*src.blocks//8000)
    require(len(outgoing) == event_count, f"{direction} missing local strikes")
    if dst.cut:
        # Last event before closure was sustain down. The surviving board
        # must issue all later MIDI events even though there is no listener.
        outgoing = outgoing[:6]
    actual = [v[:3] for v in incoming]
    wanted = [v[:3] for v in outgoing]
    if src.cut:
        wanted += releases
    elif not dst.cut and len(actual)>len(wanted):
        # The final stop can race the last USB MIDI transfer. A prefix of
        # cleanup is harmless only at the end, never during the score.
        tail = actual[len(wanted):]
        if tail == releases[:len(tail)] and incoming[len(wanted)][3]-incoming[0][3] > (src.blocks-800)*1000:
            actual = actual[:len(wanted)]
    require(actual == wanted, f"{direction} MIDI missing, duplicated, stale or echoed")
    delta = [y[3]-x[3] for x, y in zip(outgoing, incoming)]
    label = f"{direction} {len(outgoing)} MIDI events"
    if same_host:
        require(min(delta) >= 0, "negative delay")
        label += " ms " + report(delta)
    if src.cut:
        label += " pedal + notes retired, peer continued"
    if not src.tx:
        return label
    ref = expected(src.tx, "straight" if onset else src.mode)
    received = expected(dst.rx, "left") if onset else dst.rx
    if not any(ref):
        require(not any(dst.rx), f"{direction} local echo or nonzero muted pair")
        return label+" · PCM exact silence"
    tags = src.by["P"]
    require(len(tags) == (src.blocks-2000)//125, "incomplete score")
    offsets, delays = [], []
    cursor = 0
    for at, j, _, _ in tags:
        marker = ref[4*at:4*(at+32)]
        pos = received.find(marker, cursor)
        require(pos >= 0 and pos%4 == 0, f"{direction} missing/wrong marker {j}")
        cursor = pos+128
        frame = pos//4
        offsets.append(frame-at)
        if same_host:
            delays.append(dst.when("R", frame)-src.when("W", at))
    require(len(set(offsets)) == 1, f"{direction} timing slip at marker offsets {set(offsets)}")
    shift = 4*offsets[0]
    whole = bytes(max(shift, 0)) + ref[max(-shift, 0):]
    whole = whole[:len(dst.rx)].ljust(len(dst.rx), b"\0")
    require(whole == received, f"{direction} PCM mismatch, leakage, repeat or dropout")
    label += f" · PCM {len(src.tx)//4}/{len(dst.rx)//4} frames, {len(tags)} codes, offset {offsets[0]}, mismatches 0"
    if same_host:
        require(min(delays) >= 0, "negative audio delay")
        label += " ms " + report(delays)
    if onset:
        right = array("h", dst.rx)[1::2]
        taps = (16,-12,6,8,-9,4,-3,3,2,-1,1,-1)
        strikes = [v for v in outgoing if v[0]==144]
        signed, submitted = [], []
        i = 0
        while i<len(right):
            if not right[i]:
                i += 1
                continue
            j=len(signed)
            require(j<len(strikes), "extra rim")
            code=array("h", ((64+strikes[j][2])*x for x in taps))
            require(right[i:i+len(taps)]==code, "wrong or partial rim")
            at=tags[j][0]
            signed.append(i-at-offsets[0])
            submitted.append(strikes[j][3]-src.when("W",at))
            i+=len(taps)
        require(len(signed)==len(tags)==len(strikes), "missing rim")
        label += (f" · rim minus click frames min/median/max {min(signed)}/{statistics.median(signed):g}/{max(signed)}"
                  f" · MIDI minus PCM submit ms {report(submitted)}")
    return label


def compare(a, c, same_host):
    require(a.kind in ("MODEL", "NATIVE"), "incomplete capture")
    require(a.role == "A" and c.role == "C", "incorrect desk roles")
    for field in ("run", "kind", "mode", "source", "ending"):
        require(getattr(a,field) == getattr(c,field), f"different {field}")
    for t in (a, c):
        t.verify_board()
    return [path(a,c,same_host),path(c,a,same_host)]


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("prefix", type=Path, help="directory/101 without -A or -C")
    parser.add_argument("--separate-hosts", action="store_true")
    args = parser.parse_args()
    require(sys.byteorder == "little", "use little-endian PCM host")
    a, c = (Trace(Path(str(args.prefix)+"-"+s)) for s in "AC")
    print(a.kind, a.mode, a.source, a.ending, "· p50/p99/max API delay" if not args.separate_hosts else "· no shared timestamps")
    print(*compare(a, c, not args.separate_hosts), sep="\n")
