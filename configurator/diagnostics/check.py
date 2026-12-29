"""Local USB client for the Wired R9 RAM diagnostic. Requires pyserial."""
import argparse
from contextlib import ExitStack
from datetime import datetime, timezone
import json
import sys
import time

import serial

WIRED_R9 = {"A": "A1257247063E2178", "C": "50447350C057631C"}


def ask(port, command):
    port.write((command + "\n").encode())
    return reply(port, command)


def reply(port, command):
    line = port.read_until(b"\n", 512)
    if not line.endswith(b"\n"):
        raise ValueError(f"{port.name} did not return a complete {command} reply")
    data = json.loads(line)
    if not isinstance(data, dict) or data.get("cmd") != command or type(data.get("ok")) is not bool:
        raise ValueError(f"Unexpected {command} reply on {port.name}")
    if command == "tdm":
        frames, errors = data.get("frames"), data.get("errors")
        if not (type(frames) is int and 0 <= frames <= 128 and
                type(errors) is int and 0 <= errors <= 4224 and
                data["ok"] == (frames == 128 and errors == 0)):
            raise ValueError("Invalid TDM counters")
    return data


def identify(stack, name, role):
    port = stack.enter_context(serial.Serial(name, 115200, timeout=3.5, write_timeout=1))
    time.sleep(0.15)
    port.reset_input_buffer()
    data = ask(port, "id")
    # H28 returns ok only after matching the physical board UID compiled into it.
    if (not data["ok"] or data.get("build") != "H28" or
            data.get("board") != role or data.get("uid") != WIRED_R9[role]):
        raise ValueError(f"{name} did not identify itself as Wired R9 {role}")
    print(f"{role} identified on {name}", file=sys.stderr)
    return port


def now():
    return datetime.now(timezone.utc).isoformat(timespec="milliseconds")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--alpha", required=True, help="Alpha USB serial port")
    parser.add_argument("--charlie", help="Charlie USB serial port for the TDM test")
    parser.add_argument("--oled", action="store_true", help="Show the GP36/37 pattern at 0x3C")
    parser.add_argument("--tdm", action="store_true", help="Test GP4/5/8/9 both ways")
    parser.add_argument("--confirm-wired-r9", action="store_true",
                        help="I checked the actual wiring for the requested tests")
    args = parser.parse_args()
    if args.tdm and not args.charlie:
        parser.error("--tdm requires --charlie")
    if (args.oled or args.tdm) and not args.confirm_wired_r9:
        parser.error("Confirm the declared leads with --confirm-wired-r9 before driving pins.")
    measurements = []
    with ExitStack() as stack:
        alpha = identify(stack, args.alpha, "A")
        if args.charlie:
            charlie = identify(stack, args.charlie, "C")
        if args.oled:
            measurements.append(dict(test="oled", at=now(), alpha=ask(alpha, "oled")))
        if args.tdm:
            stamp = now()
            charlie.write(b"tdm\n")
            time.sleep(0.1)
            measurements.append(dict(test="tdm", at=stamp, alpha=ask(alpha, "tdm"),
                                     charlie=reply(charlie, "tdm")))
    if measurements:
        print(json.dumps(dict(kind="minimidi-wired-r9", version=1, build="H28",
                              measurements=measurements), indent=2))
    return int(any(not row[board]["ok"] for row in measurements
                   for board in ("alpha", "charlie") if board in row))


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, ValueError, serial.SerialException) as exc:
        sys.exit(f"Check stopped. {exc}")
