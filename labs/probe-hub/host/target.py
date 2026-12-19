"""Stock OpenOCD, fixed-slot commissioning and RP2040 flash/readback."""

from contextlib import contextmanager
import json
import re
from pathlib import Path
import struct
import subprocess
import tempfile
import time

from link import (
    STATE,
    Control,
    Error,
    check,
    choose,
    discover,
    fields,
    run,
    save,
    validate_serial,
)

AGENT = Path(__file__).with_name("rp2040-agent.bin")
BASE = 0x10000000
LIMIT = 2 * 1024 * 1024
WATCHDOG = (
    "mww 0x40058000 0; mww 0x4005801c 0; mww 0x40010008 0x1fffc; "
    "mww 0x40058004 100000; mww 0x40058000 0x40000000"
)


def target_image(path):
    path = Path(path)
    blob = path.read_bytes()
    if path.suffix == ".elf":
        check(
            len(blob) >= 52
            and blob[:6] == b"\x7fELF\x01\x01"
            and blob[18:20] == b"\x28\x00",
            "Expected ARM ELF32",
        )
        offset = struct.unpack_from("<I", blob, 28)[0]
        stride, num = struct.unpack_from("<HH", blob, 42)
        check(
            stride >= 32 and offset + stride * num <= len(blob),
            "Invalid ELF header table",
        )
        pages = {}
        for i in range(num):
            typ, start, _, addr, size = struct.unpack_from(
                "<5I", blob, offset + stride * i
            )
            if typ != 1 or not size:
                continue
            check(
                addr not in pages
                and start + size <= len(blob)
                and BASE <= addr
                and addr + size <= BASE + LIMIT,
                "ELF segment outside target flash",
            )
            pages[addr] = blob[start : start + size]
    elif path.suffix == ".uf2":
        from update import validate_blocks

        pages = {BASE: validate_blocks(blob)}
    elif path.suffix == ".bin":
        pages = {BASE: blob}
    else:
        raise Error("Expected .elf, .uf2 or .bin")
    check(BASE in pages, "Missing RP2040 boot block")
    data = bytearray()
    for addr, b in sorted(pages.items()):
        check(addr >= BASE + len(data), "Overlapping segments")
        data.extend(b"\xff" * (addr - BASE - len(data)))
        data.extend(b)
    check(
        256 <= len(data) <= LIMIT and b"PROBE-HUB:RP2040-ZERO:" not in data,
        "Not a target image",
    )
    if path.suffix == ".elf":
        # Match the SDK UF2 converter's last partial page so the same fixture
        # flashed from either format has exactly one readback digest.
        data.extend(bytes(-len(data) % 256))
    return bytes(data) + b"\xff" * (-len(data) % 4096)


def record_id(path, slot, uid):
    validate_serial(uid)
    check(len(set(bytes.fromhex(uid))) > 1, "Unusable flash ID")
    table = json.loads(path.read_text()) if path.exists() else {}
    key = str(slot)
    check(table.get(key, uid) == uid, f"Slot {slot} changed identity")
    check(
        all(k == key or v != uid for k, v in table.items()),
        "Board previously seen in a different slot",
    )
    if key not in table:
        table[key] = uid
        save(path, table)


def ocd_args(sn, debug=False):
    validate_serial(sn)
    return [
        "openocd",
        "-f",
        "interface/cmsis-dap.cfg",
        "-c",
        "adapter serial " + sn,
        "-f",
        "target/rp2040.cfg",
        "-c",
        "adapter speed 3000; bindto 127.0.0.1; "
        "tcl_port disabled; telnet_port disabled; gdb_port "
        + ("3333" if debug else "disabled"),
    ]


def ocd(sn, fd, t, commands):
    out = run(
        ocd_args(sn) + ["-c", "init; " + commands + "; echo HUB_DONE; shutdown"], fd, t
    )
    check(
        "HUB_DONE" in out and "Error:" not in out, "OpenOCD failed: " + out[-1500:], 5
    )
    return out


class Route:
    def __init__(self, d, fd, t, slot):
        self.d, self.fd, self.t, self.slot = d, fd, t, slot
        self.epoch = None

    def check(self):
        check(choose(discover(), self.d.serial) == self.d, "Probe changed")
        with Control(self.d, self.t) as c:
            status = fields(c.ask("STATUS"))
            check(
                status.get("slot") == str(self.slot)
                and status.get("epoch") == self.epoch
                and status.get("active") == "0"
                and status.get("pending") == "0"
                and status.get("queued") == "0",
                "Slot ownership changed or DAP work outstanding",
                3,
            )

    def call(self, commands):
        self.check()
        return ocd(self.d.serial, self.fd, self.t, commands)

    @contextmanager
    def owned(self):
        with Control(self.d, self.t) as c:
            st = fields(c.ask("STATUS"))
            check(st["slot"] in ("0", str(self.slot)), "Another slot is selected", 3)
            chosen = fields(c.ask(f"SELECT {self.slot}"))
            check(chosen["slot"] == str(self.slot), "Wrong selection")
            self.epoch = chosen["epoch"]
        try:
            self.check()
            yield self
        finally:
            # Never release a successor's session, or auto-resume/reset on failure.
            if choose(discover(), self.d.serial) == self.d:
                with Control(self.d, self.t) as c:
                    st = fields(c.ask("STATUS"))
                    if st["epoch"] == self.epoch and st["slot"] == str(self.slot):
                        c.ask(
                            "RELEASE FORCE"
                            if st["active"] == "1"
                            or st["queued"] != "0"
                            or st["pending"] != "0"
                            else "DESELECT"
                        )

    def debug(self):
        self.check()
        print(
            f"Slot {self.slot}. GDB: target extended-remote 127.0.0.1:3333", flush=True
        )
        from link import child_guard

        with subprocess.Popen(
            ocd_args(self.d.serial, True)
            + ["-c", "gdb_memory_map disable; gdb_flash_program disable; init"],
            pass_fds=(self.fd,),
            preexec_fn=child_guard(),
        ) as server:
            try:
                check(server.wait() == 0, "OpenOCD exited with error", 5)
            except KeyboardInterrupt:
                server.terminate()
                try:
                    server.wait(2)
                except subprocess.TimeoutExpired:
                    server.kill()

    def flash(self, path):
        blob = target_image(path)
        # UID is sampled with both cores stopped. Each erase is gated by a second
        # equality check inside the same SRAM routine that calls the ROM eraser.
        uid = job(self)
        record_id(STATE / (self.d.serial + ".slots.json"), self.slot, uid)
        for offset in range(0, len(blob), 65536):
            job(self, uid, offset, blob[offset : offset + 65536])
        # Launch only after every chunk has been read back.
        self.call(WATCHDOG)
        time.sleep(0.15)
        return f"verified slot={self.slot} uid={uid} bytes={len(blob)}"


def job(route, uid=None, offset=0, data=b""):
    with tempfile.TemporaryDirectory(dir="/tmp") as name:
        tmp = Path(name)
        (tmp / "agent").write_bytes(AGENT.read_bytes())
        (tmp / "params").write_bytes(
            struct.pack(
                "<III8s8sI",
                int(bool(data)),
                offset,
                len(data),
                bytes.fromhex(uid) if uid else bytes(8),
                bytes(8),
                0xFFFFFFFF,
            )
        )
        setup = (
            "targets rp2040.core1; halt; targets rp2040.core0; halt; mww 0x40058000 0; "
        )
        setup += f"load_image {tmp}/agent 0x20000000 bin; load_image {tmp}/params 0x20000f00 bin; "
        if data:
            (tmp / "chunk").write_bytes(data)
            setup += f"load_image {tmp}/chunk 0x20010000 bin; "
        setup += (
            "reg primask 1; reg control 0; reg xpsr 0x01000000; reg msp 0x2000ff00; "
            "resume 0x20000000; wait_halt 5000; "
        )
        setup += f"dump_image {tmp}/result 0x20000f00 32"
        if data:
            setup += f"; dump_image {tmp}/verify {BASE+offset:#x} {len(data)}"
        route.call(setup)
        result = (tmp / "result").read_bytes()
        observed = result[20:28].hex().upper()
        check(
            len(result) == 32
            and result[28:] == bytes(4)
            and (not uid or observed == uid),
            f"RP2040 identity or SRAM operation failed ({observed})",
            5,
        )
        if data:
            check((tmp / "verify").read_bytes() == data, "Readback mismatch", 5)
        return observed


def yd_command(d, slot, t, command):
    """Keep the identity check and the command on one exclusive target UART."""
    import serial

    check(command in ("id", "reboot", "bootsel"), "Expected id, reboot or bootsel")
    with serial.Serial(
        d.ports[slot], 115200, timeout=t, write_timeout=t, exclusive=True
    ) as p:
        check(choose(discover(), d.serial) == d, "Probe changed")
        with Control(d, t) as c:
            check(
                fields(c.ask(f"DIAG {slot}"))["enabled"] == "1",
                "Confirm wiring first with probe uart <slot> on",
            )
        p.reset_input_buffer()
        p.write(b"?")
        identity = parse_role(d, slot, p.read_until(size=80))
        if command == "id":
            return identity
        # A lost acknowledgement can also mean the target already reset.
        # Never retry a reset or enter the probe's own update path here.
        request = (command + "\n").encode("ascii")
        p.write(request)
        check(
            p.read_until(size=80) == b"OK " + request,
            "Missing YD acknowledgement. Check target state before retrying.",
        )
        return f"{identity} acknowledged={command}"


def read_role(d, slot, t):
    return yd_command(d, slot, t, "id")


def parse_role(d, slot, reply):
    m = re.fullmatch(rb"YD role=([ABC-]) id=([0-3]) uid=([0-9A-Fa-f]{16})\n", reply)
    check(m, "Missing or malformed YD fixture reply")
    role, code, uid = (v.decode() for v in m.groups())
    check(role == "ACB-"[int(code)], "Inconsistent YD role reply")
    uid = uid.upper()
    check(len(set(bytes.fromhex(uid))) > 1, "Unusable flash ID")
    path = STATE / (d.serial + ".slots.json")
    if path.exists():
        slots = json.loads(path.read_text())
        known = slots.get(str(slot))
        check(not known or uid == known.upper(), "UART UID differs from SWD slot")
        check(
            all(k == str(slot) or v.upper() != uid for k, v in slots.items()),
            "UART UID belongs to another SWD slot",
        )
    return f"slot={slot} role={role} id={code} uid={uid}"


def monitor(d, slot, t):
    import serial
    import sys

    with serial.Serial(d.ports[slot], 115200, timeout=0.25, exclusive=True) as p:
        check(choose(discover(), d.serial) == d, "Probe changed")
        with Control(d, t) as c:
            check(
                fields(c.ask(f"DIAG {slot}"))["enabled"] == "1",
                "Confirm wiring first with probe uart <slot> on",
            )
        while True:
            buf = p.read(p.in_waiting or 1)
            if buf:
                sys.stdout.buffer.write(buf)
                sys.stdout.buffer.flush()
