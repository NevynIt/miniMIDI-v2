"""Offline guards for the application transport. All hardware access is mocked."""

from contextlib import nullcontext
from unittest import TestCase
from unittest.mock import patch, Mock, call
import bench
from link import Error


class Application(TestCase):
    def test_allowed(self):
        for op in (
            "check",
            "identify1",
            "echo3",
            "ledR21",
            "frame",
            "grid",
            "clear",
            "tagB42",
            "padB39",
            "padOff",
            "devices",
        ):
            self.assertEqual(bench.validate(op), op)
        self.assertEqual(bench.slots("check"), [1, 2, 3])
        self.assertEqual(bench.slots("tagA"), [2])
        self.assertEqual(bench.slots("padG07"), [3])

    def test_reject_before_probe_access(self):
        with patch.object(bench, "lock") as lock:
            for op in (
                "",
                "echo4",
                "tag1\n",
                "tag1\nreboot",
                "tag12345",
                "padG40",
                "padR-1",
                "padB٢١",
                "padOff\r",
                "ledG22",
                "usb",
                "iso 3 1000",
                "mic",
                "reboot",
                "bootsel",
                "RESET 1",
                "devices?",
                "padR30 ",
                "check\0",
                None,
            ):
                with self.subTest(op=op), self.assertRaises(Error):
                    bench.perform(op)
            lock.assert_not_called()

    def sample(self, slot, op, answers):
        self.port = Mock()
        self.port.read_until.side_effect = answers
        c = Mock()
        c.ask.return_value = "OK DIAG rx=42 tx=2 errors=0 overflow=0"
        with patch.object(bench, "bridge", return_value=nullcontext(self.port)):
            return bench.sample(Mock(serial="MOCK"), c, slot, op)

    def test_refuse_before_output(self):
        b = b"YD role=B id=2 uid=50447350C057631C\n"
        c = b"YD role=C id=1 uid=5044187858B16B0C\n"
        apc = f"APC {bench.WORKBENCH}\n".encode()
        for slot, op, answers in (
            (2, "tagA", [c]),
            (2, "tagA", [b.replace(b"631C", b"631D")]),
            (2, "ledG00", [b, b"PANEL wrong\n"]),
            (3, "padG07", [c, b"APC wrong\n"]),
            (3, "padG07", [c, apc, b"PORTS 2 1 1 0\n"]),
            (3, "padG07", [c, apc, b"PORTS 2 1 1 1\nstale"]),
            (2, "padG07", [b]),
        ):
            with self.subTest(op=op, answers=answers), self.assertRaises(Error):
                self.sample(slot, op, answers)
            self.assertNotIn(call((op + "\n").encode()), self.port.write.call_args_list)

    def test_pad_ack(self):
        replies = [
            b"YD role=C id=1 uid=5044187858B16B0C\n",
            f"APC {bench.WORKBENCH}\n".encode(),
            b"PORTS 2 1 1 1\n",
        ]
        row = self.sample(3, "padG07", replies + [b"OK padG07\n"])
        self.assertEqual(row["devices"], dict(hubs=2, apc=1, studio=1, audio=1))
        self.assertEqual(row["output"], "padG07")
        self.assertEqual(
            self.port.write.call_args_list,
            [call(b"?"), call(b"apc\n"), call(b"devices\n"), call(b"padG07\n")],
        )
        with self.assertRaises(Error):
            self.sample(3, "padG07", replies + [b"OK padG06\n"])

    def test_no_enabled_bridge_takeover(self):
        c = Mock()
        c.ask.side_effect = [
            "OK PINS swclk=3 swdio=2 tx=0 rx=1 run_enabled=0",
            "OK DIAG enabled=1",
        ]
        with self.assertRaisesRegex(Error, "in use"), bench.bridge(None, c, 2):
            self.fail("unexpected UART access")
