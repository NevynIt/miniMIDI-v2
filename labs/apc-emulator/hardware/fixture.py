"""Local guarded SRAM runner. Derived from Probe Hub and the DSP-VM R12 RAM runner."""

from contextlib import contextmanager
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

LAB = Path(__file__).resolve().parents[1]
HUB = LAB.parent / "probe-hub"
BUILD = LAB / "build/r20"
LEDGER = "/workspace/miniMIDI-v2/labs/orchestration/rounds/rounds.py"
sys.path[:0] = [str(HUB / "host"), str(HUB / "experiments")]
import target  # noqa: E402
from link import Control, choose, discover, fields, lock, check  # noqa: E402
from bench import BOARDS, PROBE, WORKBENCH, bridge, inventory  # noqa: E402
from run import status, slow, identity  # noqa: E402

UID = "5044187858B16B0C"
SILENT = HUB / "artifacts/probe-hub-workbench.uf2"
STOP = BUILD / "stop"


def adapter(sn, debug=False):
    return slow(sn, debug) + [
        "-c",
        "cmsis_dap_vid_pid 0x2e8a 0x000c; cmsis_dap_backend usb_bulk; adapter usb location 3-1",
    ]


def log(*msg):
    print(round(time.time() * 1000), *msg, flush=True)


def idle(c):
    status(c)
    check(fields(c.ask("INFO"))["profile"] == "bench", "Wrong profile")
    for i, board in BOARDS.items():
        p = fields(c.ask(f"PINS {i}"))
        check(
            tuple(int(p[k]) for k in ("swclk", "swdio", "tx", "rx")) == board[3]
            and p["run_enabled"] == "0",
            "Wrong pin map",
        )


def verify(d, fd, slot=3):
    role, _, uid_expected, _ = BOARDS[slot]
    with Control(d, 2) as c:
        idle(c)
        with bridge(d, c, slot) as port:
            identity(d, slot, port)
            if slot == 3:
                for i in range(10):
                    result = {}
                    inventory(port, result, "devices")
                    if result["devices"] == dict(hubs=2, audio=1, studio=1, apc=1):
                        break
                    time.sleep(0.5)
                log("inventory", result)
                dev = result["devices"]
                if dev["studio"] != 1:
                    log(
                        "WARNING Studio missing from inventory. No output to that peer."
                    )
                check(
                    dev["hubs"] == 2 and dev["audio"] == 1 and dev["apc"] == 1,
                    "Missing APC or changed hub",
                )
        log(c.ask(f"DIAG {slot}"))
    image = target.target_image(SILENT)
    with (
        tempfile.TemporaryDirectory() as name,
        target.Route(d, fd, 20, slot).owned() as r,
    ):
        tmp = Path(name)
        r.call(
            f"dump_image {tmp}/app 0x10000000 {len(image)}; dump_image {tmp}/io 0x40014090 24; "
            f"dump_image {tmp}/pio 0x50200000 4; dump_image {tmp}/one 0x20040000 88; sleep 40; dump_image {tmp}/two 0x20040000 88"
        )
        check((tmp / "app").read_bytes() == image, "Unrecognized board flash")
        check(
            not int.from_bytes((tmp / "pio").read_bytes(), "little") & 15,
            "PIO0 running",
        )
        for pad in struct.unpack("<6I", (tmp / "io").read_bytes())[::2]:
            check(not pad & 0x2000, "Board audio enabled")
        beats = []
        for part in ["one", "two"]:
            magic, _, beat, _, _, _, _, _, uid, tag = struct.unpack(
                "<8I8s48s", (tmp / part).read_bytes()
            )
            check(
                magic == 0x48554231
                and uid.hex().upper() == uid_expected
                and tag.rstrip(b"\0") == f"web-{role}-{WORKBENCH}".encode(),
                "Unexpected running build",
            )
            beats.append(beat)
        check(beats[0] != beats[1], "Board heartbeat stopped")
        log(
            role,
            WORKBENCH,
            len(image),
            "flash bytes matched, audio idle, heartbeat",
            *beats,
        )
    with Control(d, 2) as c:
        idle(c)
        log(c.ask("STATUS"))


def request(uart, cmd):
    uart.write(cmd.encode("ascii") + b"\n")
    line = uart.read_until(size=128)
    check(
        line.endswith(b"\n") and not line.startswith(b"ERR"),
        f"{cmd} failed {line[:100]!r}",
    )
    result = line[:-1].decode("ascii")
    if cmd.startswith("L"):
        check(result == "OK " + cmd[1:], "LED acknowledgement mismatch")
    return result


def lights(uart, messages):
    for i in range(0, len(messages), 8):
        batch = messages[i : i + 8]
        request(uart, "L" + bytes(v for m in batch for v in m).hex())
    return time.time()


def gate():
    claim = os.environ.get("R20_CLAIM")
    check(
        claim and not STOP.exists(),
        "Requires a live R20 claim and exclusive C assignment",
    )
    ledger = subprocess.check_output(
        [sys.executable, LEDGER, "status"], text=True, cwd=LAB
    )
    check(
        f"Active R20 by apc-emulator ({claim})" in ledger.splitlines(),
        "Wrong R20 owner or claim",
    )
    check(
        WORKBENCH == "01604f693d9d"
        and hashlib.sha256(SILENT.read_bytes()).hexdigest()
        == "a24b2616d51f8cf846436988ab9f45d086dbec57036b73c0a6ae242bef622c30",
        "Wrong return image",
    )
    check(
        json.loads((target.STATE / (PROBE + ".slots.json")).read_text()).get("3")
        == UID
        == BOARDS[3][2],
        "Unexpected C registry",
    )
    for proc in Path("/proc").glob("[0-9]*/cmdline"):
        try:
            args = proc.read_bytes().split(b"\0")
        except OSError:
            continue
        check(
            b"--operator" not in args or not any(a.endswith(b"serve.py") for a in args),
            "Operator active",
        )


def start_ram(d, fd, slot, *, directory=BUILD, handover=False):
    check(slot in BOARDS, "Unknown slot")
    uid = BOARDS[slot][2]
    base = "hub_program" if slot == 3 else "sound"
    marker = b"R20 C " if slot == 3 else b"R20 idle "
    data = (directory / (base + ".bin")).read_bytes()
    symbols = subprocess.check_output(
        ["arm-none-eabi-nm", directory / (base + ".elf")], text=True
    )
    addr = int(
        next(
            line.split()[0]
            for line in symbols.splitlines()
            if line.endswith(" B r20_uid")
        ),
        16,
    )
    check(
        len(data) < 0x40000
        and 0x20000000 + len(data) <= addr < 0x2003FFEF
        and marker in data
        and uid.encode() in data,
        "Bad role-specific SRAM image",
    )
    log("SRAM", slot, len(data), hashlib.sha256(data).hexdigest())
    with (
        tempfile.TemporaryDirectory() as name,
        target.Route(d, fd, 30, slot).owned() as r,
    ):
        check(target.job(r) == uid, "SWD identity changed")  # identity operation only
        tmp = Path(name)
        (tmp / "uid").write_bytes(uid.encode() + b"\0")
        (tmp / "app").write_bytes(data)
        r.call(
            f"load_image {tmp}/app 0x20000000 bin; dump_image {tmp}/check 0x20000000 {len(data)}"
        )
        check((tmp / "check").read_bytes() == data, "RAM readback failed")
        # R82 SRAM handover. The installed image can leave its smaller
        # stack guard in the new program's stack. Pico CRT installs its own.
        reset_guard = ""
        if handover:
            r.call(f"dump_image {tmp}/mpu 0xe000ed94 4")
            mpu = int.from_bytes((tmp / "mpu").read_bytes(), "little")
            check(mpu in (0, 5), "Unexpected MPU")
            log("Prior MPU", mpu)
            reset_guard = "mww 0xe000ed94 0; "
        r.call(
            f"load_image {tmp}/uid {addr:#x} bin; mww 0xe000e010 0; mww 0xe000e180 0xffffffff; "
            f"mww 0xe000e280 0xffffffff; {reset_guard}reg control 0; reg xpsr 0x01000000; reg primask 0; resume 0x20000000"
        )

        if handover:
            time.sleep(0.25)
            r.call(
                f"dump_image {tmp}/after 0xe000ed94 4; dump_image {tmp}/pins 0x40014010 168"
            )
            check(
                int.from_bytes((tmp / "after").read_bytes(), "little") == 5,
                "New MPU guard missing",
            )
            pins = struct.unpack("<42I", (tmp / "pins").read_bytes())[::2]
            check(not any(p & 8192 for p in pins), "GP2-22 driven")
            log("New MPU 5, GP2-22 released")


@contextmanager
def session():
    gate()
    target.ocd_args = adapter

    def interrupted(*args):
        signal.signal(signal.SIGTERM, signal.SIG_DFL)
        raise InterruptedError("Stopping R20")

    signal.signal(signal.SIGTERM, interrupted)
    d = choose(discover(), PROBE)
    with lock(PROBE) as fd:
        verify(d, fd)
        returning = False
        try:
            start_ram(d, fd, 3)
            time.sleep(3.65)
            with Control(d, 2) as c:
                idle(c)
                with bridge(d, c, 3) as uart:
                    uart.timeout = 1
                    for i in range(20):
                        line = request(uart, "who")
                        log("boot", i, line)
                        check(line.startswith(f"R20 C {UID} "), "Bad SRAM identity")
                        if "09e8:004e" in line:
                            break
                        time.sleep(0.5)
                    log(line)
                    check("09e8:004e" in line, "APC absent")
                    try:
                        check(request(uart, "off") == "OK", "Initial clear failed")
                        yield uart
                    finally:
                        log("clear", request(uart, "off"))
                        log(request(uart, "who"))
                        returning = request(uart, "return") == "BYE"
        finally:
            if not returning:
                # Prevent a live RAM watchdog feeder from postponing reset.
                with target.Route(d, fd, 15, 3).owned() as r:
                    r.call("halt; " + target.WATCHDOG)
            time.sleep(3.8)
            verify(d, fd)


if __name__ == "__main__":
    gate()
    target.ocd_args = adapter
    with lock(PROBE) as fd:
        verify(choose(discover(), PROBE), fd)
