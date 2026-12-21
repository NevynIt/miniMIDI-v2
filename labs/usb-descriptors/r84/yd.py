"""Supervised slot A only. Uses the commissioned R02 and Probe Hub checks.
Slot checks from R83 b46577500cb9 after DSP-VM R82 7ce0ac1a04ee. Never flash or select B/C.
"""

import datetime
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

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT.parent / "audio-buffers/host"))
import rig as r
import link

BUILD = ROOT / "build/r84"
STOP = Path("/tmp/minimidi-watch-20261219/STOP")
LEDGER = "/workspace/miniMIDI-v2/labs/orchestration/rounds/rounds.py"
CLAIM = "d79fe9b8969d"
UID = "5044187888936B1C"
check = r.check


def now():
    return datetime.datetime.now(datetime.UTC).strftime("%Y-%m-%dT%H:%M:%SZ")


def live():
    if (
        os.path.lexists(STOP)
        or os.path.lexists(BUILD / "ABORT")
        or any(Path("/tmp").glob("minimidi*/STOP"))
    ):
        raise InterruptedError("STOP")


def guard():
    live()
    status = subprocess.check_output(
        ["python3", LEDGER, "status"], text=True
    ).splitlines()
    check(f"Active R84 by usb-descriptors ({CLAIM})" in status, "assignment changed")
    check(any(row.startswith("R83 done ") for row in status), "R83 not closed")
    for row in status:
        if row.startswith("Active ") and not row.startswith("Active R84 "):
            other = subprocess.check_output(
                ["python3", LEDGER, "show", row.split()[1]], text=True
            )
            check("Resources offline" in other, "Other bench assignment")
    check(not (link.SYS / "5-1").exists(), "Unexpected USB on native port")
    check(r.BOARDS[1] == ("A", 0, UID, (26, 27, 28, 29)), "slot A wiring")
    check(r.PROBE == "E6625887D3712437", "probe identity")
    check(
        json.loads(r.REGISTRY.read_text())
        == {str(i): b[2] for i, b in r.BOARDS.items()},
        "slot registry",
    )
    # Same static-service exception as R22. Fail closed on any open probe handle.
    listeners = {
        f"socket:[{line.split()[9]}]"
        for path in ("/proc/net/tcp", "/proc/net/tcp6")
        for line in Path(path).read_text().splitlines()[1:]
        if line.split()[1].endswith(":1FB1") and line.split()[3] == "0A"
    }
    for proc in Path("/proc").glob("[0-9]*"):
        try:
            args = (proc / "cmdline").read_bytes().split(bytes(1))
            check(
                b"--operator" not in args
                and not any(
                    os.path.basename(x) in (b"openocd", b"picotool", b"tinyrig")
                    for x in args[:2]
                ),
                "Other operator",
            )
            for fd in (proc / "fd").glob("*"):
                try:
                    path = os.readlink(fd)
                except OSError:
                    continue
                if path in listeners:
                    check(
                        [v for v in args if v not in (b"-B", b"-u", b"-Bu")]
                        == [b"python3", b"tools/serve.py", b""]
                        and (proc / "cwd/tools/serve.py").read_bytes()
                        == (r.HUB / "tools/serve.py").read_bytes(),
                        "Operator on 8113",
                    )
                    listeners.remove(path)
                check(
                    not path.startswith(
                        ("/dev/lab-serial/ttyACM", "/dev/ttyACM", "/dev/bus/usb/003/")
                    ),
                    "USB client busy",
                )
        except (FileNotFoundError, ProcessLookupError, PermissionError):
            continue
    check(not listeners, "Unknown operator")
    live()
    d = r.choose(r.discover(), r.PROBE)
    check(d.path == "3-1" and d.bus == "3" and len(d.ports) == 4, "probe changed")
    print(now(), "Operator absent, registry matched", d, flush=True)
    return d


def idle(d):
    check(r.choose(r.discover(), r.PROBE) == d, "probe changed")
    with r.Control(d, 2) as c:
        r.pins(c)
        for q in ["STATUS", "INFO", "VERSION", "PINS 1", "DIAG 1"]:
            print(now(), c.ask(q))
        diag = r.fields(c.ask("DIAG"))
        check(all(diag[k] == "0" for k in ("faults", "dma")), "Probe faults or DMA")
        check(diag["pio0"] == diag["pio1"] == "0", "probe PIO active")
        check(diag["oe"] == diag["pulls"] == "00000000", "probe active")
        print(now(), "SWD deselected, bridges off, OE and pulls 0", flush=True)


def verify(d, fd):
    # Slot 1 UART must answer the two-way identity request before any SWD.
    # This depends on the confirmed reduced harness, A on its own PC USB power.
    r.verify(d, fd, 1, r.SILENT)
    with tempfile.TemporaryDirectory() as tmp, r.target.Route(
        d, fd, 10, 1
    ).owned() as route:
        route.call(f"dump_image {tmp}/io 0x40014010 168")
        pads = struct.unpack("<42I", Path(tmp, "io").read_bytes())[::2]
        check(not any(x & 8192 for x in pads), "GP2-22 driven")
    print(now(), "web-A-01604f693d9d GP2-22 released")
    idle(d)


APPROVED = "cb59c0908a6e9d51d4eedb7e565a16650ba20ac2d425abc09ee659b6a11f27f9"
native = link.SYS / "5-1"


def image():
    app = BUILD / "fw/lua_probe.uf2"
    check(
        hashlib.sha256(app.read_bytes()).hexdigest() == APPROVED, "Unreviewed firmware"
    )
    blob = r.target.target_image(app)
    check(
        blob == r.target.target_image(app.with_suffix(".elf"))
        and len(blob) <= 512 * 1024,
        "Wrong ELF or extent",
    )
    symbols = subprocess.check_output(
        ["arm-none-eabi-nm", app.with_suffix(".elf")], text=True
    )
    check(
        "watchdog_enable" in symbols
        and "tud_audio_tx_done_pre_load_cb" in symbols
        and not any(
            k in symbols
            for k in ("flash_range_", "spi_init", "pio_sm_", "tud_msc_", "i2s_")
        ),
        "Peripheral scope",
    )
    print(now(), "Reviewed", APPROVED, "padded bytes", len(blob))
    return blob


def span(route, n):
    with tempfile.TemporaryDirectory() as tmp:
        path = Path(tmp) / "data"
        route.call(f"dump_image {path} 0x10000000 {n}")
        data = path.read_bytes()
        check(len(data) == n, "Incomplete firmware read")
        return data


def install(route, blob, restore=False):
    check(r.target.job(route) == UID, "Wrong SWD UID")
    # Write boot sector last. Every job compares UID in the target agent
    # before programming and verifies the entire transfer on readback.
    for off in reversed(range(0, len(blob), 65536)):
        if not restore:
            live()
        r.target.job(route, UID, off, blob[off : off + 65536])
    check(span(route, len(blob)) == blob, "Full span mismatch")
    route.call(r.target.WATCHDOG)
    print(
        now(),
        "Restored" if restore else "Installed",
        UID,
        len(blob),
        "bytes verified",
        flush=True,
    )


def native_port(d):
    # A only. Never open a serial device based on a remembered tty number.
    for _ in range(100):
        live()
        if native.exists() and link.attr(native, "serial"):
            signature = [
                link.attr(native, x)
                for x in ("serial", "idVendor", "idProduct", "product")
            ]
            check(
                signature == [UID, "cafe", "4084", "miniMIDI Studio R84"],
                f"Native USB identity {signature}",
            )
            interfaces = [link.SYS / f"5-1:1.{i}" for i in range(4)]
            ports = list((interfaces[0] / "tty").glob("ttyACM*"))
            cards = list((interfaces[2] / "sound").glob("card[0-9]*"))
            classes = [link.attr(i, "bInterfaceClass") for i in interfaces]
            if len(ports) == 1 and len(cards) == 1:
                node = Path("/dev/lab-serial") / ports[0].name
                card = int(cards[0].name[4:])
                pcm = Path(f"/dev/snd/pcmC{card}D0c")
                if node.is_char_device() and pcm.is_char_device():
                    check(
                        str(node) not in d.ports
                        and classes == ["02", "0a", "01", "01"]
                        and int(link.attr(native, "bNumInterfaces")) == 4,
                        "Wrong interface map",
                    )
                    check(
                        not Path(f"/dev/snd/pcmC{card}D0p").exists(),
                        "Unexpected USB playback direction",
                    )
                    print(
                        now(),
                        "PC native",
                        native.name,
                        signature,
                        classes,
                        node,
                        pcm,
                        "capture only",
                        flush=True,
                    )
                    return node, card
        time.sleep(0.06)
    raise RuntimeError(
        f"No native CDC and capture on 5-1. Node present={native.exists()} ports={list((link.SYS/'5-1:1.0/tty').glob('*'))} sound={list((link.SYS/'5-1:1.2/sound').glob('*'))}"
    )


def hearts(route, delay=40):
    with tempfile.TemporaryDirectory() as name:
        a, b = Path(name) / "a", Path(name) / "b"
        route.call(
            f"dump_image {a} 0x4005800c 12; sleep {delay}; dump_image {b} 0x4005800c 12"
        )
        old, new = [struct.unpack("<3I", k.read_bytes()) for k in [a, b]]
        print(now(), "Core clocks", old, new, flush=True)
        return (
            old[0] == new[0]
            and old[0] >> 24 == 0x84
            and all(0 < (n - o) % 2**32 < 1000000 for o, n in zip(old[1:], new[1:]))
        )


def run(d, fd):
    from trial import test

    app = image()
    live()
    work = BUILD / ("run-" + now().replace(":", ""))
    work.mkdir(mode=0o700)
    original = None
    try:
        with r.target.Route(d, fd, 30, 1).owned() as route:
            before = span(route, len(app))
            check(before.startswith(r.payload(r.SILENT)), "Not original A")
            live()
            original = before
            print(
                now(),
                "A prior extent",
                len(original),
                hashlib.sha256(original).hexdigest(),
                flush=True,
            )
            install(route, app)
        node, card = native_port(d)
        # Allow PC-side configuration to settle. Check both core clocks
        # before opening any MIDI, audio or control clients.
        for _ in range(40):
            live()
            time.sleep(0.04)

        with tempfile.TemporaryDirectory() as tmp, r.target.Route(
            d, fd, 12, 1
        ).owned() as route:
            route.call(
                f"dump_image {tmp}/io 0x40014010 168; dump_image {tmp}/pio0 0x50200000 4; dump_image {tmp}/pio1 0x50300000 4"
            )
            check(hearts(route, 300), "Core heartbeat stopped")
            check(
                not any(
                    x & 8192
                    for x in struct.unpack("<42I", Path(tmp, "io").read_bytes())[::2]
                ),
                "GP2-22 driven",
            )
            check(
                all(
                    not int.from_bytes(Path(tmp, f"pio{i}").read_bytes(), "little") & 15
                    for i in (0, 1)
                ),
                "Active PIO",
            )
        print(
            now(), "GP2-22 released, PIO idle. USB verified before control", flush=True
        )
        idle(d)
        with r.Control(d, 2) as c:
            r.pins(c)
            with r.bridge(d, c, 1) as uart:
                test(work, live, uart, lambda: native_port(d), node, card)
    finally:
        signal.signal(signal.SIGTERM, signal.SIG_IGN)
        signal.signal(signal.SIGINT, signal.SIG_IGN)
        if original is not None:
            check(r.choose(r.discover(), r.PROBE) == d, "Probe changed")
            with r.target.Route(d, fd, 30, 1).owned() as route:
                try:
                    live()
                    hearts(route)
                except Exception as e:
                    print("Pre-restore", e)
                install(route, original, True)
            time.sleep(0.9)
            verify(d, fd)
            check(not native.exists(), "A still visible over PC USB")
            print(
                now(),
                "Restored original extent, native endpoint gone, silent release verified",
                flush=True,
            )


def main():
    check(
        len(sys.argv) == 3
        and sys.argv[1] == CLAIM
        and sys.argv[2] in ("check", "trial"),
        "R84 only",
    )
    live()
    with r.lock(r.PROBE) as fd:
        d = guard()
        idle(d)
        live()
        verify(d, fd)
        if sys.argv[2] == "trial":
            check(guard() == d, "probe changed")
            run(d, fd)
    print(now(), "Lock released")


if __name__ == "__main__":

    def interrupt(*args):
        raise InterruptedError("R84 interrupted")

    signal.signal(signal.SIGTERM, interrupt)
    signal.signal(signal.SIGINT, interrupt)
    main()
