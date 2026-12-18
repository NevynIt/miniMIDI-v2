from pathlib import Path
import os
import subprocess
import sys
import time
import tempfile
import unittest
from unittest.mock import patch

from link import Error, choose, discover, lock, USB
from target import Route, record_id, target_image

ID = "0102030405060708"


class Safety(unittest.TestCase):
    def test_dead_supervisor(self):
        # Launch a genuine subprocess through the same runner as OpenOCD and
        # picotool. Kill its supervisor during a delayed simulated board write.
        with tempfile.TemporaryDirectory() as tmp:
            ready = Path(tmp) / "ready"
            touched = Path(tmp) / "write"
            child = f"from pathlib import Path;import time;Path('{ready}').touch();time.sleep(.4);Path('{touched}').touch()"
            program = f"from link import lock,run\nimport sys\nwith lock('{ID}') as fd:run([sys.executable,'-c',{child!r}],fd,5)"
            with subprocess.Popen(
                [sys.executable, "-c", program], env=dict(os.environ, TMPDIR=tmp)
            ) as p:
                for _ in range(100):
                    if ready.exists():
                        break
                    time.sleep(0.015)
                self.assertTrue(ready.exists())
                with self.assertRaises(Error), lock(ID):
                    self.fail("overlapping owner")
                p.kill()
                p.wait(2)
            time.sleep(0.5)
            with lock(ID):
                self.assertFalse(touched.exists(), "child survived supervisor death")

    def test_new_generation(self):
        d = USB("3-2", "3", "9", ID, "hub", ("c", "a", "b", "d"))
        r = Route(d, 1, 1, 1)
        r.epoch = "5"
        with patch("target.discover", return_value=[d]), patch(
            "target.Control"
        ) as c, patch("target.ocd") as ocd:
            for slot, epoch in [(2, 5), (1, 6)]:
                c.return_value.__enter__.return_value.ask.return_value = (
                    f"OK STATUS slot={slot} epoch={epoch} active=0 pending=0 queued=0"
                )
                with self.assertRaises(Error):
                    r.call("halt")
                ocd.assert_not_called()

    def test_mismatch_and_duplicate_target(self):
        with tempfile.TemporaryDirectory() as tmp:
            f = Path(tmp) / "slots.json"
            record_id(f, 1, ID)
            record_id(f, 1, ID)
            with self.assertRaises(Error):
                record_id(f, 2, ID)
            with self.assertRaises(Error):
                record_id(f, 1, "1020304050607080")
            with self.assertRaises(Error):
                record_id(f, 2, "EEEEEEEEEEEEEEEE")

    def test_wrong_role(self):
        with self.assertRaises(Error):
            target_image("artifacts/zero/probe-hub-zero-rescue.uf2")

    def test_fixture_images(self):
        elf = Path("build/probe-hub-target/hub_program.elf")
        if not elf.exists():
            self.skipTest("Build the fixture ELF to compare against the release UF2")
        self.assertEqual(
            target_image(elf), target_image("artifacts/probe-hub-target.uf2")
        )

    def test_discovery(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            p = root / "4-8.3"
            p.mkdir()
            for k, v in dict(
                idVendor="2e8a",
                idProduct="000c",
                product="Pico Debug Hub (CMSIS-DAP)",
                serial=ID,
                busnum="4",
                devnum="8",
            ).items():
                (p / k).write_text(v)
            labels = [
                "Probe Control",
                "Target 1 UART",
                "Target 2 UART",
                "Target 3 UART",
            ]
            tty = [12, 0, 9, 7]
            for i, label in enumerate(labels):
                iface = root / (p.name + f":1.{2*i+1}")
                (iface / "tty" / f"ttyACM{tty[i]}").mkdir(parents=True)
                (iface / "interface").write_text(label)
                (iface / "bInterfaceClass").write_text("02")
            with patch.object(Path, "is_char_device", return_value=True):
                d = choose(discover(root))
                self.assertEqual(
                    [Path(x).name for x in d.ports], [f"ttyACM{i}" for i in tty]
                )
                (iface / "interface").write_text("Target 1 UART")
                with self.assertRaises(Error):
                    choose(discover(root))
