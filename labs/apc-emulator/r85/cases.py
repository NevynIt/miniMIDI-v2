"""Generate deterministic, silent R61 rehearsal input. No bench access."""

import json
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "build/r85"
PAGES = "Patchbay Steps Lanes Patterns Mixer Sends Drums Files Voice Space".split()
FIELDS = (
    "page chooser candidate mode cursor notice writes count revision panel keys b4 "
    "sustain attacks releases pedals lifts launches hits other blocked device main pending latch shift"
).split()
LAYOUT = "UVWXYZ \rPQRST\x1b0\bKLMNO789FGHIJ456ABCDE123"
LAMPS = [*range(40), *range(64, 72), *range(82, 87), 91, 93]
PATHS = "ABF"
CASES = []


def pad(i):
    return (4 - i // 8) * 8 + i % 8


class Case:
    def __init__(self, name, path="B", page=6, probes=False):
        self.name, self.path, self.page = name, path, page
        self.t, self.events = 0, []
        CASES.append(self)
        self.add(f"R {PATHS.index(path)} {page} {int(probes)}")
        self.check(page=page, mode=1 if page == 7 else 0, writes=0)

    def add(self, line):
        self.events.append(dict(cmd=line))

    def check(self, **expected):
        self.events[-1].setdefault("check", {}).update(expected)

    def photo(self, name):
        self.events[-1]["photo"] = name

    def send(self, port, status, note, value):
        self.t += 8
        self.add(f"M {self.t} {port} {status} {note} {value}")

    def edge(self, n, on, port=1):
        self.send(port, 144 if on else 128, n, (127 if port else 95) if on else 0)

    def tap(self, *notes):
        for n in notes:
            self.edge(n, True)
            self.edge(n, False)

    def pedal(self, on):
        self.send(0, 176, 64, 127 if on else 0)

    def hold(self):
        self.edge(71, True, 0)
        self.pedal(True)
        self.t += 60
        self.add(f"T {self.t}")
        self.check(b4=1, sustain=1, keys=1, attacks=1, pedals=1)

    def chord(self, shift_up=False, reverse=False, held=0):
        def second(on):
            if self.path == "A":
                self.pedal(on)
            else:
                self.edge(86 if self.path == "B" else 71, on)

        def shift(on):
            self.edge(98, on)

        order = (second, shift) if reverse else (shift, second)
        for key in order:
            key(True)
        for key in ((shift, second) if shift_up else (second, shift)):
            key(False)
        self.check(panel=held, shift=0, chooser=int(self.path != "F"))

    def choose(self, i):
        self.edge(pad(i), True)
        self.check(chooser=1, candidate=i)
        self.edge(pad(i), False)
        self.check(page=i, chooser=0, candidate=-1, mode=int(i == 7))

    def finish(self):
        self.edge(71, False, 0)
        self.check(b4=0, sustain=1)
        self.pedal(False)
        self.check(pedals=1, lifts=1, attacks=1, releases=1)

    def name_entry(self, word):
        self.tap(*(LAYOUT.index(c) for c in word))
        self.check(draft=word, cursor=len(word))

    def clean(self, launches=0):
        self.check(
            panel=0,
            keys=0,
            b4=0,
            sustain=0,
            shift=0,
            pending=0,
            chooser=0,
            latch=0,
            hits=0,
            launches=launches,
            other=0,
        )


def generate():
    CASES.clear()
    # The same page cancels in the chooser. Direct Files toggles back instead.
    for p in range(10):
        for path in PATHS:
            for early in [False, True]:
                c = Case(f"from-{p}-{path}-{int(early)}", path, p)
                if path == "B" and not early:
                    c.photo(PAGES[p])
                c.hold()
                if path == "A":
                    c.edge(98, True)
                    c.check(blocked=1, chooser=0, page=p, b4=1, sustain=1)
                    c.edge(98, False)
                    c.pedal(False)
                c.chord(early)
                if path != "F":
                    if p == 6 and not early:
                        c.photo("picker-" + path)
                    c.choose(7)
                if path == "A":
                    c.pedal(True)
                if path == "F" and p == 7:
                    c.check(page=3, mode=0, b4=1, sustain=1)
                    c.chord(early)
                c.t += 60
                c.add(f"T {c.t}")
                c.check(page=7, mode=1, b4=1, sustain=1, writes=0, device=0)
                c.tap(32, 32, 7)
                c.check(mode=3, draft="A", writes=0)
                c.tap(13, 13, 13)
                c.check(page=(3 if p == 7 else p), mode=0, b4=1, sustain=1, writes=0)
                c.finish()
                if path == "A":
                    c.check(pedals=2, lifts=2)
                c.clean()

    # Each chooser position gets a real release. A separate pair of sweeps
    # verifies both button release orders, including reverse arrivals.
    for path in "AB":
        for early in [False, True]:
            c = Case(f"positions-{path}-{int(early)}", path, probes=True)
            c.edge(71, True, 0)
            for i in range(40):
                c.chord(early, reverse=i % 2 == 1)
                c.choose(i)
                c.check(b4=1, keys=1, sustain=0, writes=0)
            c.edge(71, False, 0)
            c.check(attacks=1, releases=1, pedals=0, lifts=0)
            c.clean()

    for n, ch in enumerate(LAYOUT):
        c = Case(f"keypad-{n}", "F", 3)
        c.hold()
        c.chord(n % 2)
        c.tap(32)
        if ch in "\r\b\x1b":
            c.tap(32)
        c.tap(n)
        c.check(
            mode=3 if ch == "\r" else 1 if ch == "\x1b" else 2,
            draft={"\r": "A", "\x1b": "", "\b": ""}.get(ch, ch),
            b4=1,
            sustain=1,
            writes=0,
        )
        c.finish()
        c.clean()

    c = Case("name", "F", 3)
    c.hold()
    c.chord()
    c.tap(32)
    c.photo("alphabet")
    c.name_entry("JAZZ 91")
    c.tap(15, 14)
    c.send(1, 176, 48, 127)
    c.check(cursor=6)
    c.send(1, 176, 48, 1)
    c.check(cursor=7)
    c.send(1, 176, 55, 1)
    c.check(main=89)
    c.tap(7)
    c.check(mode=3, name="JAZZ 90", writes=0)
    c.photo("save")
    c.tap(65)
    c.check(mode=3, writes=0)
    c.edge(64, True)
    c.check(pending=64, writes=0)
    c.edge(64, False)
    c.check(mode=1, writes=1, count=4, revision=1, name="JAZZ 90")
    c.photo("saved")
    c.tap(32)
    c.name_entry("JAZZ 90")
    c.tap(7)
    c.check(mode=4, writes=1, count=4)
    c.photo("collision")
    c.tap(64, 13)
    c.check(mode=2, writes=1, draft="JAZZ 90")
    c.tap(7, 65)
    c.check(mode=1, writes=2, count=4, revision=2)
    c.tap(32)
    c.name_entry("ECHO 5")
    c.tap(7)
    c.check(mode=4, writes=2, name="Echo 5", draft="ECHO 5")
    c.tap(13, 13, 13)
    c.check(mode=0, page=3, writes=2, count=4, b4=1, sustain=1)
    c.finish()
    c.clean()

    c = Case("cancel", "B", 7)
    c.hold()
    c.tap(32, 32)
    c.edge(64, True)
    c.tap(7)
    c.edge(64, False)
    c.check(mode=3, writes=0)
    c.tap(13)
    c.edge(7, True)
    c.tap(64)
    c.edge(7, False)
    c.check(mode=3, writes=0)
    c.edge(64, True)
    c.check(pending=64)
    c.chord(True, held=1)
    c.edge(64, False)
    c.check(writes=0, pending=0)
    c.choose(3)
    c.check(writes=0, page=3, b4=1, sustain=1)
    c.chord()
    c.tap(0)
    c.check(chooser=1, page=3)
    c.edge(39, True)
    c.edge(98, True)
    c.tap(86)
    c.edge(98, False)
    c.edge(39, False)
    c.check(chooser=0, page=3, writes=0)
    c.finish()
    c.clean()

    for gap in (39, 40):
        c = Case("boundary-" + str(gap), "A", 3)
        c.pedal(True)
        c.t += gap - 8
        c.edge(98, True)
        c.check(chooser=int(gap < 40), sustain=int(gap >= 40))
        c.edge(98, False)
        c.pedal(False)
        if gap < 40:
            c.choose(3)
        c.clean()

    for path in "AB":
        c = Case("device-" + path, path, 3)
        c.edge(98, True)
        c.tap(71)
        c.edge(98, False)
        c.check(device=1, page=3, mode=0)
        c.clean()

    c = Case("panic", "F")
    c.hold()
    c.chord()
    c.tap(32, 32, 7)
    c.edge(64, True)
    c.edge(98, True)
    c.tap(81)
    c.edge(64, False)
    c.edge(98, False)
    c.pedal(False)
    c.edge(71, False, 0)
    c.check(writes=0, releases=1, lifts=1)
    c.clean()

    c = Case("positive-control", "F", 3)
    c.tap(71, 32)
    c.clean(launches=2)
    return CASES


def parse(row):
    fields, name, draft, delta = row.split("|")
    state = dict(
        zip(FIELDS, map(int, fields.split()), strict=True), name=name, draft=draft
    )
    return state, delta


def verify(cases):
    commands = [e["cmd"] for c in cases for e in c.events]
    txt = "".join(line + "\n" for line in commands)
    rows = subprocess.check_output([OUT / "native"], input=txt, text=True).splitlines()
    assert len(rows) == len(commands)
    it = iter(rows)
    for c in cases:
        lamps = {}
        for i, event in enumerate(c.events):
            row = event["expected"] = next(it)
            s, delta = parse(row)
            for key, expected in event.get("check", {}).items():
                assert s[key] == expected, (
                    c.name,
                    i,
                    event["cmd"],
                    key,
                    expected,
                    s[key],
                )
            if c.name != "positive-control":
                assert s["launches"] == s["hits"] == s["other"] == 0
            raw = bytes.fromhex(delta)
            assert len(raw) % 3 == 0
            for status, n, k in zip(raw[0::3], raw[1::3], raw[2::3]):
                assert (
                    144 <= status <= (159 if n < 40 else 144)
                    and n in LAMPS
                    and k <= 127
                )
                assert lamps.get(n) != (status, k)
                lamps[n] = (status, k)
            assert len(lamps) == 55
            if s["mode"] in (3, 4) and not s["chooser"]:
                assert lamps[64] == (144, int(s["mode"] == 3)) and lamps[65] == (
                    144,
                    int(s["mode"] == 4),
                )
        assert not any(
            s[f] for f in "keys panel sustain latch shift pending chooser".split()
        )
        assert s["attacks"] == s["releases"] and s["pedals"] == s["lifts"]
    return [dict(id=c.name, events=c.events) for c in cases]


if __name__ == "__main__":
    data = verify(generate())
    (OUT / "cases.json").write_text(json.dumps(data, separators=(",", ":")) + "\n")
    print(len(data), "cases,", sum(len(c["events"]) for c in data), "commands")
