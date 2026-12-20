"""One assigned, time-limited, silent take. Run only on the commissioned rig."""

import contextlib, json, os, signal, sys, tempfile, threading, time
from pathlib import Path
import serial
import guard as g
from guard import check, gate, utc, Control, BOARDS, bridge

now = time.monotonic
camera = Path("/reference/.webcam/latest.jpg")


def wait(until):
    while now() < until:
        gate()
        time.sleep(max(0, min(0.04, until - now())))


def snapshots(folder, name, start):
    # Reopen the host's read-only camera file. Never use a USB camera API.
    last = camera.stat().st_mtime_ns
    for step in (1, 2):
        limit = now() + 1.6
        while camera.stat().st_mtime_ns <= last and now() < limit:
            wait(now() + 0.08)
        with camera.open("rb") as f:
            s = os.fstat(f.fileno())
            age = time.time() - s.st_mtime
            check(
                0 <= age < 4 and s.st_mtime_ns > last and s.st_size > 0,
                "Inconclusive camera",
            )
            last = s.st_mtime_ns
            (folder / f"{name}-{step}.jpg").write_bytes(f.read())
            print(
                utc(),
                "frame",
                name,
                step,
                last,
                round(age, 3),
                "elapsed",
                round(now() - start, 3),
            )


def ask(d, c, i, cmd):
    gate()
    with bridge(d, c, i) as p:
        p.timeout = 1
        p.write(cmd.encode() + (b"" if len(cmd) == 1 else b"\n"))
        raw = p.read_until(size=550)
        print(utc(), i, cmd, repr(raw))
        check(raw.endswith(b"\n"), "UART failed")
        return raw.decode().strip()


def recorder():
    # The only reader is A's UID-matched CDC device on the commissioned PC port.
    root = g.link.SYS
    unit = root / "5-1"
    iface = root / "5-1:1.0"
    for _ in range(90):
        gate()
        names = list(iface.glob("tty/ttyACM*"))
        if len(names) == 1 and (Path("/dev/lab-serial") / names[0].name).exists():
            break
        wait(now() + 0.07)
    attrs = [
        g.link.attr(unit, k) for k in ("idVendor", "idProduct", "serial", "product")
    ]
    print(utc(), "recorder", attrs, names)
    check(
        attrs == ["cafe", "4029", BOARDS[1][2], "R29 private take"]
        and len(names) == 1
        and g.link.attr(iface, "bInterfaceClass") == "02"
        and g.link.attr(root / "5-1:1.1", "bInterfaceClass") == "0a",
        "Recorder identity",
    )
    path = Path("/dev/lab-serial") / names[0].name
    dev = path.stat().st_rdev
    check(
        g.link.attr(names[0], "dev") == f"{os.major(dev)}:{os.minor(dev)}",
        "CDC path changed",
    )
    return serial.Serial(str(path), 115200, timeout=0.035, exclusive=True)


@contextlib.contextmanager
def record(dest):
    with recorder() as port:
        quit = threading.Event()
        failed = []

        def read():
            try:
                with dest.open("xb") as f:
                    while not quit.is_set() and not os.path.lexists(g.stop):
                        f.write(port.read(4096))
            except Exception as e:
                failed.append(e)

        worker = threading.Thread(target=read, daemon=True)
        worker.start()
        try:
            yield
        finally:
            quit.set()
            worker.join(1)
            check(not worker.is_alive() and not failed, "Recording interrupted")


def take(d, folder, seconds):
    with record(folder / "take"):
        perform(d, folder, seconds)
    size = (folder / "take").stat().st_size
    print(utc(), "Private take size", size)
    check(size == seconds * 1500 * 72, "Capture length")


def perform(d, folder, seconds):
    with Control(d, 2) as c:
        for i, b in BOARDS.items():
            g.identity(d, c, i)
            check(
                ask(d, c, i, "info") == f"R29 idle {b[0]} {b[2]} hz=120000000",
                "Running image mismatch",
            )
            ports = ask(d, c, i, "ports")
            check(
                ports.startswith("PORTS ready=1 ")
                and (i != 3 or ("gone=0 " in ports and "table=11112" in ports)),
                "USB unready",
            )
        snapshots(folder, "blank", now())
        for i in (2, 3, 1):
            check(ask(d, c, i, "arm" + str(seconds)) == "ARM", "Arm failed")
        start = now()
        print(utc(), "running", seconds)
        g.idle(c)
    actions = []

    def use(i, cmd):
        with Control(d, 2) as c:
            response = ask(d, c, i, cmd).split()
            check(
                response[0] == cmd + BOARDS[i][0] and len(response) == 5,
                "Controller snapshot",
            )
            slot, cues, phase, request = map(int, response[1:])
            actions.append([response[0], slot, cues, phase, request])
            return actions[-1]

    wait(start + 1.6)
    snapshots(folder, "zero", start)
    wait(start + (3.2 if seconds == 12 else 8.3))
    edit = use(2, "e")
    check(edit[4] == 1, "Edit not accepted")
    with Control(d, 2) as c:
        g.idle(c)
    print(utc(), "Controller B disconnected, all bridges OFF", round(now() - start, 4))
    if seconds == 120:
        for name, at in [
            ("two", 6.2 + 17.61),
            ("five", 11 + 17.61),
            ("seven", 15 + 17.61),
            ("repeat", 37.7),
        ]:
            wait(start + at)
            snapshots(folder, name, start)
    wait(start + (7.6 if seconds == 12 else 70.2))
    print(utc(), "Rejoin C", round(now() - start, 4))
    joined = use(3, "v")
    check(joined[1] > edit[1] and joined[2] > edit[2] and joined[3] == 1, "State lost")
    undo = use(3, "u")
    check(undo[4] == 2, "Undo not accepted")
    wait(start + (9.5 if seconds == 12 else 73.2))
    restored = use(3, "v")
    check(restored[3] == 2 and restored[2] > joined[2], "Undo missing")
    with Control(d, 2) as c:
        g.idle(c)
    wait(start + seconds + 0.35)
    reports = []
    with Control(d, 2) as c:
        for i in BOARDS:
            s = ask(d, c, i, "stats")
            check(s.startswith("R29 " + BOARDS[i][0] + " "), "Stats missing")
            reports.append({k: int(v) for k, v in g.fields(s).items()})
    result = dict(seconds=seconds, controls=actions, stats=reports)
    (folder / "result.json").write_text(json.dumps(result, indent=2))
    wait(start + seconds + 1.7)
    snapshots(folder, "clear", start)
    check(
        reports[2]["pad"] == -1 and reports[2]["txerr"] == 0, "Panel clear unconfirmed"
    )


def restore(d, fd, touched):
    g.cleaning = True
    signal.signal(signal.SIGTERM, signal.SIG_IGN)
    signal.signal(signal.SIGINT, signal.SIG_IGN)
    failures = []
    # Stop clocks first. Allow C to finish its pad-off transaction before
    # restarting the three original, pre-verified silent workbench images.
    for i in reversed(touched):
        try:
            with Control(d, 2) as c:
                check(ask(d, c, i, "!") == "IDLE", "IDLE missing")
        except Exception as e:
            print("Idle exception", i, e)
    time.sleep(0.2)
    for i in reversed(touched):
        try:
            with g.target.Route(d, fd, 10, i).owned() as route:
                route.call("halt; " + g.target.WATCHDOG)
        except Exception as e:
            failures.append(str(e))
    time.sleep(4.5)
    print(utc(), "Final checks")
    g.inspect(d, fd)
    check(not failures, str(failures))


def main():
    check(
        len(sys.argv) == 4
        and sys.argv[1] == "f35cc129ed11"
        and sys.argv[2] in ("12", "120"),
        "One assigned rehearsal or concert",
    )
    gate()
    os.umask(0o077)
    blob, uid = g.binary(sys.argv[3])
    folder = Path(tempfile.mkdtemp(prefix="r29-", dir="/dev/shm"))
    print("Private local", folder)
    with g.session() as (d, fd):
        g.inspect(d, fd)
        touched = []
        try:
            for i in (3, 2, 1):
                gate()
                touched.append(i)
                g.launch(d, fd, i, blob, uid)
            wait(now() + 1)
            take(d, folder, int(sys.argv[2]))
        finally:
            if touched:
                restore(d, fd, touched)


if __name__ == "__main__":

    def cancel(*args):
        raise InterruptedError("Cancelled")

    signal.signal(signal.SIGTERM, cancel)
    main()
