"""Scope the existing Probe Hub tools to R29 and the commissioned shared rig."""

import os, json, subprocess, datetime, hashlib, time, sys, contextlib, struct
from pathlib import Path as P
import tempfile

here = P(__file__).resolve().parents[1] / "build/r29"
hub = P("/workspace/miniMIDI-v2/labs/probe-hub")
sys.path.insert(0, str(hub / "host"))
os.chdir(hub)
import link, target
from link import check, fields, Control, lock, choose
from bench import PROBE, BOARDS, PROFILE, WORKBENCH, bridge, inventory

stop = P("/tmp/minimidi-watch-20261219/STOP")


def utc():
    return datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")


cleaning = False


def gate():
    if cleaning:
        return
    if os.path.lexists(stop):
        raise InterruptedError("STOP")


class OnlyProbe:
    def glob(self, pattern):
        check(pattern == "[0-9]*-*", "unexpected search")
        return [link.SYS / "3-1"]

    def __truediv__(self, path):
        check(path.startswith("3-1:1."), "bad interface")
        return link.SYS / path


# Recheck all USB identities within the assigned path.
link.discover.__defaults__ = (OnlyProbe(),)
original = target.ocd_args


def adapter(sn, debug=False):
    check(sn == PROBE and not debug, "scope")
    a = original(sn, False)
    a[-1] = a[-1].replace("speed 3000", "speed 1000")
    return a + [
        "-c",
        "cmsis_dap_vid_pid 0x2e8a 0x000c; cmsis_dap_backend usb_bulk; adapter usb location 3-1",
    ]


target.ocd_args = adapter


def exclusive(d):
    gate()
    check(
        d.path == "3-1"
        and d.serial == "E6625887D3712437"
        and d.bus == "3"
        and len(d.ports) == 4,
        "Probe changed",
    )
    check(
        json.loads((link.STATE / (PROBE + ".slots.json")).read_text())
        == {str(i): b[2] for i, b in BOARDS.items()},
        "Registry mismatch",
    )
    check(BOARDS[3] == ("C", 1, "5044187858B16B0C", (6, 7, 4, 5)), "Wrong C")
    check(
        WORKBENCH == "01604f693d9d"
        and hashlib.sha256(
            P("artifacts/probe-hub-workbench.uf2").read_bytes()
        ).hexdigest()
        == "a24b2616d51f8cf846436988ab9f45d086dbec57036b73c0a6ae242bef622c30",
        "image changed",
    )
    paths = {*d.ports, "/dev/bus/usb/003/" + d.addr.zfill(3)}
    paths.update("/dev/" + P(x).name for x in d.ports)
    listeners = {
        f"socket:[{row.split()[9]}]"
        for path in ("/proc/net/tcp", "/proc/net/tcp6")
        for row in P(path).read_text().splitlines()[1:]
        if row.split()[1].endswith(":1FB1") and row.split()[3] == "0A"
    }
    for p in P("/proc").glob("[0-9]*"):
        if p.name == str(os.getpid()):
            continue
        try:
            args = (p / "cmdline").read_bytes().split(b"\0")
            check(
                b"--operator" not in args
                and not any(
                    os.path.basename(x) in (b"openocd", b"tinyrig") for x in args[:2]
                ),
                "Other operator " + p.name,
            )
            for fd in (p / "fd").glob("*"):
                try:
                    name = os.readlink(fd)
                except OSError:
                    continue
                check(name not in paths, "Probe busy PID " + p.name)
                if name in listeners:
                    check(
                        [v for v in args if v not in (b"-B", b"-u", b"-Bu")]
                        == [b"python3", b"tools/serve.py", b""]
                        and (p / "cwd/tools/serve.py").read_bytes()
                        == P(
                            "/workspace/labs/probe-hub/labs/probe-hub/tools/serve.py"
                        ).read_bytes(),
                        "Unexpected port 8113 operator",
                    )
                    listeners.remove(name)
        except (PermissionError, FileNotFoundError, ProcessLookupError):
            continue
    check(not listeners, "Operator status unknown")
    gate()


def idle(c):
    s = fields(c.ask("STATUS"))
    check(
        all(s[k] == "0" for k in ("slot", "active", "queued", "pending")),
        "SWD not idle",
    )
    info = fields(c.ask("INFO"))
    check(
        info["profile"] == "bench"
        and info["serial"] == PROBE
        and info["board"] == "waveshare_rp2040_zero"
        and info["run"] == "0",
        "Wrong probe",
    )
    check(fields(c.ask("VERSION"))["build"] == PROFILE, "Wrong build")
    for i, ident in BOARDS.items():
        pins = fields(c.ask(f"PINS {i}"))
        check(
            tuple(int(pins[k]) for k in ("swclk", "swdio", "tx", "rx")) == ident[3]
            and pins["run_enabled"] == "0"
            and pins["run"] == "255",
            "Wrong pins",
        )
        diag = fields(c.ask(f"DIAG {i}"))
        check(diag["enabled"] == "0", "UART busy")
        print("diag", i, diag)
    io = fields(c.ask("DIAG"))
    check(io["oe"] == io["pulls"] == "00000000", "Probe driven")
    print(utc(), "idle slot 0 bridges off epoch", s["epoch"], flush=True)


@contextlib.contextmanager
def session():
    gate()
    active = [
        l
        for l in subprocess.check_output(
            ["python3", "../orchestration/rounds/rounds.py", "status"], text=True
        ).splitlines()
        if l.startswith("Active ")
    ]
    ours = "Active R29 by usb-descriptors (f35cc129ed11)"
    check(
        ours in active and set(active) <= {ours, "Active R17 by dsp-vm (4a914819d2a9)"},
        "Bench allocation changed",
    )
    with lock(PROBE) as fd:
        d = choose(link.discover(), PROBE)
        exclusive(d)
        print(utc(), "exclusive, operator absent, registry correct", d, flush=True)
        with Control(d, 1) as c:
            idle(c)
        try:
            gate()
            yield d, fd
        finally:
            with Control(d, 1) as c:
                idle(c)
    print(utc(), "released", flush=True)


def verify(d, fd, i, folder):
    gate()
    folder = folder / str(i)
    folder.mkdir()
    f = P("artifacts/probe-hub-workbench.uf2")
    image = target.target_image(f)
    check(
        image == target.target_image(f.with_suffix(".elf")) and len(image) == 49152,
        "Wrong app",
    )

    def data(name):
        return (folder / name).read_bytes()

    def dump(name, addr, n):
        return f"dump_image {folder/name} {addr:#x} {n}"

    def witness(name):
        magic, boot, beat, rx, tx, last, err, reason, uid, tag = struct.unpack(
            "<8I8s48s", data(name)
        )
        tag = tag.split(b"\0")[0]
        print(
            utc(),
            name,
            hex(magic),
            uid.hex().upper(),
            tag,
            "boot",
            boot,
            "beat",
            beat,
            "rx",
            rx,
            "tx",
            tx,
            "errors",
            err,
        )
        check(
            magic == 0x48554231
            and uid.hex().upper() == BOARDS[i][2]
            and tag == ("web-" + BOARDS[i][0] + "-01604f693d9d").encode(),
            "Board identity mismatch",
        )
        return boot, beat

    with target.Route(d, fd, 10, i).owned() as r:
        gate()
        log = r.call(
            "; ".join(
                [
                    dump("start", 0x20040000, 88),
                    "sleep 100",
                    dump("second", 0x20040000, 88),
                    dump("app", 0x10000000, len(image)),
                    dump("pins", 0x40014090, 24),
                    dump("pio", 0x50200000, 4),
                    dump("tdm", 0x50300000, 4),
                ]
            )
        )
        (folder / "openocd").write_text(log)
        a, b = witness("start"), witness("second")
        check(data("app") == image, "Image mismatch")
        check(
            all((p & 0x2000) == 0 for p in struct.unpack("<6I", data("pins"))[::2]),
            "GP18-20 active",
        )
        check(
            all(not int.from_bytes(data(k), "little") & 15 for k in ("pio", "tdm")),
            "PIO active",
        )
        print("49152 flash bytes match, GP18-20 and PIO idle. Heartbeat moved:", a != b)
        gate()
        check(a[0] == b[0] and a[1] != b[1], "Heartbeat failed")
        if i != 3:
            return
        cmds = [
            dump("tree", 0x200008D0, 10340),
            dump("addr", 0x20004D24, 2),
            dump("bus", 0x20003634, 3168),
            dump("retry", 0x20004B50, 8),
            dump("removed", 0x200008CC, 4),
            "sleep 100",
            dump("end", 0x20040000, 88),
            dump("bus2", 0x20003634, 3168),
            dump("addr2", 0x20004D24, 2),
        ]
        (folder / "openocd2").write_text(r.call("; ".join(cmds)))
    z = witness("end")
    check(a[0] == b[0] == z[0], "Unexpected boot change")
    addr, running = data("addr")
    print(
        utc(),
        "address",
        addr,
        "host running flag",
        running,
        "retries",
        struct.unpack("<II", data("retry")),
        "removals",
        int.from_bytes(data("removed"), "little"),
    )
    mounted = {}
    for i in range(1, 10):
        v, p, l, port, parent, configs, mounts = struct.unpack_from(
            "<HHHBBBB", data("tree"), 1034 * i
        )

        def entry(fn):
            st = 352 * (i - 1)
            return (
                *struct.unpack_from("<HH", data(fn), st + 10),
                data(fn)[st + 20] & 7,
            )

        x, y, flags = entry("bus")
        check(
            entry("bus") == entry("bus2") and data("addr") == data("addr2"),
            "unstable mounts",
        )
        if v or x or flags:
            print(
                i,
                hex(v),
                hex(p),
                "len",
                l,
                "port",
                port,
                "parent",
                parent,
                "configs",
                configs,
                "mounts",
                mounts,
                "TinyUSB",
                hex(x),
                hex(y),
                "flags",
                flags,
            )
        if flags & 4:
            check(flags & 2 and (v, p) == (x, y), "inconsistent USB state")
            mounted[i] = (v, p)
    moving = a[1] != b[1] and b[1] != z[1]
    apc = bool(addr and mounted.get(addr) == (0x09E8, 0x004E))
    print(
        "MOVING",
        moving,
        "APC flagged",
        apc,
        "Counts",
        *[
            list(mounted.values()).count(pair)
            for pair in (
                (0xBDA, 0x5411),
                (0x1F, 0xB21),
                (0xCAFE, 0x4052),
                (0x9E8, 0x4E),
                (0x8644, 0x800B),
            )
        ],
    )
    check(
        moving
        and apc
        and running
        and len(mounted) == 6
        and list(mounted.values()).count((0xBDA, 0x5411)) == 2
        and all(
            pair in mounted.values()
            for pair in [(0x1F, 0xB21), (0xCAFE, 0x4052), (0x8644, 0x800B)]
        ),
        "Incomplete live USB inventory",
    )


def identity(d, c, i):
    b = BOARDS[i]
    with bridge(d, c, i) as port:
        port.write(b"?")
        row = target.parse_role(d, i, port.read_until(size=80))
        check(row == f"slot={i} role={b[0]} id={b[1]} uid={b[2]}", "Unexpected slot")
        print(utc(), row)


def inspect(d, fd):
    with tempfile.TemporaryDirectory() as folder:
        for i in BOARDS:
            gate()
            with Control(d, 2) as c:
                identity(d, c, i)
            verify(d, fd, i, P(folder))
    with Control(d, 2) as c:
        idle(c)
        with bridge(d, c, 3) as port:
            row = {}
            inventory(port, row, "devices")
            print(utc(), row)
            check(
                row["devices"] == dict(hubs=2, audio=1, studio=1, apc=1),
                "Unexpected inventory",
            )
    check(not (link.SYS / "5-1").exists(), "A still connected as a device")


# Adapted from the verified R23 SRAM handoff (Stack Boot bc17b94139ff).
def launch(d, fd, i, blob, uid):
    gate()
    expected = BOARDS[i][2]
    with tempfile.TemporaryDirectory() as name, target.Route(
        d, fd, 15, i
    ).owned() as route:
        # Empty job reads the silicon's flash UID and halts. No payload, no writes to flash.
        check(target.job(route) == expected, "SWD UID mismatch")
        tmp = P(name)
        (tmp / "ram").write_bytes(blob)
        (tmp / "uid").write_bytes(expected.encode() + b"\0")
        route.call(
            f"load_image {tmp}/ram 0x20000000 bin; dump_image {tmp}/read 0x20000000 {len(blob)}"
        )
        check((tmp / "read").read_bytes() == blob, "SRAM comparison failed")
        # Workbench and the SRAM image both install an SDK stack guard.
        # The SDK breaks on entry with the old guard still enabled. Return
        # core 0's MPU to reset state at the handoff, then verify the new one.
        route.call(f"dump_image {tmp}/before 0xe000ed94 4")
        before = int.from_bytes((tmp / "before").read_bytes(), "little")
        print("Previous MPU control", before)
        check(before in (0, 5), "Unexpected MPU configuration")
        gate()
        route.call(
            f"load_image {tmp}/uid {uid:#x} bin; mww 0xe000e010 0; mww 0xe000e180 0xffffffff; "
            "mww 0xe000e280 0xffffffff; mww 0xe000ed94 0; reg control 0; reg xpsr 0x01000000; reg primask 0; resume 0x20000000"
        )
        time.sleep(0.15)
        route.call(
            f"dump_image {tmp}/after 0xe000ed94 4; dump_image {tmp}/io 0x40014090 24"
        )
        check(
            int.from_bytes((tmp / "after").read_bytes(), "little") == 5,
            "New guard not enabled",
        )
        check(
            not any(
                p & 0x2000 for p in struct.unpack("<6I", (tmp / "io").read_bytes())[::2]
            ),
            "Unexpected pin output",
        )
        print("UID, SRAM, new MPU guard and idle GP18-20 verified", i, expected)


def binary(digest):
    f = here / "fw/hub_program.bin"
    blob = f.read_bytes()
    check(
        hashlib.sha256(blob).hexdigest() == digest, "Review this image before running"
    )
    nm = subprocess.check_output(
        ["arm-none-eabi-nm", "-S", f.with_suffix(".elf")], text=True
    ).splitlines()
    symbols = {a[-1]: int(a[0], 16) for a in map(str.split, nm) if len(a) > 2}
    uid = symbols["r29_uid"]
    check(
        0x20000000 + len(blob)
        <= uid
        < uid + 17
        <= symbols["__bss_start__"]
        < symbols["__bss_end__"]
        <= symbols["__StackBottom"]
        == 0x20040000
        and symbols["__StackTop"] == 0x20042000,
        "SRAM range",
    )
    print("SRAM only", digest, len(blob), hex(uid), hex(symbols["__bss_end__"]))
    return blob, uid


if __name__ == "__main__":
    with session() as (d, fd):
        inspect(d, fd)
