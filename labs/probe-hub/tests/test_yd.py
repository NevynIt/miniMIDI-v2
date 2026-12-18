from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

from link import Error, USB
import target

PROBE = USB("3-2", "3", "4", "1111222233334444", "hub", ("ctl", "a", "b", "c"))
UID = "A123456789B22345"


class TestYD(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.state = Path(tmp.name)
        self.record = self.state / (PROBE.serial + ".slots.json")
        self.enterContext(patch("target.STATE", self.state))
        self.enterContext(patch("target.discover", return_value=[PROBE]))
        ctrl = self.enterContext(patch("target.Control"))
        self.ask = ctrl.return_value.__enter__.return_value.ask
        self.ask.return_value = "OK DIAG slot=1 enabled=1"
        self.serial = self.enterContext(patch("serial.Serial"))
        self.port = self.serial.return_value.__enter__.return_value

    def query(self, name, code, uid=UID):
        self.port.read_until.return_value = f"YD role={name} id={code} uid={uid}\n".encode()
        return target.read_role(PROBE, 1, 0.1)

    def test_jumper_codes_and_uid(self):
        for name, code in [("A", 0), ("B", 2), ("C", 1), ("-", 3)]:
            answer = self.query(name, code, UID.lower())
            self.assertEqual(answer, f"slot=1 role={name} id={code} uid={UID}")
        self.assertFalse(self.record.exists())
        self.serial.assert_called_with("a", 115200, timeout=0.1, write_timeout=0.1, exclusive=True)
        self.port.write.assert_called_with(b"?")
        self.ask.assert_called_with("DIAG 1")
        target.record_id(self.record, 1, UID)
        self.query("A", 0)
        with self.assertRaisesRegex(Error, "differs"):
            self.query("A", 0, "C123456789B22345")

    def test_disabled_uart(self):
        self.ask.return_value = "OK DIAG slot=1 enabled=0"
        with self.assertRaisesRegex(Error, "Confirm wiring"):
            self.query("A", 0)
        self.port.write.assert_not_called()

    def test_malformed_reply(self):
        for data in [("B", 1), ("?", 2), ("-", 3, "bad")]:
            with self.assertRaises(Error):
                self.query(*data)
