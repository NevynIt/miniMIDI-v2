#!/usr/bin/env python3
"""Read-only Linux kernel USB device uevent observer (one REMOVE/ADD pair)."""
import argparse
import json
import math
import re
import socket
import sys
import time

# Linux UAPI NETLINK_KOBJECT_UEVENT (Python does not always name it).
UEVENT_PROTOCOL = getattr(socket, "NETLINK_KOBJECT_UEVENT", 15)
KERNEL_UEVENT_GROUP = 1


def selected_event(data, source_pid, port):
    if source_pid != 0:
        return None
    header, *fields = data.rstrip(b"\0").split(b"\0")
    props = dict(field.split(b"=", 1) for field in fields if b"=" in field)
    action = props.get(b"ACTION")
    path = props.get(b"DEVPATH", b"")
    if (
        action not in (b"remove", b"add")
        or props.get(b"SUBSYSTEM") != b"usb"
        or props.get(b"DEVTYPE") != b"usb_device"
        or path.rsplit(b"/", 1)[-1] != port.encode("ascii")
        or header != action + b"@" + path
    ):
        return None
    keys = (b"ACTION", b"DEVPATH", b"DEVTYPE", b"PRODUCT", b"BUSNUM", b"DEVNUM", b"SEQNUM")
    return {key.decode(): props[key].decode(errors="replace") for key in keys if key in props}


def emit(event, **details):
    row = {
        "event": event,
        "monotonic_ns": time.monotonic_ns(),
        "wall_ns": time.time_ns(),
        **details,
    }
    print(json.dumps(row), flush=True)


def watch(port, seconds, bind_only):
    with socket.socket(socket.AF_NETLINK, socket.SOCK_DGRAM, UEVENT_PROTOCOL) as sock:
        sock.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 1024 * 1024)
        sock.bind((0, KERNEL_UEVENT_GROUP))
        emit("bound" if bind_only else "ready", port=port, timeout_s=seconds,
             receive_buffer=sock.getsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF))
        if bind_only:
            return

        deadline = time.monotonic() + seconds
        for expected in ("remove", "add"):
            while True:
                left = deadline - time.monotonic()
                if left <= 0:
                    raise TimeoutError(f"no {expected.upper()} event for {port}")
                sock.settimeout(left)
                try:
                    data, _, flags, (source_pid, _) = sock.recvmsg(65536)
                except TimeoutError as error:
                    raise TimeoutError(f"no {expected.upper()} event for {port}") from error
                if flags & socket.MSG_TRUNC:
                    raise RuntimeError("truncated kernel event; trace is incomplete")
                event = selected_event(data, source_pid, port)
                if event is None:
                    continue
                emit("uevent", **event)
                if event["ACTION"] != expected:
                    raise RuntimeError(f"expected {expected.upper()}, got {event['ACTION'].upper()}")
                break
        emit("pair_observed", port=port)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", required=True, help="USB topology name, e.g. 3-1 or 3-1.2")
    parser.add_argument("--timeout", type=float, default=30, help="total seconds from ready (default 30)")
    parser.add_argument("--bind-only", action="store_true", help="probe socket subscription; no observation")
    args = parser.parse_args()
    if not re.fullmatch(r"[0-9]+-[0-9]+(?:\.[0-9]+)*", args.port):
        parser.error("--port must be a USB topology name without an interface suffix")
    if not (math.isfinite(args.timeout) and args.timeout > 0):
        parser.error("--timeout must be positive and finite")
    try:
        watch(args.port, args.timeout, args.bind_only)
    except (OSError, RuntimeError) as error:
        # ENOBUFS is fatal: a lost event invalidates the trace.
        emit("failed", reason=str(error))
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
