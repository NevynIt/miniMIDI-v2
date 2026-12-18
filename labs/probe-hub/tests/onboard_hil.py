#!/usr/bin/env python3
"""Destructive test-only hub build on the bare RP2040 in stock probe slot 1.
All host interaction is SWD via the assigned stock probe. Never open target USB.
"""

import argparse
import hashlib
import re
import struct
import tempfile
import time
import zlib
from pathlib import Path
from hil import (
    FixedProbe,
    check,
    choose,
    discover,
    event,
    fields,
    launch,
    lock,
    run,
    target_image,
)

LINE, DAP, DEFER, ORPHAN, BUS, CODING, LOOP, LOAD, HANG, STARVE = range(1, 11)
BASE = 0x20040000
SIZE = 696


class Board:
    def __init__(self, r, variant):
        self.r = r
        self.elf = Path(f"build/onboard-{variant}/onboard.elf")
        self.variant = variant
        self.boot = None

    def snapshot(self):
        with tempfile.TemporaryDirectory(dir="/tmp") as name:
            path = Path(name) / "block"
            self.r.call(f"dump_image {path} {BASE} {SIZE}")
            return path.read_bytes()

    def await_boot(self):
        end = time.monotonic() + 5
        while time.monotonic() < end:
            b = self.snapshot()
            (
                state,
                magic,
                boots,
                exit_code,
                phase,
                endpoints,
                failures,
                loops,
                _,
                _,
                _,
                usb,
            ) = struct.unpack_from("<12I", b)
            if magic == 0x48554254 and boots != self.boot and phase == 7:
                check(
                    state == 0 and endpoints == 14 and not failures and not usb,
                    "Bad virtual enumeration",
                )
                self.boot = boots
                event(
                    "boot",
                    boot=boots,
                    virtual_endpoints=endpoints,
                    usb_controller=usb,
                    exit_marker=hex(exit_code),
                )
                return exit_code
            time.sleep(0.1)
        raise RuntimeError("Board failed to start " + b[:64].hex())

    def flash(self):
        blob = target_image(self.elf)
        prior = self.snapshot()
        if struct.unpack_from("<I", prior, 4)[0] == 0x48554254:
            self.boot = struct.unpack_from("<I", prior, 8)[0]
        check(
            b"onboard-" + self.variant.encode() in blob
            and b"PROBE-HUB:RP2040-ZERO" not in blob,
            "Wrong test build",
        )
        # Require a prior positive identification even for a test-only image.
        from link import STATE
        import json

        self.uid = json.loads((STATE / (self.r.d.serial + ".slots.json")).read_text())[
            "1"
        ]
        event(
            "flash",
            result=self.r.flash(self.elf),
            sha256=hashlib.sha256(blob).hexdigest(),
        )
        self.await_boot()
        info = fields(self.ask("INFO"))
        check(
            info["profile"] == "onboard-" + self.variant and info["serial"] == self.uid,
            "Unexpected test board identity",
        )
        event("build", uid=self.uid, reply=self.ask("VERSION"))

    @staticmethod
    def request(op, body=b""):
        check(len(body) <= 96, "Command too long")
        return struct.pack("<II", op, len(body)) + body

    def send(self, op, body=b"", delay=12, restart=False):
        with tempfile.TemporaryDirectory(dir="/tmp") as name:
            req = Path(name) / "req"
            res = Path(name) / "res"
            req.write_bytes(self.request(op, body))
            cmd = f"load_image {req} {BASE+64} bin; mww {BASE} 1"
            if restart:
                self.r.call(cmd)
                return self.await_boot()
            self.r.call(cmd + f"; sleep {delay}; dump_image {res} {BASE} {SIZE}")
            data = res.read_bytes()
        s, magic, boots, _, phase, eps, failures, _, us, n = struct.unpack_from(
            "<10I", data
        )
        check(
            s == 3
            and magic == 0x48554254
            and boots == self.boot
            and phase == 7
            and eps == 14
            and not failures,
            f"Request {op} {body!r} failed: {struct.unpack_from('<12I',data)} load={struct.unpack_from('<20I',data,616)}",
        )
        self.last_us = us
        if op == LOAD:
            self.crc = struct.unpack_from("<3I", data, 48)
            return struct.unpack_from("<20I", data, 616)
        return data[168 : 168 + n]

    def ask(self, line, want=None, op=LINE, delay=12):
        text = self.send(op, (line + "\n").encode(), delay).decode().strip()
        check(
            text.startswith(want or "OK " + line.split()[0]), f"{line} returned {text}"
        )
        return text

    def diag(self):
        return fields(self.ask("DIAG"))

    def idle(self, diag):
        check(
            int(diag["oe"], 16) == int(diag["pulls"], 16) == 0
            and not int(diag["pio0"]) & 1
            and diag["pio1"] == "0",
            f"Unexpected pad state {diag}",
        )
        check(int(diag["stack_free"]) >= 512, "Insufficient stack margin")

    def debug(self):
        with tempfile.TemporaryDirectory(
            dir="/tmp"
        ) as name, tempfile.NamedTemporaryFile() as output:
            req = Path(name) / "request"
            req.write_bytes(self.request(LINE, b"STATUS\n"))
            self.r.call(f"load_image {req} {BASE+64} bin")
            server = launch(self.r, output)
            try:
                # The hub executes in SRAM. Use a software breakpoint there.
                cmds = [
                    "set pagination off",
                    "set confirm off",
                    "target extended-remote 127.0.0.1:3333",
                    "break hub::Hub::command",
                    f"monitor mww {BASE} 1",
                    "continue",
                    "x/i $pc",
                    "print this->slot",
                    "print this->epoch",
                    "x/s $r1",
                    "stepi",
                    "x/i $pc",
                    "delete breakpoints",
                    "detach",
                ]
                trace = run(
                    ["gdb-multiarch", "-nx", "-batch", str(self.elf)]
                    + sum((["-ex", x] for x in cmds), []),
                    self.r.fd,
                    12,
                )
                pc = re.findall(r"=> (0x[0-9a-f]+)", trace)
                check(
                    len(pc) == 2
                    and pc[0] != pc[1]
                    and "Breakpoint 1, hub::Hub::command" in trace
                    and '"STATUS"' in trace
                    and "detached" in trace,
                    trace,
                )
            finally:
                server.terminate()
                server.wait(3)
            if "halted" in self.r.call("echo [rp2040.core0 curstate]"):
                self.r.call("resume")
            b = self.snapshot()
            reply = b[168 : 168 + struct.unpack_from("<I", b, 36)[0]].decode().strip()
            check(reply.startswith("OK STATUS slot=0"), reply)
            event("gdb", pc=pc, reply=reply)

    def isolation(self):
        check(self.send(DAP, b"\0\x04") == b"\0\x062.0.0\0", "Bad DAP version")
        check(self.send(DAP, b"\x02\x01") == b"\x02\0", "Connection without a slot")
        for slot in (1, 2, 3):
            clk = 2 + 4 * (slot - 1)
            mask = 3 << clk
            self.ask(f"SELECT {slot}")
            check(self.send(DAP, b"\x02\x01") == b"\x02\x01", "Connect failed")
            active = self.diag()
            check(
                int(active["oe"], 16) == mask
                and int(active["pulls"], 16) == 2 << clk
                and int(active["pio0"]) & 1,
                "Wrong slot enabled",
            )
            self.ask("BOOTSEL", "ERR BUSY")
            self.ask("DESELECT", "ERR BUSY")
            self.ask(f"RESET {slot}", "ERR BUSY")
            held = []
            for level in (0, 1, 2, 3):
                reply = self.send(DAP, bytes((16, level, 3, 200, 0, 0, 0)))
                sampled = self.send(DAP, bytes([16]) + bytes(6))
                check(
                    reply == sampled == bytes((16, 128 | level)),
                    f"Manual levels changed {reply.hex()}, {sampled.hex()}",
                )
                held.append(reply[1] & 3)
            for request, reply in [
                ("11c0c62d00", "1100"),
                ("1240ffffffffffffffff", "1200"),
                ("1d03089985212729000100", "1d001f"),
                ("05000102", "050007"),
            ]:
                observed = self.send(DAP, bytes.fromhex(request))
                check(
                    observed == bytes.fromhex(reply),
                    f"Unexpected empty-slot DAP response {observed.hex()}",
                )
            check(self.send(DAP, b"\x03") == b"\x03\0", "Disconnect failed")
            self.idle(self.diag())
            self.ask("DESELECT")
            self.ask(f"RESET {slot}", "ERR NO_TARGET")
            elapsed = self.last_us
            idle = self.diag()
            self.idle(idle)
            event(
                "pins",
                slot=slot,
                oe=active["oe"],
                pulls=active["pulls"],
                held=held,
                released=idle["oe"],
                empty_reset_us=elapsed,
            )

        for slot in (1, 2, 3):
            next_slot = slot % 3 + 1
            self.ask(f"SELECT {slot}")
            self.send(DAP, b"\x02\x01")
            prior = self.diag()
            for _ in range(5):
                self.send(DEFER, bytes.fromhex("7e011238ffffffffffffff"))
            st = fields(self.ask("STATUS"))
            check(st["queued"] == "5" and st["active"] == "1", "Expected five packets")
            self.ask(f"SELECT {next_slot}", "ERR BUSY")
            self.ask("RELEASE FORCE")
            self.ask(f"SELECT {next_slot}")
            after = self.diag()
            self.idle(after)
            check(
                int(after["stale"]) - int(prior["stale"]) == 5
                and prior["packets"] == after["packets"],
                "Stale work executed",
            )
            event("discard", from_slot=slot, to_slot=next_slot, queued=5, dispatched=0)
            self.ask("DESELECT")

        self.ask("SELECT 1")
        self.send(DAP, b"\x02\x01")
        self.send(DEFER, bytes.fromhex("7e011208ff"))
        self.send(BUS)
        check(fields(self.ask("STATUS"))["slot"] == "0", "Bus reset failed to deselect")
        self.idle(self.diag())
        self.ask("SELECT 2")
        before = self.diag()
        self.send(ORPHAN, b"\x02\x01")
        check(fields(self.ask("STATUS"))["pending"] == "1", "Orphan reply missing")
        self.ask("RELEASE FORCE")
        time.sleep(0.25)
        st = fields(self.ask("STATUS"))
        after = self.diag()
        check(
            st["slot"] == st["pending"] == "0"
            and int(after["mounts"]) == int(before["mounts"]) + 1,
            "Failed endpoint recovery",
        )
        event("orphan", status=st, mounts=after["mounts"])
        self.idle(after)

        # Stop just the hub's PIO0 SM0 via the stock probe on this bare Pico.
        # A stopped FIFO must fail within the firmware deadline, release the
        # pins and leave the control path alive without a watchdog restart.
        self.ask("SELECT 1")
        self.send(DAP, b"\x02\x01")
        self.r.call("mww 0x50203000 1")  # RP2040 PIO0 CTRL, atomic clear alias
        result = self.send(DAP, b"\x12\x08\xff", delay=45)
        fault_us = self.last_us
        check(result == b"\x12\xff" and 18000 <= fault_us < 50000, "PIO deadline")
        report = self.diag()
        self.idle(report)
        check(int(report["faults"]) == int(after["faults"]) + 1, "Missing FIFO fault")
        self.ask("DESELECT")
        self.ask("SELECT 2")
        self.send(DAP, b"\x02\x01")
        check(self.send(DAP, b"\x12\x08\xff") == b"\x12\0", "PIO did not restart")
        # Force release while the clock is deliberately held high.
        check(self.send(DAP, b"\x10\x03\x03\xc8\0\0\0") == b"\x10\x83", "Held pins")
        self.ask("RELEASE FORCE")
        self.idle(self.diag())
        event("stopped_pio", timeout_us=fault_us, recovered_slot=2, boot=self.boot)

    def recovery(self):
        faults = int(self.diag()["faults"])
        self.ask("BOOTSEL", "OK BOOTSEL", STARVE, 600)
        # A late read of the stranded reply must not retroactively enter ROM.
        check(
            int(self.diag()["faults"]) == faults + 1, "Expected acknowledgement timeout"
        )
        event("unread_ack", boot=self.boot, still_live=True)
        self.send(LOOP)
        self.ask("UART 1 ON")
        check(int(self.diag()["oe"], 16) & 16, "Missing UART TX")
        # Test-only pulls on 2 and 3 outlive an ordinary shutdown of port 1.
        # Check that the release guard blocks the ROM boundary after the ACK.
        self.ask("BOOTSEL")
        time.sleep(0.08)
        pad_failure = self.diag()
        check(
            int(pad_failure["faults"]) == faults + 2
            and pad_failure["pulls"] == "00002200"
            and pad_failure["oe"] == "00000000",
            "Missed residual pull",
        )
        event("blocked_by_pulls", boot=self.boot, diag=pad_failure)
        # Now put all three under firmware control so the shutdown releases all.
        for slot in (1, 2, 3):
            self.ask(f"UART {slot} ON")
        marker = self.send(LINE, b"BOOTSEL\n", restart=True)
        check(marker == 0xB007ACAC, "ROM boundary reached without completed ACK")
        self.idle(self.diag())
        event("rom_intercept", after_ack=True, boot=self.boot)
        self.send(LINE, b"REBOOT\n", restart=True)
        self.idle(self.diag())
        event("reboot", boot=self.boot)
        self.ask("SELECT 3")
        self.send(DAP, b"\x02\x01")
        start = time.monotonic()
        self.send(HANG, restart=True)
        diag = self.diag()
        self.idle(diag)
        check(
            diag["reset"] == "watchdog" and fields(self.ask("STATUS"))["slot"] == "0",
            "Watchdog did not recover",
        )
        event(
            "watchdog", boot=self.boot, host_seconds=round(time.monotonic() - start, 3)
        )

    def coding(self):
        for slot in (1, 2, 3):
            for rate in (57600, 115200):
                self.send(CODING, struct.pack("<BIBBB", slot, rate, 0, 0, 8))
                actual = int(fields(self.ask(f"DIAG {slot}"))["baud"])
                check(abs(actual - rate) < rate // 100, "Wrong line coding")
            event("coding", slot=slot, rates=[57600, 115200])
        self.send(CODING, struct.pack("<BIBBB", 3, 115200, 0, 1, 8))
        self.ask("UART 3 ON", "ERR LINE_CODING")
        self.send(CODING, struct.pack("<BIBBB", 3, 115200, 0, 0, 8))
        self.idle(self.diag())

    def loops(self, ms, stall):
        event(
            "load_plan",
            duration_ms=ms,
            drain_ms=150,
            stall_ms=stall,
            baud=115200,
            bytes_per_s=10880,
            ports=3,
            control_budget_us=50000,
        )
        self.send(LOOP)
        for i in range(1, 4):
            self.send(CODING, struct.pack("<BIBBB", i, 115200, 0, 0, 8))
            self.ask(f"UART {i} ON")
        self.send(LOOP)
        before = [fields(self.ask(f"DIAG {i}")) for i in range(1, 4)]
        d0 = self.diag()
        event("load_start", diag=d0, ports=before)
        vals = self.send(LOAD, struct.pack("<II", ms, stall), ms + 300)
        after = [fields(self.ask(f"DIAG {i}")) for i in range(1, 4)]
        d1 = self.diag()
        event(
            "load_result",
            sent=vals[:3],
            received=vals[3:6],
            positional_mismatch=vals[6:9],
            crc32=[f"{x:08x}" for x in self.crc],
            first_bad=vals[9:12],
            samples=vals[12],
            p99_us=vals[13],
            max_us=vals[14],
            timeouts=vals[15],
            cycles=vals[16],
            resets=vals[17],
            duration_us=vals[18],
            max_gap_us=vals[19],
            diag=d1,
            ports=after,
        )
        for i in range(1, 4):
            self.ask(f"UART {i} OFF")
        self.idle(self.diag())
        for i in range(3):
            check(vals[i] == ms * 1088 // 100, "Wrong stream size")
            for k in ("rx", "tx"):
                check(
                    int(after[i][k]) - int(before[i][k]) == vals[i],
                    f"Port {i+1} {k} mismatch",
                )
            lost = vals[i] - vals[i + 3]
            check(
                lost == int(after[i]["overflow"]) - int(before[i]["overflow"]),
                "Unaccounted loss",
            )
            # A stalled reader creates one gap. Verify the complete prefix and
            # recovered suffix instead of counting shifted bytes as corruption.
            expected = bytes(
                (((j + 1) * 0x9E3779B9) >> 24 & 255) ^ (57 * i) for j in range(vals[i])
            )
            gap = vals[i + 9]
            check(
                zlib.crc32(expected[:gap] + expected[gap + lost :]) == self.crc[i],
                f"Port {i+1} CRC",
            )
            check(
                before[i]["errors"] == after[i]["errors"], f"Port {i+1} framing error"
            )
            if i != 2 or not stall:
                check(vals[i] == vals[i + 3] and not vals[i + 6], f"Port {i+1} corrupt")
            else:
                check(not lost or gap + lost < vals[i] - 32, "Reader failed to recover")
        check(
            vals[12] == 7 * ms // 100
            and vals[14] <= 50000
            and not vals[15]
            and vals[16] == vals[17] == ms // 100,
            "Stress bounds",
        )
        check(int(d1["stale"]) - int(d0["stale"]) == ms // 100, "Queued work leaked")
        check(
            int(d1["faults"]) - int(d0["faults"]) == ms // 100,
            "Unexpected internal fault",
        )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--serial", required=True)
    parser.add_argument("--port", required=True)
    parser.add_argument("--bare-target-assigned", action="store_true", required=True)
    parser.add_argument("--variant", choices=("hub", "pio1", "led"), default="hub")
    parser.add_argument("--seconds", type=int, default=10)
    parser.add_argument("--full", action="store_true")
    parser.add_argument("--stall", type=int, default=0)
    a = parser.parse_args()
    check(1 <= a.seconds <= 120 and 0 <= a.stall <= a.seconds * 500, "Invalid load")
    d = choose(discover(), a.serial, "stock")
    check(d.path == a.port, "Wrong physical port")
    with lock(d.serial) as fd, FixedProbe(d, fd, a.seconds + 20, 1).owned() as r:
        board = Board(r, a.variant)
        board.flash()
        try:
            board.idle(board.diag())
            board.debug()
            if a.full:
                board.isolation()
                board.recovery()
                board.coding()
            board.loops(a.seconds * 1000, a.stall)
            event("complete", diag=board.diag())
        except BaseException:
            # Reset this test-only, verified bare Pico to release any loopbacks.
            from target import WATCHDOG

            r.call(WATCHDOG)
            raise


if __name__ == "__main__":
    main()
