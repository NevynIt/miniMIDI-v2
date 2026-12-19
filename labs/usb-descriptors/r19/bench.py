"""R19 only. Local guarded loader and two bounded private RAM takes, no flash."""

import hashlib
import json
import os
import signal
import subprocess
import sys
import tempfile
import time
from pathlib import Path

# Reuse the read-only verification and OpenOCD adapter from the APC lab.
# Never enter its trial, use its loader or send panel commands.
ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "apc-emulator/hardware"))
import fixture as f

BUILD = ROOT / "usb-descriptors/build/r19"
STOP = Path("/tmp/minimidi-watch-20261219/STOP")
LIMIT = 1797748800  # 06:40 UTC Dec 20 2026, leaving 20 minutes for handback
CLAIM = "30993fde3531"
BINARY = "561b835ca7dc11406dde13d1281a8cec071671f187767e106d24ce0f6b43cb8c"
SIZE = 216 * 896
check = f.check


def live():
    check(time.time() < LIMIT and not os.path.lexists(STOP), "R19 stopped or expired")


def gate():
    live()
    lines = subprocess.check_output(
        ["python3", f.LEDGER, "status"], text=True
    ).splitlines()
    check(
        [s for s in lines if s.startswith("Active ")]
        == [f"Active R19 by usb-descriptors ({CLAIM})"],
        "R19 no longer exclusive",
    )
    for p in Path("/proc").glob("[0-9]*/cmdline"):
        try:
            args = p.read_bytes().split(b"\0")
        except OSError:
            continue
        check(
            b"--operator" not in args
            and args[0].split(b"/")[-1] not in (b"openocd", b"picotool"),
            "Another operator or probe client",
        )
    slots = json.loads((f.target.STATE / (f.PROBE + ".slots.json")).read_text())
    check(slots == {str(i): b[2] for i, b in f.BOARDS.items()}, "Registry mismatch")
    check(
        f.WORKBENCH == "01604f693d9d"
        and hashlib.sha256(f.SILENT.read_bytes()).hexdigest()
        == "a24b2616d51f8cf846436988ab9f45d086dbec57036b73c0a6ae242bef622c30",
        "Unknown silent image",
    )


def inspect(d, fd):
    for i in f.BOARDS:
        f.verify(d, fd, i)
    with f.Control(d, 2) as c:
        f.idle(c)
        with f.bridge(d, c, 3) as port:
            result = {}
            f.inventory(port, result, "devices")
            check(
                result["devices"] == {"hubs": 2, "audio": 1, "studio": 1, "apc": 1},
                "Inventory changed",
            )
        f.idle(c)
        for cmd in ("STATUS", "DIAG", "DIAG 1", "DIAG 2", "DIAG 3"):
            print(c.ask(cmd))
        diag = f.fields(c.ask("DIAG"))
        check(diag["oe"] == diag["pulls"] == "00000000", "Probe lines enabled")


def launch(d, fd, blob, uid_addr):
    # target.job with no payload reads the UID only. Reload C SRAM and
    # compare all bytes before entering the no_flash image, as in fixture.py.
    with (
        tempfile.TemporaryDirectory() as name,
        f.target.Route(d, fd, 15, 3).owned() as r,
    ):
        tmp = Path(name)
        check(f.target.job(r) == f.UID == "5044187858B16B0C", "SWD UID changed")
        (tmp / "uid").write_bytes(f.UID.encode() + b"\0")
        (tmp / "ram").write_bytes(blob)
        r.call(
            f"load_image {tmp}/ram 0x20000000 bin; dump_image {tmp}/read 0x20000000 {len(blob)}"
        )
        check((tmp / "read").read_bytes() == blob, "SRAM readback failed")
        live()
        r.call(
            f"load_image {tmp}/uid {uid_addr:#x} bin; mww 0xe000e010 0; mww 0xe000e180 0xffffffff; "
            "mww 0xe000e280 0xffffffff; reg control 0; reg xpsr 0x01000000; reg primask 0; resume 0x20000000"
        )


def request(uart, cmd):
    live()
    uart.write(cmd.encode())
    until = time.monotonic() + 2
    data = b""
    while len(data) < 2048 and time.monotonic() < until:
        live()
        data += uart.read_until(size=2048 - len(data))
        if data.endswith(b"\n"):
            print(cmd, data.strip().decode("ascii"))
            return data.strip().decode("ascii")
    raise TimeoutError(f"Missing reply to {cmd}")


def trial(d, fd, folder, addr):
    identity = None
    for cmd in ("A", "B"):
        gate()
        with f.Control(d, 2) as c:
            f.idle(c)
            with f.bridge(d, c, 3) as uart:
                uart.timeout = 0.035
                try:
                    if identity is None:
                        identity = request(uart, "?")
                        check(
                            identity.startswith(f"R19 C {f.UID} "),
                            "Studio or APC not identified",
                        )
                    before = json.loads(request(uart, "S"))
                    check(
                        before["streams"]
                        == before["tones"]
                        == before["echo"]
                        == before["script"]
                        == before["show"][4]
                        == before["seq"][1]
                        == before["boot"]
                        == 0
                        and before["engine"][:2] == [0, 1]
                        and before["routes"][0] == 33
                        and before["channels"] == 2,
                        "Unexpected Studio state",
                    )
                    summary = request(uart, cmd).split()
                    check(
                        summary[:3] == ["END", "896", "8"]
                        and summary[5:7] == ["1", "1"],
                        "Take incomplete or failed quiet/close",
                    )
                    after = json.loads(request(uart, "S"))
                    check(
                        after["streams"] == after["engine"][0] == 0,
                        "Studio still active",
                    )
                except BaseException:
                    uart.write(b"X")
                    raise
        # Both endpoints are quiet before SWD reads the take. Never dump a live stream.
        with f.target.Route(d, fd, 12, 3).owned() as r:
            path = folder / cmd
            r.call(f"dump_image {path} {addr:#x} {SIZE}")
            check(path.stat().st_size == SIZE, "Short dump")
            (folder / (cmd + ".json")).write_text(
                json.dumps(
                    {
                        "identity": identity,
                        "before": before,
                        "after": after,
                        "end": summary,
                    }
                )
            )


def main():
    check(sys.argv[1:] == ["--assigned", CLAIM], "Requires the explicit R19 assignment")
    gate()
    blob = (BUILD / "hub_program.bin").read_bytes()
    check(hashlib.sha256(blob).hexdigest() == BINARY, "Review binary before use")
    syms = subprocess.check_output(
        ["arm-none-eabi-nm", "-S", BUILD / "hub_program.elf"], text=True
    )
    symbols = {
        row[3]: (int(row[0], 16), int(row[1], 16))
        for row in (line.split() for line in syms.splitlines())
        if len(row) == 4 and row[2] == "B"
    }
    uid, length = symbols["r19_uid"]
    addr, size = symbols["capture"]
    check(
        length == 17
        and size == SIZE
        and 0x20000000 + len(blob) <= uid < uid + 17 <= addr
        and addr + size <= 0x20040000,
        "Invalid SRAM locations",
    )
    folder = Path(tempfile.mkdtemp(prefix="r19-", dir="/dev/shm"))
    print("Private RAM", folder, BINARY, time.strftime("%FT%TZ", time.gmtime()))
    f.target.ocd_args = f.adapter
    d = f.choose(f.discover(), f.PROBE)
    with f.lock(f.PROBE) as fd:
        inspect(d, fd)
        gate()
        returned = False
        try:
            launch(d, fd, blob, uid)
            time.sleep(4)
            trial(d, fd, folder, addr)
            with f.Control(d, 2) as c, f.bridge(d, c, 3) as uart:
                uart.write(b"X")
                uart.flush()
                returned = True
        finally:
            signal.signal(signal.SIGTERM, signal.SIG_IGN)
            signal.signal(signal.SIGINT, signal.SIG_IGN)
            if not returned:
                with f.target.Route(d, fd, 15, 3).owned() as r:
                    r.call("halt; " + f.target.WATCHDOG)
            time.sleep(4)
            inspect(d, fd)
    print("Released", time.strftime("%FT%TZ", time.gmtime()))


if __name__ == "__main__":

    def interrupt(*args):
        raise InterruptedError("R19 interrupted")

    signal.signal(signal.SIGTERM, interrupt)
    main()
