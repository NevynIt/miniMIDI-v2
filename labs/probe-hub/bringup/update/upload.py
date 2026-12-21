#!/usr/bin/env python3
"""Upload an RP2040 application over a powered 3.3 V UART. USB is only used for the probe."""

import argparse
import binascii
import hashlib
from pathlib import Path
import struct
import sys
import time
from contextlib import contextmanager

import serial

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from check import Control, Error, check, fields, idle, lock, node, probe, validate_serial

LAYOUT = "MM-RP2040-V1"
FEATURE = b"miniMIDI-UART-v1:RP2040:10010000\0"
BASE, LIMIT, SECTOR = 0x10010000, 0x10200000, 4096


def application(uf2):
    check(uf2 and len(uf2) % 512 == 0 and len(uf2) <= (LIMIT - BASE) * 2, "Invalid UF2 size")
    total = len(uf2) // 512
    data = bytearray()
    for i in range(total):
        block = uf2[512 * i : 512 * (i + 1)]
        check(
            struct.unpack_from("<8I", block)
            == (0x0A324655, 0x9E5D5157, 0x2000, BASE + 256 * i, 256, i, total, 0xE48BFF56)
            and struct.unpack_from("<I", block, 508)[0] == 0x0AB16F30,
            f"Expected sequential RP2040 application at {BASE:#x}, bad UF2 block {i}",
        )
        data.extend(block[32:288])
    check(len(data) > 264 and FEATURE in data, "Missing resident update contract")
    sp, pc = struct.unpack_from("<II", data, 256)
    check(
        0x20000008 <= sp <= 0x20042000
        and sp % 8 == 0
        and pc & 1
        and BASE + 257 <= pc < BASE + len(data),
        "Invalid application vectors",
    )
    return bytes(data).ljust((len(data) + SECTOR - 1) // SECTOR * SECTOR, b"\xff")


def offer(uid, data):
    validate_serial(uid)
    check(len(data) != 0 and len(data) % SECTOR == 0 and len(data) <= LIMIT - BASE, "Bad slot size")
    return struct.pack(
        ">16s16sH32s",
        LAYOUT.encode(),
        uid.encode(),
        len(data) // SECTOR,
        hashlib.sha256(data).digest(),
    )


def frame(seq, code, payload):
    body = struct.pack(">Hc", seq, code) + payload
    return (
        b"Us"
        + struct.pack(">H", len(body) + 2)
        + body
        + struct.pack(">H", binascii.crc_hqx(body, 65535))
    )


def receipt(buf, seq):
    check(
        len(buf) == 60
        and not binascii.crc_hqx(buf, 65535)
        and int.from_bytes(buf[:2], "big") == seq
        and not buf[-3],
        "Lost or corrupt receipt",
    )
    return buf[2:58].split(b"\0")[0].decode("ascii")


@contextmanager
def bridge(sn, slot, uid):
    """Use one exclusive control session. Only this verified UART may be enabled."""
    validate_serial(sn)
    validate_serial(uid)
    check(sn != uid, "Refusing self-update")
    device = probe(sn)
    with lock(sn), lock(sn, 2), node(device, 0) as control, node(device, slot) as port:
        c = Control(device, 2)
        c.port = control
        time.sleep(0.1)
        control.reset_input_buffer()

        def ask(cmd):
            return fields(c.ask(cmd))

        info = ask("INFO")
        check(
            info["profile"] == "four"
            and info["proto"] == "2"
            and info["serial"] == sn
            and probe(sn) == device,
            "Probe changed or unsupported",
        )
        idle(ask)
        a = ask(f"ATTACH {slot} UART {uid}")
        try:
            check(a["uid"] == uid and int(a["slot"]) == slot, "Attachment changed")
            check(ask(f"UART {slot} ON {a['generation']}")["enabled"] == "1", "UART unavailable")
            time.sleep(0.1)
            yield port
        finally:
            ask(f"DETACH {slot}")
            idle(ask)


class Client:
    def __init__(self, port, uid):
        validate_serial(uid)
        self.port = port
        port.timeout = 0.1
        port.write_timeout = 2
        self.uid = uid
        self.seq = 0

    def line(self, command, timeout=0.45):
        self.port.write(command.encode() + b"\n")
        deadline = time.monotonic() + timeout
        line = b""
        while not line.endswith(b"\n") and len(line) < 192 and time.monotonic() < deadline:
            line += self.port.read_until(size=192 - len(line))
        return line.decode("ascii", errors="replace").strip()

    def status(self, timeout=4):
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            self.port.write(b"\n")
            time.sleep(0.03)
            self.port.reset_input_buffer()
            line = self.line("id", 0.2)
            if "uid=" not in line:
                continue
            st = dict(token.split("=", 1) for token in line.split() if "=" in token)
            check(
                st.get("uid") == self.uid
                and st.get("layout") == LAYOUT
                and st.get("chip") == "RP2040"
                and st.get("mode") in ("app", "loader")
                and st.get("via") == "uart",
                "Wrong device, application contract, or layout",
            )
            print(line, flush=True)
            return st
        raise Error("No matching status reply")

    def enter(self):
        if self.status()["mode"] == "app":
            check(self.line("update") == "OK update", "No maintenance acknowledgement")
            time.sleep(0.45)
            check(self.status()["mode"] == "loader", "No recovery console")
        check(self.line("upload") == "READY", "No upload session")
        self.seq = 0

    def send(self, code, payload, expected, timeout=3):
        self.seq += 1
        self.port.write(frame(self.seq, code, payload))
        deadline = time.monotonic() + timeout
        reply = bytearray()
        while len(reply) < 60 and time.monotonic() < deadline:
            reply.extend(self.port.read(60 - len(reply)))
        check(len(reply) == 60, f"No receipt for {code!r} sequence {self.seq}")
        msg = receipt(bytes(reply), self.seq)
        check(msg == expected, f"Expected {expected}, got {msg}")

    def install(self, data, replace=False):
        manifest = offer(self.uid, data)
        self.enter()
        self.send(b"X" if replace else b"B", manifest, "READY")
        start = time.monotonic()
        for i in range(len(data) // SECTOR):
            self.send(b"D", struct.pack(">H", i) + data[i * SECTOR : (i + 1) * SECTOR], "ACK")
        self.send(b"H", manifest, "VERIFIED", 10)
        print(
            f"{len(data)} bytes verified in {time.monotonic()-start:.2f} s, sha256={manifest[-32:].hex()}",
            flush=True,
        )
        self.send(b"G", manifest, "BOOT", 90)
        time.sleep(1.25)
        check(self.status(8)["mode"] == "app", "Trial did not enter the application")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--probe", help="four-port Probe Hub serial")
    parser.add_argument("--slot", type=int, choices=range(1, 5))
    parser.add_argument("--port", help="direct USB to TTL serial adapter")
    parser.add_argument("--uid", type=str.upper, help="expected target ID for bench operations")
    parser.add_argument(
        "--replace",
        action="store_true",
        help="allow dropping the current app if staging would overlap",
    )
    parser.add_argument("action", choices=["check", "status", "install", "catch"])
    parser.add_argument("uf2", type=Path, nargs="?")
    a = parser.parse_args()
    check(
        (a.action in ("install", "check")) == bool(a.uf2), "Supply a slot UF2 for check or install"
    )
    check(not a.replace or a.action == "install", "--replace only applies to install")
    data = application(a.uf2.read_bytes()) if a.uf2 else None
    if a.action == "check":
        print(
            f"{LAYOUT} base={BASE:#x} padded={len(data)} sha256={hashlib.sha256(data).hexdigest()}"
        )
        return
    check(a.uid, "Specify the expected target ID with --uid")
    validate_serial(a.uid)
    check(
        bool(a.probe and a.slot and not a.port) or bool(a.port and not a.probe and not a.slot),
        "Use --probe and --slot, or --port",
    )
    connection = (
        bridge(a.probe.upper(), a.slot, a.uid)
        if a.probe
        else serial.Serial(a.port, 115200, exclusive=True, timeout=0.1)
    )
    with connection as p:
        client = Client(p, a.uid)
        if a.action == "install":
            client.install(data, a.replace)
        elif a.action == "catch":
            # No erase or payload. Hold the boot window across a powered reset.
            print("Reset the powered target now. Listening for 8 seconds.", flush=True)
            deadline = time.monotonic() + 8
            while time.monotonic() < deadline:
                if client.line("update", 0.12) == "OK loader":
                    break
            check(client.status()["mode"] == "loader", "Missed boot window")
        else:
            client.status()


if __name__ == "__main__":
    try:
        main()
    except (Error, OSError, UnicodeError) as exc:
        sys.exit(str(exc))
