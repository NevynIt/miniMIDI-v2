from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch
from link import USB, Error, lock, choose
from update import BASELINE, Updater, image, validate

SN = "1111222233334444"
HUB = USB("3-2", "3", "4", SN, "hub", ("ctl", "a", "b", "c"))
ROM = USB("3-2", "3", "5", "ROM", "rom")
OTHER = ROM._replace(path="3-4", addr="8")
PLAN = image("artifacts/zero/probe-hub-zero-rescue.uf2")


class TestUpdate(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.devices = [HUB, OTHER]
        self.calls = []
        self.flash = []
        self.tag = PLAN[0]
        self.result = "ok"
        self.u = Updater(
            SN,
            4,
            0.01,
            lambda: self.devices,
            self.runner,
            lambda d, t: self,
            Path(self.tmp.name),
        )

    def __enter__(self):
        return self

    def __exit__(self, *args):
        pass

    def ask(self, line):
        if line == "STATUS":
            return "OK STATUS active=0 slot=0 queued=0 pending=0"
        if line == "BOOTSEL":
            self.devices = [ROM, OTHER]
            return "OK BOOTSEL serial=" + SN
        if line == "VERSION":
            return "OK VERSION version=0.1 build=" + self.tag
        if line == "SELFTEST":
            return "OK SELFTEST"
        raise AssertionError(line)

    def runner(self, args, fd, t):
        if args[1] == "version":
            if self.result == "unavailable":
                raise Error("Missing picotool")
            return "picotool v2.1.1 (Linux)"
        self.assertEqual(args[-6:], ["--bus", "3", "--address", "5", "--ser", SN])
        self.calls.append(args[1])
        if args[1] == "info":
            if self.result == "swap":
                self.devices = [OTHER]
            if self.result in ("erased", "unexplained"):
                return "type: RP2040"
            return "RP2040 Flash ID: 0x" + (SN if self.result != "wrong" else "0" * 16)
        if args[1] == "save":
            Path(args[5]).write_bytes(
                b"\xff" * 256 + (b"\xff" if self.result == "erased" else b"\x00") * 256
            )
            return "ok"
        self.assertEqual(
            Path(args[4]).read_bytes(),
            BASELINE.read_bytes() if self.result == "stock" else PLAN[1],
        )
        # Model picotool's same-handle check even if a different device has
        # taken the bus address after the final sysfs observation.
        actual = "0123456789ABCDEF" if self.result == "reuse" else SN
        if args[-1] != actual:
            raise Error("No matching device")
        self.flash.append(actual)
        if self.result == "interrupt":
            raise Error("host gone")
        self.devices = [HUB._replace(addr="6"), OTHER]
        if self.result == "stock":
            self.devices[0] = self.devices[0]._replace(kind="stock", ports=())
        return "ok"

    def test_baseline_restore(self):
        self.u.start(HUB)
        self.result = "stock"
        with patch("update.attr", return_value="0231"):
            self.assertIn("debugprobe-v2.3.1", self.u.restore_stock())
        self.assertEqual(self.flash, [SN])

    def test_preflight(self):
        self.result = "unavailable"
        with self.assertRaises(Error):
            self.u.start(HUB, plan=PLAN)
        self.assertEqual(self.devices, [HUB, OTHER])
        self.assertFalse(self.u.journal.exists())

    def test_normal(self):
        self.u.start(HUB, plan=PLAN)
        self.assertIn("verified", self.u.finish(PLAN))
        self.assertEqual(self.calls, ["info", "load"])

    def test_unrelated_only(self):
        self.u.start(HUB)
        self.devices = [OTHER]
        with self.assertRaises(Error):
            self.u.finish(PLAN)
        self.assertFalse(self.calls)

    def test_ambiguous(self):
        self.u.start(HUB)
        for devices in (
            [ROM, ROM],
            [ROM, OTHER._replace(addr="5")],
            [ROM, HUB._replace(path="3-6")],
            [ROM._replace(addr="4")],
            [ROM._replace(bus="4")],
        ):
            self.devices = devices
            with self.assertRaises(Error):
                self.u.finish(PLAN)
            self.assertFalse(self.calls)

    def test_changed_before_load(self):
        for fault in ("wrong", "swap"):
            self.setUp()
            self.u.start(HUB)
            self.result = fault
            with self.assertRaises(Error):
                self.u.finish(PLAN)
            self.assertEqual(self.calls, ["info"])

    def test_interrupted(self):
        self.u.start(HUB)
        self.result = "interrupt"
        with self.assertRaises(Error):
            self.u.finish(PLAN)
        self.assertEqual(self.calls, ["info", "load"])
        self.devices = [OTHER]
        with self.assertRaises(Error):
            self.u.finish(PLAN, True)
        self.assertEqual(len(self.calls), 2)
        self.result = "ok"
        self.devices = [ROM, OTHER]
        self.assertIn("verified", self.u.finish(PLAN, True))
        self.assertEqual(self.calls, ["info", "load", "info", "load"])
        self.assertEqual(self.flash, [SN, SN])

    def test_address_reused_inside_load(self):
        self.u.start(HUB)
        self.result = "reuse"
        with self.assertRaises(Error):
            self.u.finish(PLAN)
        self.assertEqual(self.calls, ["info", "load"])
        self.assertEqual(self.flash, [])

    def test_sector_zero_interrupted(self):
        self.u.start(HUB)
        self.result = "interrupt"
        with self.assertRaises(Error):
            self.u.finish(PLAN)
        self.result = "unexplained"
        with self.assertRaises(Error):
            self.u.finish(PLAN, True)
        self.assertEqual(self.flash, [SN])
        self.result = "erased"
        self.assertIn("verified", self.u.finish(PLAN, True))
        self.assertEqual(self.calls[-3:], ["info", "save", "load"])

    def test_lost_ack_and_stale_journal(self):
        self.u.start(HUB)
        self.u.mark("requested")
        with self.assertRaises(Error):
            self.u.finish(PLAN)
        self.assertFalse(self.calls)
        self.devices = [OTHER, ROM._replace(path="3-3")]
        with self.assertRaises(Error):
            self.u.finish(PLAN, True)
        self.assertFalse(self.calls)
        self.devices = [ROM, OTHER]
        self.assertIn("verified", self.u.finish(PLAN, True))
        with self.assertRaises(Error):
            self.u.finish(PLAN)
        self.assertEqual(self.flash, [SN])

    def test_bad_return(self):
        self.u.start(HUB)
        self.tag = "unexpected"
        with self.assertRaises(Error):
            self.u.finish(PLAN)
        self.assertEqual(self.u.record["stage"], "written")

    def test_owner(self):
        with lock(SN), self.assertRaises(Error), lock(SN):
            self.fail()
        with self.assertRaises(Error):
            choose([HUB, HUB])
        with self.assertRaises(Error):
            choose([HUB, HUB._replace(serial="F" * 15 + "1")])

    def test_bad_uf2(self):
        blob = PLAN[1]
        for offset in (0, 8, 12, 16, 20, 24, 28, 508, 512 + 12):
            malformed = bytearray(blob)
            malformed[offset] ^= 1
            with self.assertRaises(Error):
                validate(malformed)
        with self.assertRaises(Error):
            validate(blob[:-512])
        with self.assertRaises(Error):
            validate(Path("artifacts/baseline/debugprobe-v2.3.1-pico.uf2").read_bytes())
