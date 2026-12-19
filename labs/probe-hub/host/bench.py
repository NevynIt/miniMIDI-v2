"""One bounded bench application request. No command passthrough or SWD client."""

import binascii
from contextlib import contextmanager
import json
import re
import struct
import sys
import time

import serial

from link import Control, Error, check, choose, discover, fields, lock
from target import parse_role

PROBE = "E6625887D3712437"
PROFILE = "1.0-bench-6584c859e5bb"
PANEL = "9573d7af0300"
# Role, strap value, flash UID, Zero CK, IO, TX and RX.
BOARDS = {
    1: ("A", 0, "5044187888936B1C", (26, 27, 28, 29)),
    2: ("B", 2, "50447350C057631C", (3, 2, 0, 1)),
    3: ("C", 1, "5044187858B16B0C", (6, 7, 4, 5)),
}


def validate(action):
    if not isinstance(action, str) or not re.fullmatch(
        r"check|(?:identify|echo)[123]|tag[A-Z0-9]{1,4}|grid|frame|clear|led[RGB](?:0[0-9]|1[0-9]|2[01])",
        action,
    ):
        raise Error("Unknown experiment")
    return action


@contextmanager
def bridge(d, c, slot):
    pins = fields(c.ask(f"PINS {slot}"))
    check(
        tuple(int(pins[k]) for k in ("swclk", "swdio", "tx", "rx")) == BOARDS[slot][3]
        and pins["run_enabled"] == "0",
        "Unexpected pin map",
    )
    diag = fields(c.ask(f"DIAG {slot}"))
    check(diag["enabled"] == "0", "UART is in use")
    with serial.Serial(
        d.ports[slot], 115200, timeout=0.45, write_timeout=0.35, exclusive=True
    ) as p:
        check(choose(discover(), PROBE) == d, "Probe changed")
        try:
            c.ask(f"UART {slot} ON")
            time.sleep(0.025)
            p.reset_input_buffer()
            yield p
        finally:
            # This slot was off when we took the lock. Never displace a CLI client.
            c.ask(f"UART {slot} OFF")
            p.baudrate = int(diag["baud"])


def echo(p, slot):
    """Check ten distinct 32-byte frames, including UID, sequence and CRC."""
    uid = bytes.fromhex(BOARDS[slot][2])

    def crc(data):
        return data + struct.pack("<H", binascii.crc_hqx(data, 0xFFFF))

    times = []
    for n in range(10):
        body = (
            struct.pack("<BBI", 0xA5, slot, n + 1) + bytes(8) + bytes([0x30 + n]) * 16
        )
        expected = crc(b"\x5a" + body[1:6] + uid + body[14:])
        start = time.monotonic()
        p.write(crc(body))
        check(p.read(32) == expected, f"Packet {n+1} failed verification")
        times.append(round((time.monotonic() - start) * 1000, 2))
    return times


def sample(d, c, slot, action):
    role, code, uid, _ = BOARDS[slot]
    with bridge(d, c, slot) as p:
        start = time.monotonic()
        p.write(b"?")
        reply = parse_role(d, slot, p.read_until(size=80))
        elapsed = round((time.monotonic() - start) * 1000, 2)
        check(
            reply == f"slot={slot} role={role} id={code} uid={uid}",
            "Role or UID changed",
        )
        result = dict(slot=slot, role=role, code=code, uid=uid, ms=elapsed)
        if action.startswith("echo"):
            result["samples"] = echo(p, slot)
        elif action != "check" and not action.startswith("identify"):
            check(slot == 2, "Visual experiments require B")
            p.write(b"panel\n")
            check(
                p.read_until(size=80) == f"PANEL {PANEL}\n".encode(),
                "Panel build unavailable",
            )
            p.write((action + "\n").encode("ascii"))
            response = p.read_until(size=80)
            match = re.fullmatch(rb"OK ([a-zA-Z0-9]+) (00|3C|3D)\n", response)
            check(match and match[1].decode() == action, "No display acknowledgement")
            result["output"] = action
            result["address"] = match[2].decode()
        stats = fields(c.ask(f"DIAG {slot}"))
        result.update({k: int(stats[k]) for k in ("rx", "tx", "errors", "overflow")})
        return dict(result, at=round(time.time() * 1000))


def perform(action):
    validate(action)
    targets = (
        list(BOARDS)
        if action == "check"
        else [int(action[-1]) if action.startswith(("echo", "identify")) else 2]
    )
    rows = []
    with lock(PROBE), Control(choose(discover(), PROBE), 0.6) as c:
        d = c.device
        check(
            d.path == "3-1" and fields(c.ask("VERSION"))["build"] == PROFILE,
            "Probe changed",
        )
        status = fields(c.ask("STATUS"))
        check(
            all(status[k] == "0" for k in ("slot", "active", "queued", "pending")),
            "Debug session in progress",
        )
        for slot in targets:
            try:
                rows.append(sample(d, c, slot, action))
            except (Error, OSError, ValueError, KeyError) as exc:
                # A missing peer must not turn a partial result into three passes.
                rows.append(
                    dict(
                        slot=slot,
                        error=(
                            str(exc) if isinstance(exc, Error) else "UART unavailable"
                        ),
                        at=round(time.time() * 1000),
                    )
                )
    return dict(rows=rows, action=action, device=d.addr)


if __name__ == "__main__":
    try:
        print(json.dumps(perform(sys.stdin.readline(64).rstrip("\n"))))
    except (Error, OSError, ValueError, KeyError) as exc:
        print(
            json.dumps(
                {"error": str(exc) if isinstance(exc, Error) else "Probe unavailable"}
            )
        )
