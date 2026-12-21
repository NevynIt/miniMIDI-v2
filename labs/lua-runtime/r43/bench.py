"""One R43 slot A run with mandatory silent handback. No USB audio endpoints."""

import hashlib
import signal
import sys
import time
from pathlib import Path

import serial
import trial
from preflight import check, connect, g, inspect, live, pins, root, target

slot = 1
uid = "5044187888936B1C"
app = root / "build-r43/pico/lua_probe.uf2"
silent = g.hub / "artifacts/probe-hub-workbench.uf2"
usb = g.link.SYS / "5-1"


def serial_path():
    for _ in range(75):
        g.gate()
        if usb.exists() and g.link.attr(usb, "serial"):
            check(
                g.link.attr(usb, "serial").upper() == uid
                and g.link.attr(usb, "idVendor") == "cafe"
                and g.link.attr(usb, "idProduct") == "4043"
                and g.link.attr(usb, "product") == "miniMIDI Lua Console",
                "unexpected USB identity",
            )
            ports = list((g.link.SYS / "5-1:1.0" / "tty").glob("ttyACM*"))
            if len(ports) == 1:
                node = Path("/dev/lab-serial") / ports[0].name
                if node.is_char_device():
                    classes = [
                        g.link.attr(g.link.SYS / f"5-1:1.{i}", "bInterfaceClass")
                        for i in range(2)
                    ]
                    check(
                        classes == ["02", "0a"]
                        and int(g.link.attr(usb, "bNumInterfaces")) == 2,
                        "not CDC-only",
                    )
                    print(g.utc(), "CDC-only", uid, node, classes)
                    return node
        time.sleep(0.08)
    raise RuntimeError("No matching CDC on slot A")


def open_cdc():
    node = serial_path()
    p = serial.Serial(
        str(node), 115200, timeout=0.55, write_timeout=0.4, exclusive=True
    )
    time.sleep(0.055)
    return p


def install(d, fd, path):
    # Same guarded 64 KiB jobs as Route.flash. Check STOP between jobs.
    blob = target.target_image(path)
    with target.Route(d, fd, 20, slot).owned() as r:
        check(target.job(r) == uid, "unexpected A flash ID")
        for off in range(0, len(blob), 65536):
            g.gate()
            target.job(r, uid, off, blob[off : off + 65536])
        r.call(target.WATCHDOG)
    print(g.utc(), "verified and started", path.name, uid, len(blob))
    time.sleep(0.5)


def interrupt(*args):
    raise InterruptedError("operator interrupt")


def main():
    check(sys.argv[1:] == ["--assigned", "eae324b423a0"], "assigned R43 only")
    live()
    check(
        hashlib.sha256(app.read_bytes()).hexdigest()
        == "4c6538c1f85a98058cd1da1452ef05ffca3d3af6809576475f5ccac7825f4f1b",
        "unreviewed build",
    )
    check(
        target.target_image(app) == target.target_image(app.with_suffix(".elf")),
        "ELF mismatch",
    )
    with g.lock(g.PROBE) as fd:
        d = connect()
        inspect(d, fd)
        live()
        try:
            install(d, fd, app)
            live()
            path = serial_path()
            check(str(path) not in d.ports, "CDC aliases a probe port")
            pad = pins(d, fd, 1)
            check([pad[4] & 31, pad[12] & 31] == [2, 2], "UART0 mux")
            check(
                all(pad[8 * i + 4] & 31 == 31 for i in [4, 5, 20, 21]),
                "reserved pins configured",
            )
            print("GP0/1 UART, GP4/5/20/21 null")
            with g.Control(d, 2) as ctl:
                g.idle(ctl)
                trial.run(open_cdc, lambda: g.bridge(d, ctl, slot))
                g.idle(ctl)
        finally:
            # STOP or failure ends the test. Only restore the attested silent image.
            for sig in (signal.SIGTERM, signal.SIGINT):
                signal.signal(sig, signal.SIG_IGN)
            g.cleaning = True
            try:
                install(d, fd, silent)
                inspect(d, fd)
            finally:
                with g.Control(d, 2) as ctl:
                    g.idle(ctl)
    print(g.utc(), "R43 verified silent release")


if __name__ == "__main__":
    signal.signal(signal.SIGTERM, interrupt)
    main()
