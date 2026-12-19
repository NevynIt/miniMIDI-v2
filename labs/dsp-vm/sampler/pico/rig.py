"""Local-only fixture on the assigned bench, A only. Adapted from R02 host/rig.py."""

from contextlib import contextmanager
import signal
import hashlib, json, os, struct, subprocess, sys, tempfile, time
from pathlib import Path

DSP = Path(__file__).resolve().parents[2]
HUB = DSP.parent / "probe-hub"
BUILD = DSP / "build-sampler"
sys.path[:0] = [str(HUB / "host"), str(HUB / "experiments")]
from bench import BOARDS, PROBE, WORKBENCH, bridge
from link import Control, choose, discover, fields, lock, check
from run import status, slow, identity
import target

UID = BOARDS[1][2]
SILENT = HUB / "artifacts/probe-hub-workbench.uf2"
STOP = Path("/tmp/minimidi-r12.stop")


def adapter(sn, debug=False):
    return slow(sn, debug) + [
        "-c",
        "cmsis_dap_vid_pid 0x2e8a 0x000c; cmsis_dap_backend usb_bulk; adapter usb location 3-1",
    ]


target.ocd_args = adapter


def check_idle(c):
    status(c)
    check(fields(c.ask("INFO"))["profile"] == "bench", "Wrong profile")
    p = fields(c.ask("PINS 1"))
    check(
        tuple(int(p[k]) for k in ("swclk", "swdio", "tx", "rx")) == BOARDS[1][3]
        and p["run_enabled"] == "0",
        "Wrong pins",
    )


def verify(d, fd):
    with Control(d, 2) as c:
        check_idle(c)
        with bridge(d, c, 1) as uart:
            identity(d, 1, uart)
        print(c.ask("DIAG 1"))
    image = target.target_image(SILENT)
    with tempfile.TemporaryDirectory() as tmp, target.Route(d, fd, 20, 1).owned() as r:
        r.call(
            f"dump_image {tmp}/app 0x10000000 {len(image)}; dump_image {tmp}/io 0x40014090 24; "
            f"dump_image {tmp}/pio 0x50200000 4; dump_image {tmp}/tdm 0x50300000 4; "
            f"dump_image {tmp}/one 0x20040000 88; sleep 40; dump_image {tmp}/two 0x20040000 88"
        )
        check(Path(tmp, "app").read_bytes() == image, "Unexpected handback firmware")
        for pad in struct.unpack("<6I", Path(tmp, "io").read_bytes())[::2]:
            check(not pad & 0x2000, "Audio output enabled")
        for path in ("pio", "tdm"):
            check(not int.from_bytes(Path(tmp, path).read_bytes(), "little") & 15, "PIO active")
        beats = []
        for path in ("one", "two"):
            magic, _, beat, _, _, _, _, _, uid, tag = struct.unpack(
                "<8I8s48s", Path(tmp, path).read_bytes()
            )
            check(
                magic == 0x48554231
                and uid.hex().upper() == UID
                and tag.rstrip(b"\0") == f"web-A-{WORKBENCH}".encode(),
                "Unexpected running image",
            )
            beats.append(beat)
        check(beats[0] != beats[1], "Heartbeat stopped")
        print(
            "A",
            WORKBENCH,
            len(image),
            "flash bytes matched, audio and PIO idle. Heartbeats",
            *beats,
        )
    with Control(d, 2) as c:
        check_idle(c)
        print(c.ask("STATUS"), flush=True)


def request(uart, cmd):
    check(not STOP.exists(), "R12 stopped")
    data = cmd.encode()
    check(len(data) < 1000 and not any(n < 32 for n in data), "Invalid command")
    uart.write(data + b"\n")
    return receive(uart)


def receive(uart):
    data = uart.read_until(size=1024)
    check(data.endswith(b"\n"), "Timeout or truncated response: " + repr(data[:32]))
    line = data[:-1].decode()
    check(not line.startswith("ERR"), line)
    return line


def directory(port, path=""):
    line = request(port, "ls " + path)
    while not line.startswith("end "):
        check(line[:2] in ("D ", "F "), "Bad entry")
        kind, size, name = line.split(" ", 2)
        yield kind, int(size), name
        line = receive(port)
    check(line == "end 0", line)


def mount(port):
    line = request(port, "card")
    print(line.split(" cid=")[0], flush=True)
    check(line.startswith("mount=0 status=0 "), "Card unavailable")
    return line.split(" cid=")[1]


@contextmanager
def run(baseline=False, usb=False):
    def interrupted(*args):
        signal.signal(signal.SIGTERM, signal.SIG_DFL)
        raise InterruptedError("Stopping R12")

    signal.signal(signal.SIGTERM, interrupted)
    check(
        os.environ.get("R12_SLOT") == "A" and not STOP.exists(),
        "Requires a current, exclusive A assignment",
    )
    check(
        WORKBENCH == "01604f693d9d"
        and hashlib.sha256(SILENT.read_bytes()).hexdigest()
        == "a24b2616d51f8cf846436988ab9f45d086dbec57036b73c0a6ae242bef622c30",
        "Wrong return image",
    )
    check(
        json.loads((target.STATE / (PROBE + ".slots.json")).read_text()).get("1")
        == UID
        == "5044187888936B1C",
        "Unexpected registry",
    )
    for proc in Path("/proc").glob("[0-9]*/cmdline"):
        try:
            args = proc.read_bytes().split(b"\0")
        except OSError:
            continue
        check(
            b"--operator" not in args or not any(a.endswith(b"serve.py") for a in args),
            "Operator service active",
        )
    d = choose(discover(), PROBE)
    with lock(PROBE) as fd:
        verify(d, fd)
        if baseline:
            yield None
            return
        binary = BUILD / ("live" if usb else "pico") / "r12.bin"
        data = binary.read_bytes()
        elf = binary.with_suffix(".elf")
        symbols = subprocess.check_output(["arm-none-eabi-nm", elf], text=True)
        address = int(next(l.split()[0] for l in symbols.splitlines() if l.endswith(" B uid")), 16)
        check(
            len(data) < 0x40000
            and 0x20000000 + len(data) <= address < 0x2003FFEF
            and b"R12 A " in data
            and UID.encode() in data,
            "Bad SRAM fixture",
        )
        check(
            "disk_write" not in symbols and " f_write" not in symbols and " f_mkfs" not in symbols,
            "Writable firmware",
        )
        print("RAM", len(data), hashlib.sha256(data).hexdigest(), flush=True)
        # Re-read physical flash identity using the probe's non-programming function.
        # Neither the board nor the host has a card write command.
        try:
            with tempfile.TemporaryDirectory() as tmp, target.Route(d, fd, 30, 1).owned() as r:
                check(target.job(r) == UID, "SWD identity changed")
                Path(tmp, "uid").write_bytes(UID.encode() + b"\0")
                Path(tmp, "app").write_bytes(data)
                r.call(
                    f"load_image {tmp}/app 0x20000000 bin; dump_image {tmp}/check 0x20000000 {len(data)}"
                )
                check(Path(tmp, "check").read_bytes() == data, "RAM load verification failed")
                r.call(
                    f"load_image {tmp}/uid {address:#x} bin; mww 0xe000e010 0; mww 0xe000e180 0xffffffff; "
                    "mww 0xe000e280 0xffffffff; reg control 0; reg xpsr 0x01000000; reg primask 0; resume 0x20000000"
                )
            time.sleep(0.4)
            with Control(d, 2) as c:
                check_idle(c)
                with bridge(d, c, 1) as uart:
                    uart.timeout = 3
                    line = request(uart, "who")
                    check(line.startswith(f"R12 A {UID} "), "Bad SRAM boot")
                    print(line, flush=True)
                    yield uart
        finally:
            # Always return to the unchanged flash, even after a timeout.
            with target.Route(d, fd, 15, 1).owned() as r:
                r.call(target.WATCHDOG)
            time.sleep(0.55)
            verify(d, fd)


if __name__ == "__main__":
    with run(sys.argv[1:] == ["baseline"]) as port:
        if port:
            mount(port)
            files = list(directory(port))
            print(
                "root entries",
                len(files),
                [
                    name
                    for kind, size, name in files
                    if name.lower() in ("samples", "minimidi", "soundfonts", "decentsampler")
                ],
            )
            print(request(port, "stats"))
