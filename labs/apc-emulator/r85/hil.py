"""Supervised R85 only, after independently verifying C power. No HTTP bridge."""

import hashlib
import json
import os
from pathlib import Path
import signal
import struct
import subprocess
import sys
import tempfile
import time
from contextlib import contextmanager
from cases import OUT, ROOT, verify, generate

sys.path.insert(0, str(ROOT / "hardware"))
import fixture as f
import camera as cam
from camera import np

STOP = Path("/tmp/minimidi-watch-20261219/STOP")
FW = OUT / "pico"
DIGEST = "f68d509a15e30b3a2462e2d69280b5ba81d6057bca12184355f8ddd87ff27e43"


def stop():
    if os.path.lexists(STOP) or (OUT / "stop").exists():
        raise InterruptedError("Stop requested")


def gate():
    stop()
    claim = os.environ["R85_CLAIM"]
    states = subprocess.check_output([sys.executable, f.LEDGER, "status"], text=True)
    f.check(
        claim and f"Active R85 by apc-emulator ({claim})" in states.splitlines(),
        "Claim inactive",
    )
    f.check(
        os.environ.get("R85_POWER") == f.UID, "Verify live C power before slot access"
    )
    f.check(
        json.loads((f.target.STATE / (f.PROBE + ".slots.json")).read_text())["3"]
        == f.UID,
        "Wrong slot",
    )
    f.check(
        hashlib.sha256(f.SILENT.read_bytes()).hexdigest()
        == "a24b2616d51f8cf846436988ab9f45d086dbec57036b73c0a6ae242bef622c30",
        "Return image",
    )
    f.check(
        hashlib.sha256((FW / "hub_program.bin").read_bytes()).hexdigest() == DIGEST,
        "Unreviewed program",
    )
    syms = subprocess.check_output(
        ["arm-none-eabi-nm", FW / "hub_program.elf"], text=True
    )
    f.check(
        "watchdog_enable" in syms
        and not any(
            k in syms
            for k in (
                "i2s_",
                "flash_range",
                "spi_init",
                "pio_sm_",
                "tuh_msc_",
                "tuh_audio_",
            )
        ),
        "Unexpected peripheral",
    )
    for proc in Path("/proc").glob("[0-9]*/cmdline"):
        try:
            args = proc.read_bytes().split(b"\0")
        except OSError:
            continue
        f.check(
            b"--operator" not in args or not any(a.endswith(b"serve.py") for a in args),
            "Operator active",
        )


def idle(d):
    with f.Control(d, 2) as c:
        f.idle(c)
        for q in [
            "INFO",
            "VERSION",
            "STATUS",
            "PINS 3",
            "DIAG 1",
            "DIAG 2",
            "DIAG 3",
            "DIAG",
        ]:
            line = c.ask(q)
            f.log(line)
        g = f.fields(line)
        f.check(
            g["oe"] == g["pulls"] == "00000000" and g["pio0"] == g["pio1"] == "0",
            "Probe active",
        )


def check_return(d, fd):
    f.verify(d, fd)
    with tempfile.TemporaryDirectory() as tmp, f.target.Route(
        d, fd, 15, 3
    ).owned() as r:
        r.call(
            f"dump_image {tmp}/io 0x40014010 168; dump_image {tmp}/pio1 0x50300000 4"
        )
        status = struct.unpack("<42I", Path(tmp, "io").read_bytes())[::2]
        f.check(not any(s & 8192 for s in status), "GP2-22 driven")
        f.check(
            not int.from_bytes(Path(tmp, "pio1").read_bytes(), "little") & 15,
            "PIO1 active",
        )
    f.log("GP2-22 released, PIO1 idle")
    idle(d)


def sleep_until(t):
    while time.time() < t:
        stop()
        time.sleep(0.04)


@contextmanager
def session():
    gate()
    f.target.ocd_args = f.adapter
    d = f.choose(f.discover(), f.PROBE)
    f.log(d)
    with f.lock(f.PROBE) as fd:
        idle(d)
        check_return(d, fd)
        stop()
        reset = False
        try:
            f.start_ram(d, fd, 3, directory=FW, handover=True)
            sleep_until(time.time() + 3.7)
            with f.Control(d, 2) as c:
                f.idle(c)
                with f.bridge(d, c, 3) as port:
                    port.timeout = 1
                    f.check(
                        f.request(port, "build") == "R85 C " + f.UID, "Program identity"
                    )
                    for _ in range(15):
                        stop()
                        line = f.request(port, "who")
                        f.log(line)
                        f.check(
                            line.startswith("R20 C " + f.UID + " "), "Bridge identity"
                        )
                        if "09e8:004e" in line:
                            break
                        time.sleep(0.42)
                    f.check("09e8:004e" in line, "APC missing")
                    try:
                        f.check(f.request(port, "off") == "OK", "Clear")
                        f.check(f.request(port, "listen") == "OK", "Input endpoints")
                        f.log("Listening", f.request(port, "who"))
                        yield port
                    finally:
                        f.log("final clear", f.request(port, "off"))
                        f.log("final counters", f.request(port, "who"))
                        reset = f.request(port, "return") == "BYE"
        finally:
            if not reset:
                with f.target.Route(d, fd, 15, 3).owned() as r:
                    r.call("halt; " + f.target.WATCHDOG)
            time.sleep(4)
            check_return(d, fd)
    f.log("Lock released. R85 silent.")


def frames(ack):
    # The first padOff test still showed a stale position after 1.4 seconds.
    previous = ack
    for delay in (2.18, 2.88):
        deadline = max(ack + delay, previous + 0.25)
        sleep_until(deadline)
        previous, age, pixels = cam.fresh(deadline)
        yield previous, age, pixels


def spot(image, base, white):
    # Centre of the isolated red (or white button) change. Retain numerical
    # comparisons only. Treat border effects separately in the analysis.
    diff = image - base
    strength = (
        diff.max(axis=2)
        if white
        else diff[:, :, 0] - 0.30 * (diff[:, :, 1] + diff[:, :, 2])
    )
    hot = np.maximum(strength - 60, 0)
    y, x = np.nonzero(hot)
    if not len(x):
        return [0, 0, 0, 0]
    px, py = np.average(x, weights=hot[y, x]), np.average(y, weights=hot[y, x])
    mask = (x - px) ** 2 + (y - py) ** 2 < 32**2
    if mask.sum() > 10:
        px, py = (np.average(k[mask], weights=hot[y[mask], x[mask]]) for k in [x, y])
    return [int(round(px)), int(round(py)), int(mask.sum()), int(strength.max())]


class Vision:
    def __init__(self):
        self.centres = {}
        self.base = self.prev = None
        self.log = []

    def record(self, label, ack, probe=None):
        pair = []
        for stamp, age, frame in frames(ack):
            if self.base is None:
                self.base = frame
            row = dict(stamp=round(stamp * 1000), age=age)
            if probe is not None:
                row["spot"] = spot(frame, self.base, probe >= 40)
                row["maxima"] = cam.peaks(frame, self.base)[:3]
            else:
                diff = frame - self.base

                def level(x, y):
                    region = diff[max(y - 6, 0) : y + 7, max(x - 6, 0) : x + 7]
                    return int(round(region.mean(axis=(0, 1)).max()))

                row["levels"] = [level(x, y) for x, y in self.centres.values()]
                if self.prev is not None:
                    row["changed"] = int(
                        np.abs(frame - self.prev)
                        .reshape(60, 8, 80, 8, 3)
                        .mean(axis=(1, 3))
                        .max()
                    )
                row["peak"] = int(diff.reshape(60, 8, 80, 8, 3).mean(axis=(1, 3)).max())
            pair.append(row)
        if probe is not None:
            self.centres[probe] = pair[1]["spot"][:2]
        entry = dict(name=label, ack=round(ack * 1000), frames=pair)
        self.prev = frame
        self.log.append(entry)
        with (OUT / "optical.jsonl").open("a") as file:
            print(json.dumps(entry), file=file)
        f.log("R85 camera", label, [p.get("spot", p.get("peak")) for p in pair])

    def walk(self, port):
        self.record("dark", time.time())
        previous = None
        # Start with corners, then walk the remaining notes.
        for n in (
            [7, 39, 0, 32]
            + [i for i in range(40) if i not in (7, 39, 0, 32)]
            + [64, 65]
        ):
            stop()
            updates = (
                []
                if previous is None
                else [(150 if previous < 40 else 144, previous, 0)]
            )
            updates.append((150, n, 5) if n < 40 else (144, n, 1))
            self.record("lamp-" + str(n), f.lights(port, updates), n)
            previous = n
        f.check(f.request(port, "off") == "OK", "Clear")
        self.record("blank", time.time())


def replay(port, cases, vision):
    stamps = []
    start = f.fields(f.request(port, "who"))
    with (OUT / "measured.jsonl").open("w") as file:
        for i, c in enumerate(cases):
            if i % 10 == 0:
                f.log("R85", i, c["id"], f.request(port, "who"))
            for j, e in enumerate(c["events"]):
                stop()
                port.write((e["cmd"] + "\n").encode())
                reply = port.read_until(size=640)
                ack = time.time()
                f.check(
                    reply.endswith(b"\n") and not reply.startswith(b"ERR"),
                    str(reply[:60]),
                )
                us, text = reply[:-1].decode().split(" ", 1)
                f.check(
                    text == e["expected"],
                    f"{c['id']} #{j} mismatch {text[:95]} vs {e['expected'][:95]}",
                )
                print(json.dumps([round(ack * 1000), int(us), text]), file=file)
                stamps.append(len(text.split("|")[-1]) // 6)
                if vision and "photo" in e:
                    vision.record(e["photo"], ack)
    end = f.fields(f.request(port, "who"))
    f.log("R85 USB", sum(stamps), "MIDI writes", len(stamps), "commands", start, end)
    f.check(int(end["tx"]) - int(start["tx"]) == sum(stamps), "Gap in completed output")
    f.check(
        end["fail"] == end["over"] == end["err"] == "0" and end["in"] == "1",
        "USB failure",
    )
    if vision:
        f.check(f.request(port, "off") == "OK", "Clear")
        vision.record("end", time.time())
    f.log("R85 independent live MIDI IN count", f.fields(f.request(port, "who"))["rx"])


if __name__ == "__main__":
    if sys.argv[1:] not in (["--pilot"], ["--run"]):
        raise SystemExit("Specify --pilot or --run")

    def interrupted(*args):
        signal.signal(signal.SIGTERM, signal.SIG_DFL)
        raise InterruptedError("SIGTERM")

    signal.signal(signal.SIGTERM, interrupted)
    cases = verify(generate())
    with session() as port:
        if sys.argv[1:] == ["--run"]:
            (OUT / "optical.jsonl").write_text("")
            vision = Vision()
            vision.walk(port)
            replay(port, cases, vision)
        elif sys.argv[1:] == ["--pilot"]:
            replay(port, [cases[0], cases[-8], cases[-1]], None)
        else:
            raise ValueError("Specify --pilot or --run")
