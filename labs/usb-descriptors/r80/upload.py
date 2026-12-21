#!/usr/bin/env python3
"""Install miniMIDI WeAct Studio from an R80 UF2 via its CDC or UART0 port."""

import argparse
import hashlib
from pathlib import Path
import re
import struct
import sys
import time
import zlib

XIP, SECTOR, PAGE, CAPACITY = 0x10000000, 4096, 256, 0x1E0000
BASE = (0x10000, 0x210000)
META = (0xE000, 0xF000)
STAMP = b"miniMIDI-R80-WeAct-RP2350B/v1\0"
FAMILY, MAGIC, END = 0xE48BFF59, (0x0A324655, 0x9E5D5157), 0x0AB16F30


def check(ok, message):
    if not ok:
        raise ValueError(message)


def sha(data):
    return hashlib.sha256(data).digest()


def header(payload, slot):
    data = struct.pack("<4I32s", 0x3038524D, slot, 1 - slot, len(payload), sha(payload))
    return (
        (data + struct.pack("<I", zlib.crc32(data))).ljust(PAGE, b"\xff")
        + struct.pack("<I", 0x54525931) * 64
        + struct.pack("<I", 0x474F4F44) * 64
        + b"\xff" * (SECTOR - 3 * PAGE)
    )


def inspect_uf2(raw):
    """Validate the entire sparse installer before even opening a serial port."""
    check(
        512 < len(raw) <= 2 * (BASE[0] + 2 * CAPACITY) and not len(raw) % 512,
        "Bad UF2 length",
    )
    count = len(raw) // 512
    segments = [bytearray(), bytearray(), bytearray()]
    for i in range(count):
        block = raw[i * 512 : (i + 1) * 512]
        info = struct.unpack_from("<8I", block)
        check(struct.unpack_from("<I", block, 508)[0] == END, "Damaged UF2 trailer")
        off = info[3] - XIP
        check(
            info == (*MAGIC, 0x2000, info[3], PAGE, i, count, FAMILY)
            and not any(block[288:508]),
            "Bad RP2350 Arm block, numbering or flags",
        )
        n = 2 if off >= BASE[1] else 1 if off >= BASE[0] else 0
        check(
            off == (0, *BASE)[n] + len(segments[n])
            and len(segments[n]) < (BASE[0], CAPACITY, CAPACITY)[n]
            and not any(segments[n + 1 :]),
            "Unexpected flash address or slot order",
        )
        segments[n].extend(block[32:288])
    loader, a, b = map(bytes, segments)
    check(len(loader) == BASE[0], "Incomplete selector")
    pos = META[0] - PAGE
    check(
        loader[pos : META[0]] == (STAMP + sha(loader[:pos])).ljust(PAGE, b"\xff"),
        "Damaged R80 selector",
    )
    for slot, payload in enumerate((a, b)):
        check(
            SECTOR <= len(payload) <= CAPACITY and not len(payload) % SECTOR,
            "Bad Studio length",
        )
        check(
            loader[META[slot] : META[slot] + SECTOR] == header(payload, slot),
            "Studio digest or manifest mismatch",
        )
        sp, pc = struct.unpack_from("<2I", payload)
        start = XIP + BASE[slot]
        check(
            payload[512 : 512 + len(STAMP)] == STAMP
            and sp == 0x20080000
            and pc & 1
            and start + 512 + len(STAMP) <= pc < start + len(payload),
            "Wrong WeAct image or vector address",
        )
    return a, b


def request(link, cmd, expected=None):
    line = ("!R80 " + cmd + "\n").encode("ascii")
    if link.write(line) != len(line):
        raise OSError("Short serial write")
    reply = link.read_until(b"\n", size=256)
    if not reply.endswith(b"\n"):
        raise OSError("No complete reply for " + cmd.split()[0])
    text = reply.decode("ascii").strip()
    if (
        not text.startswith("R80 ")
        or text.startswith("R80 ERR")
        or (expected and text != expected)
    ):
        raise ValueError("Unexpected reply to " + cmd.split()[0] + ": " + text[:180])
    return text


def info(link):
    # A previous process may have left an unterminated partial line on UART.
    # Retry only this read-only handshake. Never replay a mutating command.
    try:
        text = request(link, "INFO")
    except ValueError as error:
        if "R80 ERR" not in str(error):
            raise
        text = request(link, "INFO")
    match = re.fullmatch(
        r"R80 INFO board=WeAct-RP2350B uid=([0-9A-Fa-f]{16}) slot=([AB]) gen=(\d+) len=(\d+) sha=([0-9a-f]{64}) confirmed=([01]) busy=([012])",
        text,
    )
    check(match, "Port did not identify an R80 WeAct RP2350B")
    return dict(
        zip(("uid", "slot", "gen", "len", "sha", "confirmed", "busy"), match.groups())
    )


def transfer(link, current, images):
    check(current["confirmed"] == "1", "Trial boot in progress. Wait for confirmation.")
    check(
        current["busy"] == "0",
        "Busy. Wait 15 seconds after the last block or abort on the owning port.",
    )
    slot = "B" if current["slot"] == "A" else "A"
    image = images[slot == "B"]
    digest = sha(image).hex()
    request(
        link,
        f"BEGIN {slot} {len(image)} {digest} {current['uid']}",
        "R80 READY " + slot,
    )
    try:
        for i in range(0, len(image), SECTOR):
            data = image[i : i + SECTOR]
            total = i + len(data)
            request(
                link,
                f"DATA {i} {zlib.crc32(data):08x} {data.hex()}",
                f"R80 ACK {total}",
            )
            if total % (SECTOR * 32) == 0 or total == len(image):
                print(f"{slot}  {total:,} / {len(image):,} bytes", flush=True)
        request(link, "VERIFY", "R80 VERIFIED " + digest)
    except (Exception, KeyboardInterrupt):
        try:
            request(link, "ABORT", "R80 ABORTED")
        except Exception:
            pass
        raise
    print("Verified flash SHA-256", digest, flush=True)
    # From here a lost ACK may mean a successful activation. Do not retry blindly.
    request(link, "ACTIVATE", "R80 ACTIVATE " + slot)
    return dict(
        uid=current["uid"],
        slot=slot,
        gen=str(int(current["gen"]) + 1),
        sha=digest,
        len=str(len(image)),
    )


def confirm(open_link, expected):
    deadline = time.monotonic() + 26
    time.sleep(2.5)
    last = "port absent"
    while time.monotonic() < deadline:
        try:
            with open_link() as link:
                state = info(link)
        except (OSError, ValueError) as error:
            last = str(error)
        else:
            check(
                state["uid"] == expected["uid"],
                "The serial port now belongs to another board",
            )
            if state["confirmed"] == "1":
                check(
                    all(state[k] == v for k, v in expected.items()),
                    "Previous or unexpected firmware active. Check status and possible rollback.",
                )
                print(
                    "Confirmed",
                    state["uid"],
                    "slot",
                    state["slot"],
                    "generation",
                    state["gen"],
                    state["sha"],
                )
                return
            last = "trial still unconfirmed"
        time.sleep(0.5)
    raise OSError(
        f"Boot unconfirmed ({last}). Check status on the new port or look for RP2350 BOOTSEL."
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--port", help="exact USB CDC or 3.3 V UART adapter port, e.g. COM6"
    )
    parser.add_argument(
        "action", choices=("inspect", "status", "install", "abort", "reboot", "bootsel")
    )
    parser.add_argument("uf2", nargs="?", type=Path)
    args = parser.parse_args()
    if (args.action in ("install", "inspect")) != (args.uf2 is not None):
        parser.error("Supply a UF2 only for inspect or install")
    if args.uf2:
        images = inspect_uf2(args.uf2.read_bytes())
        for slot, image in zip("AB", images):
            print("WeAct RP2350B", slot, len(image), sha(image).hex())
        if args.action == "inspect":
            return
    if not args.port:
        parser.error("Select the exact CDC or UART port using --port")
    try:
        import serial
    except ImportError:
        parser.error("Install pyserial with python -m pip install pyserial")

    def connect():
        port = serial.Serial(args.port, 115200, timeout=4, write_timeout=6)
        port.reset_input_buffer()
        return port

    with connect() as link:
        state = info(link)
        print(
            "WeAct RP2350B", " ".join(f"{k}={v}" for k, v in state.items()), flush=True
        )
        if args.action == "install":
            expected = transfer(link, state, images)
        elif args.action == "reboot":
            print(request(link, "REBOOT", "R80 REBOOT"))
            expected = {k: state[k] for k in ("uid", "slot", "gen", "sha", "len")}
        elif args.action == "bootsel":
            print(
                request(link, "BOOTSEL", "R80 BOOTSEL"),
                "— look for the RP2350 ROM drive over USB.",
            )
            return
        elif args.action == "abort":
            print(request(link, "ABORT", "R80 ABORTED"))
            return
        else:
            return
    confirm(connect, expected)


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, KeyboardInterrupt) as error:
        sys.exit(f"Stopped. {error or 'Interrupted.'} Check status before retrying.")
