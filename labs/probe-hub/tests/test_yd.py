import csv
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch
from xml.etree import ElementTree

from link import Error, USB
import target
import update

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

class TestBench(unittest.TestCase):
    def test_drawing_matches_wire_list(self):
        drawing = ElementTree.parse("docs/bench-physical.svg")
        leads = {}
        for g in drawing.iter("{http://www.w3.org/2000/svg}g"):
            if not g.get("id", "").startswith("lead-"):
                continue
            number = int(g.get("data-step"))
            self.assertNotIn(number, leads)
            leads[number] = g.findtext("{http://www.w3.org/2000/svg}title")
        with open("docs/bench-wires.csv", newline="", encoding="utf-8") as f:
            for row in csv.DictReader(f):
                self.assertNotIn(None, row, "Unquoted comma in wire checklist")
                number = int(row["Step"])
                if row["To"].startswith("Leave open") or number in (28, 32):
                    # The internal pull-up trial omits the two external resistors.
                    self.assertNotIn(number, leads)
                    continue
                title = " ".join(leads.pop(number).split())
                self.assertEqual(title, f"{number:03} · {row['From']} → {row['To']}")
        self.assertFalse(leads)

    def test_pio_usb_breakout(self):
        # Pad order on the lower connector. Both G leads land on pad 4.
        expected = {
            58: ("Center +5 V", "Black host V", "Red", "#cb283d"),
            56: ("A GP17 (p22)", "Black host D−", "Orange", "#e37512"),
            55: ("A GP16 (p21)", "Black host D+", "Yellow", "#ffd522"),
            57: ("A GND (p23)", "Black host G", "Black", "#161b22"),
            118: ("Black host G", "Center GND", "Black", "#161b22"),
        }
        with open("docs/bench-wires.csv", newline="", encoding="utf-8") as f:
            rows = {int(r["Step"]): r for r in csv.DictReader(f)}
        drawing = ElementTree.parse("docs/bench-physical.svg")
        for step, (source, dest, color, stroke) in expected.items():
            with self.subTest(step=step):
                row = rows[step]
                self.assertEqual((row["From"], row["To"]), (source, dest))
                self.assertTrue(row["Part or instruction"].startswith(color + "."))
                lead = drawing.find(f'.//*[@id="lead-{step}"]')
                self.assertEqual(lead[-1].get("stroke"), stroke)
                self.assertIsNone(lead[-1].get("stroke-dasharray"))
        for step, pad in [(116, "D−"), (117, "D+")]:
            self.assertEqual(rows[step]["From"], "Upper USB " + pad)
            self.assertEqual(rows[step]["To"], "Leave open")

    def test_artifacts(self):
        for profile in ("bench", "sides"):
            path = f"artifacts/zero/probe-hub-zero-{profile}.uf2"
            tag, _, _ = update.image(path)
            self.assertIn(f"-{profile}-", tag)
            with self.assertRaises(Error):
                target.target_image(path)
        elf = target.target_image("artifacts/probe-hub-yd.elf")
        self.assertEqual(elf, target.target_image("artifacts/probe-hub-yd.uf2"))
        self.assertIn(b"YD role=", elf)

    def test_common_signals_and_straps(self):
        with open("docs/bench-wires.csv", newline="", encoding="utf-8") as f:
            pairs = [(r["From"], r["To"]) for r in csv.DictReader(f)]
        self.assertEqual(len(set(pairs)), len(pairs))
        bus = [(2, 4), (3, 5), (8, 11), (None, 13), (9, 12), (4, 6), (5, 7), (6, 9)]
        self.assertIn(("Probe GP7", "C debug IO"), pairs)
        for board, column, code in zip("ABC", "ace", (0, 2, 1)):
            self.assertEqual([b for a, b in pairs if a == f"{board} GP7 (p10)"], ["Leave open"])
            self.assertFalse(any(b.startswith(f"R-{column}41 /") for _, b in pairs))
            for row, (gp, pin) in enumerate(bus, 33):
                label = "GND" if gp is None else f"GP{gp}"
                ends = [a for a, b in pairs if b.startswith(f"R-{column}{row} /")]
                self.assertEqual(ends, [f"{board} {label} (p{pin})"])
            for bit in (0, 1):
                pin = f"{board} GP{26 + bit} (p{31 + bit})"
                dest = "Leave open" if code & (1 << bit) else f"{board} GND (p28) tap"
                self.assertEqual([b for a, b in pairs if a == pin], [dest])
                self.assertFalse(any(b == pin for a, b in pairs))
