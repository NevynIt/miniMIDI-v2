#!/usr/bin/env python3
"""Interrupt the real CLI and USB transport on the assigned hub with the slot 1 fixture."""

import argparse
from contextlib import contextmanager
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import time
import usb.core
import usb.util
from hil import (
    ELF,
    Control,
    Error,
    Route,
    check,
    choose,
    compare,
    discover,
    event,
    fields,
    lock,
    sample,
    run,
)


def wait(test, seconds=5):
    end = time.monotonic() + seconds
    while time.monotonic() < end:
        value = test()
        if value:
            return value
        time.sleep(0.01)
    raise Error("Timeout waiting for hardware transition", 4)


def idle(c):
    state = fields(c.ask("STATUS"))
    check(
        all(state[k] == "0" for k in ("slot", "active", "queued", "pending")),
        str(state),
    )
    diag = fields(c.ask("DIAG"))
    check(diag["oe"] == diag["pulls"] == "00000000", str(diag))
    return diag


def snapshot(d, fd):
    with Route(d, fd, 10, 1).owned() as r:
        return sample(r)


def busy(c, command):
    try:
        c.ask(command)
    except Error as e:
        check(e.code == 3, str(e))
    else:
        raise Error(f"Allowed {command} during active debug")


@contextmanager
def process(args, ready):
    with tempfile.NamedTemporaryFile() as log:
        proc = subprocess.Popen(
            args, stdin=subprocess.PIPE, stdout=log, stderr=subprocess.STDOUT
        )

        def started():
            text = Path(log.name).read_text(errors="replace")
            check(proc.poll() is None, text[-800:])
            return ready in text

        try:
            wait(started, 10)
            yield proc
        finally:
            proc.kill()
            proc.wait(5)
            proc.stdin.close()


def halted(d):
    # The real CLI must own the lock itself in this test. SIGKILL bypasses
    # its normal cleanup and should also kill the supervised OpenOCD.
    cli = ["host/probe", "--serial", d.serial]
    with lock(d.serial) as fd:
        before = snapshot(d, fd)
    with tempfile.TemporaryDirectory(dir="/tmp") as name:
        image = Path(name) / "witness"
        with process(cli + ["debug", "1"], "Listening on port 3333") as supervisor:
            gdb = [
                "gdb-multiarch",
                "-nx",
                "-q",
                str(ELF),
                "-ex",
                "set pagination off",
                "-ex",
                "target extended-remote 127.0.0.1:3333",
                "-ex",
                "monitor halt",
                "-ex",
                f"monitor dump_image {image} 0x20040000 12",
                "-ex",
                "echo HALTED\\n",
            ]
            with process(gdb, "HALTED"):
                magic, boot, beat = struct.unpack("<III", image.read_bytes())
                check(magic == 0x48554231 and boot == before["boot"], "Wrong fixture")
                time.sleep(2)
                for command in (["select", "2"], ["release", "force"], ["reset", "1"]):
                    p = subprocess.run(cli + command, capture_output=True, timeout=5)
                    check(p.returncode == 3 and b"BUSY" in p.stderr, "Lost ownership")
                st = fields(
                    subprocess.check_output(cli + ["status"], text=True, timeout=5)
                )
                check(st["slot"] == st["active"] == "1", str(st))
                event("quiet", state=st, busy=3, boot=boot, beat=beat)
                supervisor.kill()
                supervisor.wait(5)

    def reclaim():
        try:
            with lock(d.serial):
                return True
        except Error as e:
            if e.code != 3:
                raise
            return False

    # The child holds the inherited lock until it tears down.
    wait(reclaim)
    with lock(d.serial) as fd:
        with Control(d, 2) as c:
            st = fields(c.ask("STATUS"))
            check(st["slot"] == st["active"] == "1", str(st))
            busy(c, "SELECT 2")
            c.ask("RELEASE FORCE")
            idle(c)
        with Route(d, fd, 10, 1).owned() as r:
            after = sample(r)
            check(
                after["boot"] == boot and after["beat"] == beat,
                "Unintended resume or restart",
            )
            check("halted" in r.call("echo [rp2040.core0 curstate]"), "Core running")
            event("released_halted", boot=boot, beat=beat)
            # Intentional operator resume, separate from the release itself.
            r.call("resume")
            live = sample(r)
            compare(after, live)
            event("resumed", boot=boot, beat=live["beat"])


def usb_client(sn, path, addr, mode):
    d = choose(discover(), sn)
    check((d.path, d.addr) == (path, addr), "USB route changed")

    dev = usb.core.find(
        idVendor=0x2E8A, idProduct=0xC, bus=int(d.bus), address=int(d.addr)
    )
    check(dev and dev.serial_number == d.serial, "Wrong USB device")
    try:
        usb.util.claim_interface(dev, 0)
        if mode == "abandon":
            dev.write(1, b"\x02\x01", 1000)
        elif mode == "query":
            dev.write(1, b"\x00\x04", 1000)
            print(bytes(dev.read(0x81, 64, 1000)).hex())
        else:
            raise Error("Bad request")
    finally:
        usb.util.dispose_resources(dev)


def packet(d, fd, mode):
    # In containers a long-lived libusb context can retain the old address
    # after re-enumeration. Use a fresh client with the inherited owner lock.
    code = "import sys; sys.path.insert(0,'tests'); from session_hil import usb_client; usb_client(*sys.argv[1:])"
    return run(
        [sys.executable, "-c", code, d.serial, d.path, d.addr, mode], fd, 5
    ).strip()


def orphan(d, fd, slot):
    before = snapshot(d, fd)
    with Control(d, 2) as c:
        initial = idle(c)
        c.ask(f"SELECT {slot}")
        packet(d, fd, "abandon")
        st = fields(c.ask("STATUS"))
        check(
            st["active"] == st["pending"] == "1",
            "Expected undelivered Connect response",
        )
        diag = fields(c.ask("DIAG"))
        clk = 2 + 4 * (slot - 1)
        check(
            int(diag["oe"], 16) == 3 << clk and int(diag["pulls"], 16) == 2 << clk,
            "Wrong pins",
        )
        busy(c, f"SELECT {slot%3+1}")
        t = time.monotonic()
        c.ask("RELEASE FORCE")
        busy(c, f"SELECT {slot%3+1}")

    def returned():
        devices = discover()
        if any(
            x.path == d.path
            and x.addr != d.addr
            and x.serial == d.serial
            and len(x.ports) == 4
            for x in devices
        ):
            return choose(devices, d.serial)

    fresh = wait(returned, 10)
    check(fresh.path == d.path, "Hub moved")
    with Control(fresh, 2) as c:
        end = idle(c)
        check(int(end["mounts"]) == int(initial["mounts"]) + 1, "Missing reconnect")
        ms = round((time.monotonic() - t) * 1000, 3)
        c.ask(f"SELECT {slot%3+1}")
        try:
            data = bytes.fromhex(packet(fresh, fd, "query"))
            check(data == b"\x00\x062.0.0\0", "Old reply leaked to next client")
        finally:
            c.ask("DESELECT")
        idle(c)
    compare(before, snapshot(fresh, fd))
    event(
        "orphan",
        slot=slot,
        oe=diag["oe"],
        pulls=diag["pulls"],
        old=d.addr,
        new=fresh.addr,
        recovery_ms=ms,
        first_reply=data.hex(),
        mounts=end["mounts"],
    )
    return fresh


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--assigned", action="store_true", required=True)
    p.add_argument("--serial", required=True)
    p.add_argument("--port", required=True)
    a = p.parse_args()
    d = choose(discover(), a.serial)
    check(d.path == a.port, "Wrong port")
    with Control(d, 2) as c:
        idle(c)
        event(
            "plan",
            build=c.ask("VERSION"),
            slots=[1, 2, 3],
            hold_s=2,
            reconnect_timeout_s=10,
        )
    halted(d)
    with lock(d.serial) as fd:
        for slot in (1, 2, 3):
            d = orphan(d, fd, slot)
        with Control(d, 2) as c:
            event("complete", diag=idle(c))
