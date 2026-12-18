"""Linux USB discovery, ownership and bounded control transactions."""

from contextlib import contextmanager
import fcntl
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile
import time
from typing import NamedTuple

import serial

SYS = Path("/sys/bus/usb/devices")
STATE = Path(os.environ.get("PROBE_STATE", Path.home() / ".local/state/probe-hub"))


class Error(RuntimeError):
    def __init__(self, message, code=2):
        super().__init__(message)
        self.code = code


def check(ok, message, code=2):
    if not ok:
        raise Error(message, code)


def attr(p, name):
    try:
        return (p / name).read_text().strip()
    except OSError:
        return ""


class USB(NamedTuple):
    path: str
    bus: str
    addr: str
    serial: str
    kind: str
    ports: tuple = ()


def discover(root=SYS):
    result = []
    for path in root.glob("[0-9]*-*"):
        if ":" in path.name or attr(path, "idVendor") != "2e8a":
            continue
        pid = attr(path, "idProduct")
        if pid not in ("0003", "000c"):
            continue
        bus, addr = attr(path, "busnum"), attr(path, "devnum")
        sn = attr(path, "serial").upper()
        if not (bus.isdecimal() and addr.isdecimal()):
            continue
        kind = "rom" if pid == "0003" else "stock"
        ports = []
        if pid == "000c":
            if attr(path, "product") == "Pico Debug Hub (CMSIS-DAP)":
                kind = "hub"
                for i, label in enumerate(
                    ["Probe Control"] + [f"Target {i} UART" for i in range(1, 4)]
                ):
                    iface = root / f"{path.name}:1.{2*i+1}"
                    if (
                        attr(iface, "interface") != label
                        or attr(iface, "bInterfaceClass") != "02"
                    ):
                        break
                    names = list(iface.glob("tty/ttyACM*"))
                    if len(names) != 1:
                        break
                    candidates = [
                        p / names[0].name
                        for p in (Path("/dev/lab-serial"), Path("/dev"))
                    ]
                    nodes = [p for p in candidates if p.is_char_device()]
                    if not nodes:
                        break
                    ports.append(str(nodes[0]))
            elif attr(path, "product") != "Debugprobe on Pico (CMSIS-DAP)":
                kind = "unknown"
        if addr == attr(path, "devnum"):
            result.append(USB(path.name, bus, addr, sn, kind, tuple(ports)))
    return result


def choose(devices, serial_id=None, kind="hub"):
    matches = [
        d
        for d in devices
        if d.kind == kind and (serial_id is None or d.serial == serial_id.upper())
    ]
    check(
        len(matches) == 1,
        f"Expected one {kind}, found {len(matches)}. Specify --serial.",
    )
    d = matches[0]
    validate_serial(d.serial)
    check(
        sum(x.serial == d.serial for x in devices if x.kind != "rom") == 1,
        "Duplicate probe serial",
    )
    if kind == "hub":
        check(len(d.ports) == 4 and len(set(d.ports)) == 4, "Incomplete USB interfaces")
    return d


def validate_serial(sn):
    check(
        re.fullmatch(r"[0-9A-F]{16}", sn) and sn not in ("0" * 16, "F" * 16),
        "Invalid probe identifier",
    )


@contextmanager
def lock(sn, control_timeout=None):
    validate_serial(sn)
    # Independent of the journal location. Children inherit this descriptor,
    # even if a SIGKILL prevents the supervising CLI from running cleanup.
    suffix = "" if control_timeout is None else "-control"
    path = Path("/tmp") / f"minimidi-probe-{sn}{suffix}.lock"
    with os.fdopen(
        os.open(path, os.O_CREAT | os.O_RDWR | os.O_NOFOLLOW, 0o600), "r+"
    ) as f:
        end = time.monotonic() + (control_timeout or 0)
        while True:
            try:
                fcntl.flock(f, fcntl.LOCK_EX | fcntl.LOCK_NB)
                break
            except BlockingIOError:
                if time.monotonic() >= end:
                    raise Error("BUSY: another client owns the probe", 3)
                time.sleep(0.005)
        yield f.fileno()


def save(path, data):
    path.parent.mkdir(mode=0o700, parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile("w", dir=path.parent, delete=False) as f:
        json.dump(data, f)
        f.flush()
        os.fsync(f.fileno())
    os.replace(f.name, path)
    fd = os.open(path.parent, os.O_DIRECTORY)
    try:
        os.fsync(fd)
    finally:
        os.close(fd)


def child_guard():
    # Bound a managed debugger to its supervisor even on SIGKILL. The inherited
    # flock prevents a second owner during signal delivery and process teardown.
    import ctypes
    import signal

    libc = ctypes.CDLL(None)
    parent = os.getpid()

    def before_exec():
        if libc.prctl(1, signal.SIGKILL, 0, 0, 0) or os.getppid() != parent:
            os._exit(125)

    return before_exec


def run(args, fd, timeout, **kwargs):
    try:
        p = subprocess.run(
            args,
            pass_fds=(fd,),
            preexec_fn=child_guard(),
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            text=True,
            timeout=timeout,
            **kwargs,
        )
    except subprocess.TimeoutExpired as e:
        raise Error(f"Timed out running {args[0]}", 4) from e
    check(p.returncode == 0, f"{args[0]} failed: {p.stdout[-1600:]}", 5)
    return p.stdout


def fields(msg):
    return dict(word.split("=", 1) for word in msg.split()[2:] if "=" in word)


class Control:
    def __init__(self, device, timeout):
        self.device = device
        self.timeout = timeout

    def __enter__(self):
        # A query may run during a long OpenOCD operation. Serialize just the
        # CDC transactions so two readers cannot consume each other's lines.
        self.transaction = lock(self.device.serial, self.timeout)
        self.transaction.__enter__()
        try:
            return self.open()
        except BaseException:
            self.transaction.__exit__(None, None, None)
            raise

    def open(self):
        d = self.device
        self.port = serial.Serial(
            d.ports[0],
            115200,
            timeout=min(0.1, self.timeout),
            write_timeout=self.timeout,
            exclusive=True,
        )
        try:
            check(choose(discover(), d.serial) == d, "Probe changed during open")
            self.port.reset_input_buffer()
            info = fields(self.ask("INFO"))
            check(
                info.get("serial") == d.serial
                and info.get("board") == "waveshare_rp2040_zero",
                "Control identity mismatch",
            )
        except BaseException:
            self.port.close()
            raise
        return self

    def __exit__(self, *exc):
        try:
            self.port.close()
        finally:
            self.transaction.__exit__(*exc)

    def ask(self, line):
        self.port.write((line + "\n").encode("ascii"))
        end = time.monotonic() + self.timeout
        reply = bytearray()
        while time.monotonic() < end and len(reply) < 512:
            reply.extend(self.port.read_until(b"\n", 512 - len(reply)))
            if reply.endswith(b"\n"):
                msg = reply.decode("ascii").strip()
                if msg.startswith("ERR "):
                    raise Error(msg, 3 if msg == "ERR BUSY" else 5)
                check(
                    msg.split()[:2] == ["OK", line.split()[0]],
                    f"Unexpected response {msg!r}",
                )
                return msg
        raise Error("Missing or incomplete reply to " + line, 4)
