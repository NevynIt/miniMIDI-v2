"""Probe-only UF2 validation and update journal. Never use global picotool -f."""

import hashlib
import json
from pathlib import Path
import re
import struct
import tempfile
import time

from link import (
    SYS,
    STATE,
    attr,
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

BASELINE = (
    Path(__file__).resolve().parents[1]
    / "artifacts/baseline/debugprobe-v2.3.1-pico.uf2"
)
STOCK_SHA256 = "62a3e61fcd59aa1d81589e94e89568a7c1bd32e40a46455f31a55e2447a8362f"


def validate_blocks(blob):
    check(0 < len(blob) <= 4194304 and len(blob) % 512 == 0, "Invalid UF2 length")
    payload = bytearray()
    for i in range(len(blob) // 512):
        off = 512 * i
        header = struct.unpack_from("<8I", blob, off)
        check(
            header
            == (
                0x0A324655,
                0x9E5D5157,
                0x2000,
                0x10000000 + i * 256,
                256,
                i,
                len(blob) // 512,
                0xE48BFF56,
            )
            and blob[off + 508 : off + 512] == b"\x30\x6f\xb1\x0a",
            "Invalid RP2040 flash block",
        )
        payload.extend(blob[off + 32 : off + 288])
    return bytes(payload)


def validate(blob):
    payload = validate_blocks(blob)
    tags = re.findall(rb"PROBE-HUB:RP2040-ZERO:([\w.-]{1,68})!", payload)
    check(len(tags) == 1, "Expected exactly one Zero hub build marker")
    return tags[0].decode("ascii")


def image(path):
    blob = Path(path).read_bytes()
    tag = validate(blob)
    digest = hashlib.sha256(blob).hexdigest()
    manifest = Path(str(path) + ".sha256")
    check(
        manifest.is_file() and manifest.read_text().strip() == digest,
        "Missing or incorrect build checksum",
    )
    return tag, blob, digest


class Updater:
    def __init__(
        self, sn, fd, timeout, scan=discover, runner=run, control=Control, state=STATE
    ):
        validate_serial(sn)
        self.sn, self.fd, self.timeout = sn, fd, timeout
        self.scan, self.runner, self.control = scan, runner, control
        self.journal = state / (sn + ".update.json")

    def mark(self, stage):
        self.record["stage"] = stage
        save(self.journal, self.record)

    def check_tool(self):
        tool = self.runner(["picotool", "version"], self.fd, self.timeout)
        check("picotool v2.1.1 " in tool, "Use pinned picotool 2.1.1")

    def start(self, d, manual=False, plan=None):
        # Refuse before leaving a functioning control interface.
        self.check_tool()
        check(
            d.serial == self.sn
            and choose(self.scan(), self.sn, "stock" if manual else "hub") == d,
            "Assigned probe changed",
        )
        self.record = dict(
            path=d.path,
            bus=d.bus,
            old=d.addr,
            serial=self.sn,
            build=plan[0] if plan else "",
            sha256=plan[2] if plan else "",
        )
        if manual:
            self.mark("manual")
            return
        with self.control(d, self.timeout) as ctl:
            status = fields(ctl.ask("STATUS"))
            check(
                all(
                    status.get(k) == "0"
                    for k in ("active", "slot", "queued", "pending")
                ),
                "Probe must be idle and deselected",
                3,
            )
            self.mark("requested")
            ack = fields(ctl.ask("BOOTSEL"))
            check(ack.get("serial") == self.sn, "BOOTSEL was not acknowledged")
            self.mark("acknowledged")

    def wait(self, predicate, description):
        deadline = time.monotonic() + self.timeout
        while True:
            result = predicate(self.scan())
            if result:
                return result
            if time.monotonic() >= deadline:
                raise Error("Timeout waiting for " + description, 4)
            time.sleep(0.075)

    def at_port(self, devices):
        r = self.record
        matches = [d for d in devices if d.path == r["path"]]
        check(len(matches) <= 1, "Ambiguous assigned port")
        if not matches:
            return None
        d = matches[0]
        check(
            d.bus == r["bus"]
            and sum((x.bus, x.addr) == (d.bus, d.addr) for x in devices) == 1,
            "Ambiguous USB route",
        )
        if d.kind == "rom":
            check(
                not any(x.kind != "rom" and x.serial == self.sn for x in devices),
                "Probe still visible elsewhere",
            )
            return d
        check(
            d.serial == self.sn and d.kind in ("stock", "hub"), "Port changed identity"
        )
        return None

    def returning(self, devices):
        self.at_port(devices)
        for d in devices:
            if d.path == self.record["path"] and d.kind == "hub" and len(d.ports) == 4:
                return choose(devices, self.sn)
        return None

    def returning_stock(self, devices):
        self.at_port(devices)
        if any(d.path == self.record["path"] and d.kind == "stock" for d in devices):
            d = choose(devices, self.sn, "stock")
            check(
                attr(SYS / d.path, "bcdDevice") == "0231",
                "Unexpected debugprobe revision",
            )
            return d
        return None

    def restore_stock(self):
        blob = BASELINE.read_bytes()
        validate_blocks(blob)
        return self.finish(
            ("debugprobe-v2.3.1", blob, hashlib.sha256(blob).hexdigest()),
            recover=True,
            stock=True,
        )

    def finish(self, plan, recover=False, stock=False):
        tag, blob, digest = plan
        if stock:
            check(digest == STOCK_SHA256, "The retained stock image changed")
        self.record = json.loads(self.journal.read_text())
        r = self.record
        check(r["serial"] == self.sn, "Journal identity mismatch")
        if recover:
            check(
                r["stage"]
                in (
                    "writing",
                    "written",
                    "acknowledged",
                    "manual",
                    "requested",
                    "identified",
                    "verified",
                ),
                "Missing recovery record",
            )
        else:
            check(r["stage"] in ("acknowledged", "manual"), "Missing BOOTSEL handoff")
            check(
                not r["sha256"] or r["sha256"] == digest, "Image changed after BOOTSEL"
            )
        boot = self.wait(self.at_port, "assigned ROM device")
        if not recover:
            check(boot.addr != r["old"], "No re-enumeration observed")
        # --ser is verified in picoboot_open_device on the SAME handle used
        # for load. Never replace these filters with a separate info-only check.
        selector = ["--bus", boot.bus, "--address", boot.addr, "--ser", self.sn]

        def pinned(*cmd):
            check(self.at_port(self.scan()) == boot, "ROM changed before transfer")
            return self.runner(["picotool", *cmd, *selector], self.fd, self.timeout)

        self.check_tool()
        info = pinned("info", "-d")
        check("RP2040" in info, "Wrong ROM family")
        if recover and "flash id" not in info.lower():
            # picotool 2.1.1 omits the displayed ID when guess_flash_size()
            # sees two identical initial pages (including after sector erase).
            # Both reads and the subsequent load still require the same UID
            # on their own handles through --ser. Check that specific case.
            with tempfile.TemporaryDirectory() as tmp:
                pages = Path(tmp) / "pages.bin"
                pinned("save", "-r", "0x10000000", "0x10000200", str(pages))
                data = pages.read_bytes()
                check(
                    len(data) == 512 and data[:256] == data[256:],
                    "Missing flash identity",
                )
        else:
            check(
                re.search(r"flash id:\s+0x" + self.sn + r"\b", info, re.I),
                "Wrong ROM flash identity",
            )
        r.update(build=tag, sha256=digest, rom=boot.addr)
        self.mark("identified")
        with tempfile.TemporaryDirectory() as tmp:
            copy = Path(tmp) / "checked.uf2"
            copy.write_bytes(blob)
            self.mark("writing")
            pinned("load", "-v", "-x", str(copy))
            self.mark("written")
        returned = self.wait(
            self.returning_stock if stock else self.returning, "probe on original port"
        )
        if not stock:
            with self.control(returned, self.timeout) as ctl:
                v = fields(ctl.ask("VERSION"))
                check(
                    v.get("build") == tag and v.get("version") == tag.split("-")[0],
                    "Unexpected returning probe build",
                )
                ctl.ask("SELFTEST")
        self.mark("verified")
        return f"verified {self.sn} {tag} on {returned.path}"
