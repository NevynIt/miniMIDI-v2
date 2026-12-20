"""One authorized USB path. Never search/reset by vendor or serial alone."""

import errno
import fcntl
import hashlib
import os
import re
import stat
import subprocess
import tempfile
import time
from pathlib import Path

USB = Path("/sys/bus/usb/devices/3-3")
UID = "E5948D0BD2389D08"
ROM = ("2e8a", "000f", "RP2350 Boot")
SIZE = 16 * 1024 * 1024
STOP = Path("/tmp/minimidi-watch-20261219/STOP")
PRIVATE = Path.home() / ".local" / "state" / "minimidi-r33" / UID


def check(ok, message):
    if not ok:
        raise RuntimeError(message)


def lock():
    PRIVATE.mkdir(mode=0o700, parents=True, exist_ok=True)
    check(
        PRIVATE.stat().st_uid == os.getuid() and PRIVATE.stat().st_mode & 0o077 == 0,
        "private directory",
    )
    handle = (PRIVATE / "usb.lock").open("a")
    fcntl.flock(handle, fcntl.LOCK_EX | fcntl.LOCK_NB)
    return handle


def attr(k):
    return (USB / k).read_text().strip()


def node(path, sysnode):
    st = path.stat()
    dev = (sysnode / "dev").read_text().strip()
    check(
        stat.S_ISCHR(st.st_mode)
        and dev == f"{os.major(st.st_rdev)}:{os.minor(st.st_rdev)}",
        "wrong device node",
    )
    check(os.access(path, os.W_OK | os.R_OK), "device unavailable")
    for fd in Path("/proc").glob("[0-9]*/fd/*"):
        try:
            target = os.readlink(fd)
        except OSError:
            continue
        check(target != str(path), f"{path} held by {fd}")


def route(expected):
    check(USB.resolve().parts[-2:] == ("usb3", "3-3"), "wrong topology")
    check(attr("devpath") == "3" and attr("busnum") == "3", "wrong path")
    address = int(attr("devnum"))
    check(
        (attr("idVendor"), attr("idProduct"), attr("product")) == expected,
        "wrong USB identity",
    )
    check(attr("serial").upper() == UID, "chip ID mismatch")
    check(
        attr("authorized") == "1" and attr("power/runtime_status") == "active",
        "power or access",
    )
    check(
        attr("bmAttributes").strip() == "80"
        and int(attr("bMaxPower").rstrip("mA")) <= 100,
        "check bus power",
    )
    node(Path(f"/dev/bus/usb/003/{address:03d}"), USB)
    check(int(attr("devnum")) == address, "re-enumerated")
    return address


def guard():
    check(not STOP.exists(), "STOP")
    if "R33_CUTOFF" in os.environ:
        check(time.time() < int(os.environ["R33_CUTOFF"]), "physical deadline")


def pico(*args, timeout=15):
    guard()
    a = route(ROM)
    cmd = [
        "picotool",
        *map(str, args),
        "--bus",
        "3",
        "--address",
        str(a),
        "--vid",
        "0x2e8a",
        "--pid",
        "0x000f",
        "--ser",
        UID,
    ]
    result = subprocess.run(
        cmd, check=False, capture_output=True, text=True, timeout=timeout
    )
    if result.returncode:
        raise RuntimeError(result.stdout[-500:] + result.stderr[-500:])
    return result.stdout.strip()


def identify():
    info = pico("info", "-d")
    for label, expected in {
        "type": "RP2350",
        "package": "QFN80",
        "chipid": "0x" + UID.lower(),
        "flash size": "16384K",
        "current cpu": "ARM",
        "secure boot": "0",
    }.items():
        check(
            re.search(rf"^\s*{label}:\s*{expected}\s*$", info, re.MULTILINE),
            f"unexpected {label}",
        )
    print(
        f"3-3 BOOTSEL address {route(ROM)}, RP2350 QFN80 {UID}, flash {SIZE}, {attr('bMaxPower')}",
        flush=True,
    )


def backup():
    identify()
    check("there is no partition table" in pico("partition", "info"), "partitioned")
    path = PRIVATE / "original.bin"
    check(not path.exists(), "preserve existing backup")
    temp = PRIVATE / "initial-read.bin"
    check(not temp.exists(), "partial save exists")
    print("reading original flash", flush=True)
    print(pico("save", "-a", "-v", temp, timeout=140)[-160:])
    check(temp.stat().st_size == SIZE, "incorrect flash size")
    identify()
    data = temp.read_bytes()
    with temp.open("rb") as f:
        os.fsync(f.fileno())
    sha = hashlib.sha256(data).hexdigest()
    temp.chmod(0o400)
    temp.rename(path)
    (PRIVATE / "original.sha256").write_text(f"{sha}  original.bin\n")
    print("original saved", path, sha, "non-ff bytes", SIZE - data.count(255))


CDC = ("2e8a", "0009", "miniMIDI R33")
BUILD = Path(__file__).resolve().parents[1] / "build-r33"


def wait_usb(old, expected, seconds=15):
    until = time.monotonic() + seconds
    while time.monotonic() < until:
        try:
            if (
                int(attr("devnum")) != old
                and (USB / "serial").exists()
                and (USB / "product").exists()
                and attr("power/runtime_status") == "active"
            ):
                a = route(expected)
                if expected == ROM:
                    identify()
                else:
                    print(
                        f"3-3 CDC address {a}, {UID} at {attr('bMaxPower')}",
                        flush=True,
                    )
                return a
        except OSError as err:
            if err.errno not in (errno.ENOENT, errno.ENODEV, errno.ENXIO):
                raise
        except ValueError:
            pass
        time.sleep(0.025)
    raise RuntimeError(f"No {expected[-1]} on 3-3 after address {old}")


def connect():
    import serial

    addr = route(CDC)
    until = time.monotonic() + 3
    while time.monotonic() < until:
        ttys = list(USB.glob("3-3:*/tty/ttyACM*"))
        if ttys:
            check(len(ttys) == 1, "ambiguous CDC")
            t = ttys[0]
            for root in (Path("/dev/lab-serial"), Path("/dev")):
                path = root / t.name
                if path.exists() and os.access(path, os.R_OK | os.W_OK):
                    node(path, t)
                    check(addr == route(CDC), "CDC changed")
                    port = serial.Serial(
                        str(path),
                        115200,
                        timeout=0.12,
                        write_timeout=0.3,
                        exclusive=True,
                    )
                    st = os.fstat(port.fileno())
                    check(
                        (t / "dev").read_text().strip()
                        == f"{os.major(st.st_rdev)}:{os.minor(st.st_rdev)}",
                        "tty changed",
                    )
                    check(addr == route(CDC), "USB changed")
                    print("serial", path, flush=True)
                    return port
        time.sleep(0.025)
    raise RuntimeError("no matching accessible tty on 3-3")


def request(port, line, seconds=1.5):
    port.write((line + "\n").encode())
    until = time.monotonic() + seconds
    result = b""
    while time.monotonic() < until:
        result += port.readline()
        if result.endswith(b"\n"):
            print(result.decode().strip(), flush=True)
            return result.decode().strip()
    raise RuntimeError(f"missing response to {line}")


def info(port, image):
    message = request(port, "INFO")
    check(
        message.startswith(f"R33 uid={UID} image={image} "), "wrong firmware or serial"
    )
    return message


def to_rom(port):
    addr = route(CDC)
    check(request(port, "BOOTSEL") == "R33 BOOTSEL", "missing acknowledgement")
    port.close()
    wait_usb(addr, ROM)


RAM_SHA = {
    "rescue": "17830cc377d6b702ab0cfb09127081c37b3c5e74c743a4b46de58804736cb285",
    "ram33": "54a71b9b658a52125ee17e5c266c76c3557cc35c945bfcd10fabb00a01205a7b",
}


def verify_ram(name):
    import struct

    check(name in RAM_SHA, "unrecognized RAM image")
    path = BUILD / (name + ".uf2")
    data = path.read_bytes()
    check(len(data) % 512 == 0 and 0 < len(data) <= 1024 * 1024, "RAM UF2 length")
    for i in range(len(data) // 512):
        header = struct.unpack_from("<8I", data, i * 512)
        check(
            header
            == (
                0x0A324655,
                0x9E5D5157,
                0x2000,
                0x20000000 + 256 * i,
                256,
                i,
                len(data) // 512,
                0xE48BFF59,
            ),
            "not contiguous RP2350 ARM-S RAM UF2",
        )
        check(
            struct.unpack_from("<I", data, i * 512 + 508)[0] == 0x0AB16F30, "UF2 footer"
        )
    check(hashlib.sha256(data).hexdigest() == RAM_SHA[name], "unexpected RAM image")
    return path


def ram(name):
    path = verify_ram(name)
    identify()
    addr = route(ROM)
    start = time.monotonic()
    print(pico("load", "-v", "-x", path)[-160:], flush=True)
    a = wait_usb(addr, CDC, 6)
    return a, start


def trial(mode):
    check(mode in ("command", "stall", "no-open"), "invalid rescue request")
    a, start = ram("rescue")
    if mode != "no-open":
        with connect() as port:
            info(port, "rescue")
            if mode == "command":
                to_rom(port)
            else:
                check(mode == "stall", "invalid trial")
                check(request(port, "STALL") == "R33 STALL", "stall not acknowledged")
    if mode != "command":
        wait_usb(a, ROM)
    print(f"{mode} load-to-return {time.monotonic() - start:.3f}s", flush=True)


APP_BYTES = 14 * 4096
APP_SHA = "219967ea5aa53d5e7174efb2542bfbafdee41d3c85a0e0a00aa7eefaf25cb230"


def read_flash(offset, n):
    check(0 <= offset < offset + n <= SIZE, "bad flash range")
    with tempfile.TemporaryDirectory(dir=PRIVATE) as folder:
        f = Path(folder) / "read.bin"
        pico(
            "save",
            "-r",
            hex(0x10000000 + offset),
            hex(0x10000000 + offset + n),
            f,
            timeout=20,
        )
        check(f.stat().st_size == n, "short read")
        return f.read_bytes()


def verify_app():
    identify()
    check("there is no partition table" in pico("partition", "info"), "partitioned")
    actual = hashlib.sha256(read_flash(0, APP_BYTES)).hexdigest()
    check(actual == APP_SHA, "unrecognized application, staying in ROM")
    print("verified installed SHA-256", actual, flush=True)


def resume():
    verify_app()
    addr = route(ROM)
    pico("reboot", "-a")
    wait_usb(addr, CDC, 6)
    with connect() as port:
        info(port, "fm33")
        guard()
        check(request(port, "KEEP") == "R33 KEEP", "no confirmation")
        check("confirmed=1" in info(port, "fm33"), "unconfirmed")


def main():
    import sys

    os.umask(0o077)
    check(len(sys.argv) == 2, "use status, bootsel, verify or resume")
    mode = sys.argv[1]
    with lock():
        guard()
        if mode == "resume":
            return resume()
        if mode == "verify":
            return verify_app()
        check(mode in ("status", "bootsel"), "unknown request")
        with connect() as port:
            info(port, "fm33")
            if mode == "bootsel":
                to_rom(port)


if __name__ == "__main__":
    main()
