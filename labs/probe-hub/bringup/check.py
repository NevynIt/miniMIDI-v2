#!/usr/bin/env python3
"""Check explicitly powered Bench Link ports through a four-port Probe Hub."""

import argparse
from contextlib import ExitStack
from pathlib import Path
import secrets
import sys
import time

import serial

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "host"))
from link import SYS, Control, Error, attr, check, discover, fields, lock, validate_serial


def probe(serial_number):
    matches = [
        d
        for d in discover()
        if d.serial == serial_number
        and attr(SYS / d.path, "product") == "Pico Debug Hub 4 (CMSIS-DAP)"
        and attr(SYS / d.path, "idProduct") == "000c"
    ]
    check(len(matches) == 1, "Expected one matching four-port hub")
    return matches[0]


def node(device, index):
    iface = SYS / f"{device.path}:1.{1 + 2 * index}"
    label = f"Target {index} UART" if index else "Probe Control"
    names = list(iface.glob("tty/ttyACM*"))
    check(attr(iface, "interface") == label and len(names) == 1, f"Missing {label}")
    for root in ("/dev/lab-serial", "/dev"):
        path = Path(root) / names[0].name
        if path.is_char_device():
            return serial.Serial(str(path), 115200, timeout=0.5, write_timeout=0.5, exclusive=True)
    raise Error(f"No host tty for {label}")


def idle(ask):
    status = ask("STATUS")
    check(all(status[k] == "0" for k in ("slot", "active", "queued", "pending")), "SWD busy")
    diag = ask("DIAG")
    check(diag["oe"] == diag["pulls"] == "00000000", "Probe pins still engaged")
    for slot in range(1, 5):
        check(ask(f"DIAG {slot}")["enabled"] == "0", f"P{slot} occupied")


def run(sn, targets):
    device = probe(sn)
    with lock(sn), lock(sn, 2), node(device, 0) as port:
        # Keep control DTR up for the entire four-port session.
        c = Control(device, 2)
        c.port = port
        time.sleep(0.1)
        port.reset_input_buffer()

        def ask(cmd):
            return fields(c.ask(cmd))

        info = ask("INFO")
        check(
            info["profile"] == "four" and info["serial"] == sn and info["proto"] == "2",
            "Unexpected control firmware",
        )
        idle(ask)
        if not targets:
            # Inspect the probe without attaching or enabling a target.
            print(f"{sn} profile=four proto=2 build={ask('VERSION')['build']}")
            print(c.ask("SELFTEST"))
            for n in range(1, 5):
                print(c.ask(f"PINS {n}"))
                print(c.ask(f"DIAG {n}"))
            print(c.ask("STATUS"))
            print(c.ask("DIAG"))
            idle(ask)
            print("SWD deselected, bridges off, output enables and pulls clear")
            return
        try:
            with ExitStack() as stack:
                ports, before = {}, {}
                for n, uid in targets.items():
                    p = ports[n] = stack.enter_context(node(device, n))
                    check(device == probe(sn), "Probe reconnected")
                    a = ask(f"ATTACH {n} UART {uid}")
                    stack.callback(ask, f"DETACH {n}")
                    check(a["uid"] == uid and int(a["slot"]) == n, "Wrong attachment")
                    check(ask(f"UART {n} ON {a['generation']}")["enabled"] == "1", "Bridge off")
                time.sleep(0.08)
                for n, p in ports.items():
                    # Clear any unfinished line left by startup or a disconnected UART.
                    p.write(b"\n")
                    time.sleep(0.04)
                    p.reset_input_buffer()
                    p.write(b"id\n")
                    line = p.read_until(size=144).decode("ascii").strip()
                    check(
                        line.startswith("LINK 1.0 ")
                        and fields(line).get("uid") == targets[n]
                        and fields(line).get("via") == "uart",
                        f"P{n} identity failed",
                    )
                    print(f"P{n} {line}")
                    before[n] = ask(f"DIAG {n}")
                tag = secrets.token_hex(4)
                for i in range(20):
                    for n, p in ports.items():
                        p.write(f"ping {tag}-{n}-{i}\n".encode())
                    for n, p in ports.items():
                        expected = f"pong {tag}-{n}-{i} {targets[n]} uart\n".encode()
                        check(p.read_until(size=128) == expected, f"P{n} mismatch at ping {i}")
                for n in ports:
                    after = ask(f"DIAG {n}")
                    check(
                        all(before[n][k] == after[k] for k in ("errors", "overflow")),
                        f"P{n} UART error or overflow",
                    )
                    print(f"P{n} 20/20 matched, no new errors or overflows")
        finally:
            idle(ask)
            print("SWD deselected, bridges off, output enables and pulls clear")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--idle", action="store_true", help="check the probe only, without attaching targets"
    )
    parser.add_argument("probe", help="current probe serial")
    parser.add_argument(
        "targets", nargs="*", help="powered slot=UID pairs, e.g. 2=0123456789ABCDEF"
    )
    args = parser.parse_args()
    if args.idle == bool(args.targets):
        parser.error("Use --idle or supply one or more powered slot=UID pairs")
    sn = args.probe.upper()
    validate_serial(sn)
    targets = {}
    for pair in args.targets:
        slot, _, uid = pair.upper().partition("=")
        validate_serial(uid)
        check(
            slot in ("1", "2", "3", "4") and int(slot) not in targets, "Invalid or duplicate port"
        )
        check(uid not in targets.values() and uid != sn, "Duplicate ID")
        targets[int(slot)] = uid
    run(sn, targets)


if __name__ == "__main__":
    try:
        main()
    except (Error, OSError) as exc:
        sys.exit(str(exc))
