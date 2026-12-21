"""One supervised R39 session, default offline. SRAM only on the commissioned YDs."""

from pathlib import Path
import contextlib, hashlib, json, os, signal, subprocess, sys, tempfile, time
from judge import ABC, REC, need, phase_result

ROUND = "R39"
DEFAULT = sys.modules[__name__]
ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "build/r39"
LABS = Path("/workspace/miniMIDI-v2/labs")
LEDGER = LABS / "orchestration/rounds/rounds.py"
CLAIM = "bf16f0cabad8"
IMAGE = "ac4823dc60b81bfa686daaeee002c3cc763bbf19f6d9b822114de32b2e7199d4"
QUALIFY = ["I" + b + k + v for b in ABC for k in "DP" for v in "01"]
SPLIT = ["SW0011", "SP0012", "SL0013", "SX0014", "SN0015", "SV0016", "SP0017", "SC0018"]
SHARED = ["GW0101", "GP0102", "GN0103", "GV0104", "GP0105", "GP0106"]


def gate():
    if os.path.lexists("/tmp/minimidi-watch-20261219/STOP"):
        raise InterruptedError("STOP")


def live(spec):
    gate()
    status = subprocess.check_output(["python3", LEDGER, "status"], text=True)
    need(
        f"Active {spec.ROUND} by audio-buffers ({spec.CLAIM})" in status.splitlines(),
        f"{spec.ROUND} inactive",
    )
    gate()


def image(spec=DEFAULT):
    elf = spec.OUT / "pico/turn.elf"
    data = elf.with_suffix(".bin").read_bytes()
    need(hashlib.sha256(data).hexdigest() == spec.IMAGE, "unreviewed build")
    syms = {
        v[3]: (int(v[0], 16), int(v[1], 16))
        for v in map(
            str.split,
            subprocess.check_output(
                ["arm-none-eabi-nm", "-S", elf], text=True
            ).splitlines(),
        )
        if len(v) == 4
    }
    uid, u = syms["uid39"]
    dest, n = syms["records39"]
    need(
        0x20000000 + len(data) <= uid < uid + u <= dest < dest + n <= 0x20040000
        and u == 17
        and n == 4 * REC,
        "memory placement",
    )
    return data, uid, dest


def ask(p, line):
    gate()
    p.write((line + "\n").encode())
    raw = p.read_until(size=350)
    need(raw.endswith(b"\n"), f"no answer to {line} {raw!r}")
    return raw.decode().strip()


def fields(line, prefix):
    need(line.startswith(prefix + " "), line)
    return {k: int(v, 16) for k, v in (x.split("=") for x in line.split()[2:])}


def pins(ports, puller=None, level=None, sio=False):
    data = {}
    for b, p in ports.items():
        attr = fields(ask(p, "pin"), "PAD " + b)
        pad = 0x42 + ((8 if level else 4) if b == puller else 0)
        need(
            attr["ctrl"] == (5 if sio else 7)
            and attr["pad"] == pad
            and not (attr["oe"] or attr["dir"] & 0x70 or attr["status"] & 0x3000),
            f"{b} release {attr}",
        )
        if level is not None:
            need(
                attr["level"] == level
                and not attr["changed"]
                and (attr["status"] >> 17 & 1) == level,
                f"{b} weak {level} {attr}",
            )
        data[b] = attr
    return data


def pull_test(ports, case):
    peer = ABC[(ABC.index(case[1]) + 1) % 3]
    ret = {"before": pins(ports), "peer": peer}
    for v in (1 - int(case[3]), int(case[3])):
        need(ask(ports[peer], "U" + str(v)) == "PULL", "apply pull")
        time.sleep(0.005)
        ret[str(v)] = pins(ports, peer, v)
        need(ask(ports[peer], "U-") == "PULL", "remove pull")
        ret["clear" + str(v)] = pins(ports)
    return ret


def command(case, phase, board):
    if case[0] == "I":
        return case
    if phase:
        return " VCD"[phase]
    kind = case[1]
    who = dict(W="A", N="B", V="B", L="B", X="A", T="B")
    if kind in who and board != who[kind]:
        kind = "P"
    return case[0] + kind + case[2:]


def check_stats(case, phase, stats, assignment=None):
    if assignment is None:
        assignment = 0x39420103 if case[1] == "W" else 0x39C6020C
    for b, z in stats.items():
        need(
            not z["err"]
            and not z["rem"]
            and z["pc"] == z["park"]
            and z["pad"] == 66
            and z["ctrl"] == 7
            and not (z["status"] & 0x3000 or z["dir"] & 0x70),
            f"{case} {b} {z}",
        )
        if case[0] == "I":
            need(not z["got"], f"isolated RX {case} {b} {z}")
            continue
        need(
            z["id"] == int(case[2:]) and z["map"] == assignment,
            f"bad proposal {z}",
        )
        want = 5 if case[1] == "N" else 7
        need(
            z["yes"] == (want if phase else 0)
            and z["ok"] == int(want == 7 and phase >= 2)
            and z["used"] == int(phase == 3),
            f"grant {b} {z}",
        )
        if phase < 3 or case[1] in "WPN":
            need(not z["got"], f"received wrong word {b} {z}")
        if phase == 3 and case[1] == "V":
            need(z["got"] == (0 if b == "B" else 2), f"absence {b} {z}")


def run(g, d, fd, folder, case, addr, spec):
    live(spec)
    name = getattr(spec, "SESSION", spec.ROUND)
    dest = folder / case
    dest.mkdir()
    print(g.utc(), "Start", case, flush=True)
    meta = {"case": case, "image": spec.IMAGE, "phases": []}

    def save():
        (dest / "manifest.json").write_text(json.dumps(meta, indent=2) + "\n")

    class ShortControl:
        def ask(self, line):
            with g.Control(d, 2) as c:
                return c.ask(line)

    count = 1 if case[0] == "I" else 4
    with contextlib.ExitStack() as stack:
        ports = {}
        c = ShortControl()
        for i, b in enumerate(ABC, 1):
            g.identity(d, c, i)
            port = ports[b] = stack.enter_context(g.bridge(d, c, i))
            info = ask(port, "info")
            need(
                info.startswith(f"{name} {b} {g.BOARDS[i][2]} hz=120000000 ")
                and info.endswith("failed=0"),
                info,
            )
            if case[0] == "G":
                need("ready=fff" in info, "unqualified")
        meta["start"] = pins(ports, sio=True)
        for phase in range(count):
            report = {"commands": {}, "stats": {}}
            meta["phases"].append(report)
            try:
                for b in "CBA":
                    cmd = command(case, phase, b)
                    report["commands"][b] = cmd
                    value = ask(ports[b], cmd)
                    need(value == "ARM", f"{b} {cmd} {value}")
                steady = (
                    phase == 3
                    and hasattr(spec, "wait_stream")
                    and spec.wait_stream(case)
                )
                if not steady:
                    time.sleep(0.011)
                for b, p in ports.items():
                    if steady:
                        report.setdefault("load", {})[b] = fields(
                            ask(p, "load"), name + " " + b
                        )
                        save()
                    report["stats"][b] = fields(ask(p, "stats"), name + " " + b)
                    if steady:
                        report["stats"][b]["load"] = report["load"][b]
                save()
                try:
                    spec.check_stats(case, phase, report["stats"])
                except ValueError as exc:
                    meta["rejection"] = str(exc)
                    count = phase + 1
                    break
                if case[0] == "I":
                    meta["bias"] = pull_test(ports, case)
                elif case[0] == "G":
                    report["parked"] = pins(ports)
            finally:
                for p in ports.values():
                    p.write(b"!")
                for b, p in ports.items():
                    need(p.read_until(size=90) == b"IDLE\n", b + " release")
                save()
            report["idle"] = pins(ports, sio=True)
            save()
        if case[0] != "I" and "rejection" not in meta:
            for b, p in ports.items():
                need(
                    ask(p, "D") == "REJECT" and ask(p, command(case, 0, b)) == "REJECT",
                    "replay accepted",
                )
            meta["replaysRejected"] = True
            save()
    raw = {}
    for i, b in enumerate(ABC, 1):
        gate()
        with g.target.Route(d, fd, 20, i).owned() as r:
            r.call(f"dump_image {dest/b} {addr:#x} {count*REC}")
        raw[b] = (dest / b).read_bytes()
    need("rejection" not in meta, meta.get("rejection"))
    verdict = []
    for phase in range(count):
        records = {b: buf[phase * REC : (phase + 1) * REC] for b, buf in raw.items()}
        verdict.append(
            spec.phase_result(case, phase, meta["phases"][phase]["stats"], records)
        )
    (dest / "summary.json").write_text(json.dumps(verdict, indent=2) + "\n")
    print(
        g.utc(),
        case,
        "pass",
        [
            (b, f.get("enabled", f.get("groups")))
            for b, f in verdict[-1]["boards"].items()
        ],
        flush=True,
    )


def handback(g, d, fd, touched):
    signal.signal(signal.SIGTERM, signal.SIG_IGN)
    signal.signal(signal.SIGINT, signal.SIG_IGN)
    g.cleaning = True
    failures = []
    try:
        for i in reversed(touched):
            try:
                with g.target.Route(d, fd, 15, i).owned() as r:
                    r.call("halt; " + g.target.WATCHDOG)
            except Exception as e:
                failures.append(str(e))
        if touched:
            time.sleep(4.5)
            g.inspect(d, fd)
            with tempfile.TemporaryDirectory() as tmp:
                for i, b in enumerate(ABC, 1):
                    path = Path(tmp) / b
                    with g.target.Route(d, fd, 12, i).owned() as r:
                        r.call(f"dump_image {path} 0x40014020 48")
                    data = path.read_bytes()
                    need(
                        len(data) == 48
                        and not any(data[j] & 32 for j in range(1, 48, 8)),
                        "GP4..9 enabled",
                    )
                    print(g.utc(), b, "GP4..9 OE clear")
    finally:
        with g.Control(d, 2) as c:
            g.idle(c)
    need(not failures, failures)


def main(mode, spec=DEFAULT):
    live(spec)
    binary, uid, addr = image(spec)
    tests = {
        "split": spec.SPLIT,
        "isolated": QUALIFY,
        "bounded": spec.SPLIT + QUALIFY + spec.SHARED,
    }[mode]
    base = LABS / "usb-descriptors/r29"
    need(
        hashlib.sha256((base / "guard.py").read_bytes()).hexdigest()
        == "d3775761459a367de1e3a87e381995e226c1dcde88961c5392827278280f92d4",
        "guard changed",
    )
    sys.path.insert(0, str(base))
    import guard as g

    def abort(*_):
        raise InterruptedError("stop")

    signal.signal(signal.SIGTERM, abort)
    folder = Path(tempfile.mkdtemp(prefix=mode + "-", dir=spec.OUT))
    print(folder, spec.IMAGE, flush=True)
    with g.lock(g.PROBE) as fd:
        d = g.choose(g.link.discover(), g.PROBE)
        g.exclusive(d)
        print(g.utc(), d, "exclusive")
        with g.Control(d, 2) as c:
            g.idle(c)
            for msg in ("STATUS", "INFO", "VERSION", "PINS 1", "PINS 2", "PINS 3"):
                print(c.ask(msg))
        touched = []
        try:
            g.inspect(d, fd)
            for i in (3, 2, 1):
                live(spec)
                touched.append(i)
                g.launch(d, fd, i, binary, uid)
            for case in tests:
                run(g, d, fd, folder, case, addr, spec)
            with g.Control(d, 2) as c:
                g.idle(c)
        finally:
            handback(g, d, fd, touched)
    print(g.utc(), "silent release verified")


if __name__ == "__main__":
    if (
        len(sys.argv) == 4
        and sys.argv[1:3] == ["--assigned", CLAIM]
        and sys.argv[3] in ("split", "isolated", "bounded")
    ):
        main(sys.argv[3])
    else:
        print("Offline", image()[2], SPLIT, QUALIFY, SHARED)
