#!/usr/bin/env python3
"""Offline tests, no bench paths, USB, kernel netlink, or serial devices opened."""
import importlib.util
import os
from pathlib import Path
import socket
import select
import tempfile
import threading
import time
import unittest
from unittest import mock

s = importlib.util.spec_from_file_location("capture", Path(__file__).with_name("t007-acquire.py"))
a = importlib.util.module_from_spec(s)
s.loader.exec_module(a)


def plan():
    profile = dict(path="3-1", vid="cafe", pid="4010", product="OFFLINE ONLY",
                   serial="5044187858B16B0C", bcdDevice="0102", config=1)
    return dict(candidate=dict(build="offline-only", uf2Sha256="a" * 64), profile=profile,
                generation=dict(profile, bus=3, address=59),
                refs={k: "offline only" for k in a.REFS}, quietUs=3000,
                timeoutUs=1_000_000, maxGapUs=1_100_000)


def descriptor():
    payload = bytes.fromhex("090400000102020000 07058103080010"
                            "09040100020a000000 07050202400000 07058202400000"
                            "090402000001010000 090403000201030000"
                            "090503024000000000 090583024000000000")
    return bytes.fromhex("12010002ef020140feca1040020101020301") + bytes(
        [9, 2, 9 + len(payload), 0, 4, 1, 0, 128, 50]) + payload


class Quiet:
    sock = None
    def __init__(self):
        self.events = []
    def drain(self):
        pass


class FakeNetlink:
    def __init__(self, packets):
        self.pending, self.closed = iter(packets), False
    def recvmsg(self, size):
        try:
            return next(self.pending)
        except StopIteration:
            raise BlockingIOError
    def close(self):
        self.closed = True


def datagram(action, port, seq, typ="usb_device", addr="059"):
    return (f"{action}@/devices/usb3/{port}\0ACTION={action}\0DEVPATH=/devices/usb3/{port}\0"
            f"SUBSYSTEM=usb\0DEVTYPE={typ}\0SEQNUM={seq}\0PRODUCT=cafe/4010/102\0"
            f"BUSNUM=003\0DEVNUM={addr}\0").encode()


def simulate_monitor(packets):
    m = a.Monitor.__new__(a.Monitor)
    m.sock = FakeNetlink(packets)
    m.start, m.end, m.events, m.errors, m.seen, m.seq = a.us(), None, [], [], 0, None
    m.drain()
    m.end_capture()
    return m.report()


class Offline(unittest.TestCase):
    def make_io(self):
        midi, midi_peer = socket.socketpair()
        cdc, cdc_peer = socket.socketpair()
        for s in (midi, midi_peer, cdc, cdc_peer):
            self.addCleanup(s.close)
        midi.setblocking(False)
        cdc.setblocking(False)
        raw, rows, residual, m = [], [], [], Quiet()
        return a.Transport(midi.fileno(), cdc.fileno(), m, raw, rows, residual), midi_peer, cdc_peer

    def test_fragmented_golden_dialogue(self):
        t, midi, cdc = self.make_io()
        p = a.new_plan(plan())
        xs = [("903c51", "904851"), ("803c29", "804829"), ("924037", "924c37"), ("824013", "824c13")]
        device_errors = []
        def read_exact(s, n):
            b = bytearray()
            while len(b) < n:
                if not select.select([s], [], [], 1)[0]:
                    raise TimeoutError("simulator read")
                chunk = os.read(s.fileno(), n - len(b))
                if not chunk:
                    raise EOFError("simulator read")
                b.extend(chunk)
            return bytes(b)
        def device():
            try:
                for n in range(5):
                    if n:
                        tx, rx = xs[n - 1]
                        self.assertEqual(read_exact(midi, 3).hex(), tx)
                        os.write(midi.fileno(), bytes.fromhex(rx[:2]))
                        time.sleep(.003)
                        os.write(midi.fileno(), bytes.fromhex(rx[2:]))
                    query = read_exact(cdc, 11)
                    self.assertRegex(query, rb"^Q [A-F0-9]{8}\n$")
                    line = (f"S {query[2:10].decode()} A1B2C3D4 00000001 00000001 1 "
                            f"{n:08X} {n:08X} 00000000\n").encode()
                    os.write(cdc.fileno(), line[:13])
                    time.sleep(.003)
                    os.write(cdc.fileno(), line[13:])
            except Exception as e:
                device_errors.append(str(e))
        thr = threading.Thread(target=device, daemon=True)
        thr.start()
        t.wait(None, a.us() + 5000)
        gen = a.exchange(t, p, 0, None)
        for n, (out, want) in enumerate(a.STEPS, 1):
            t.send("midi-tx", bytes.fromhex(out))
            self.assertEqual(t.wait("midi-rx", a.us() + 1_000_000).hex(), want)
            self.assertEqual(a.exchange(t, p, n, gen), gen)
        t.wait(None, a.us() + 5000)
        thr.join(2)
        self.assertFalse(thr.is_alive())
        self.assertEqual(device_errors, [])
        self.assertEqual(len(t.rows), 18)
        self.assertEqual(len(t.links), 18)
        for link, row in zip(t.links, t.rows):
            raw_hex = ""
            for part in link["segments"]:
                raw = t.raw[part["ioIndex"]]
                self.assertEqual(raw["role"], row["kind"])
                raw_hex += raw.get("actualHex", raw["hex"])[:part["bytes"] * 2]
            self.assertEqual(raw_hex, row["hex"])
        self.assertEqual(t.residual, [])
        self.assertGreater(len(t.raw), len(t.rows))
        self.assertEqual(len(set(p["nonces"])), 5)

    def test_wrong_nonce_or_generation_preserved(self):
        for nonce, generation in (("WRONG", "00000001"), ("12345678", "00000002")):
            t, _, cdc = self.make_io()
            p = a.new_plan(plan())
            p["nonces"][1] = "12345678"
            if nonce == "WRONG":
                nonce = "87654321"
            reply = (f"S {nonce} {generation} 00000001 00000001 1 "
                     "00000001 00000001 00000000\n").encode()
            os.write(cdc.fileno(), reply)
            with self.assertRaisesRegex(ValueError, "unexpected nonce, generation or status"):
                a.exchange(t, p, 1, 1)
            self.assertEqual(t.rows[-1]["hex"], reply.hex())

    def test_quiet_poll_early_end_recorded(self):
        t, midi, _ = self.make_io()
        windows = {"initial": {"state": "not_started"}, "final": {"state": "not_started"}}
        os.write(midi.fileno(), b"\xfe")
        start = a.us()
        with self.assertRaisesRegex(ValueError, "unexpected midi-rx"):
            a.quiet_poll(t, "initial", start, 1_000_000, windows)
        row = windows["initial"]
        self.assertEqual(row["startUs"], start)
        self.assertEqual(row["requiredUs"], 1_000_000)
        self.assertTrue(start <= row["endUs"] < start + row["requiredUs"])
        self.assertEqual(row["state"], "incomplete")
        self.assertIn("unexpected midi-rx", row["error"])
        self.assertEqual(windows["final"]["state"], "not_started")

    def test_partial_timeout_preserved(self):
        t, midi, _ = self.make_io()
        os.write(midi.fileno(), b"\x90\x48")
        with self.assertRaises(TimeoutError):
            t.wait("midi-rx", a.us() + 25000)
        self.assertEqual(t.raw[-1]["partialHex"], "9048")
        self.assertEqual(t.residual[-1]["hex"], "9048")

    def test_unexpected_and_trailing(self):
        t, midi, cdc = self.make_io()
        os.write(midi.fileno(), b"\xfe")
        with self.assertRaisesRegex(ValueError, "unexpected midi-rx"):
            t.wait("cdc-rx", a.us() + 50000)
        self.assertEqual(t.residual[0]["hex"], "fe")
        os.write(cdc.fileno(), b"abc\nextra")
        with self.assertRaisesRegex(ValueError, "trailing"):
            t.wait("cdc-rx", a.us() + 50000)
        self.assertEqual(t.residual[-1]["hex"], b"extra".hex())
        self.assertEqual(t.links[-1]["segments"], [{"ioIndex": 1, "bytes": 4}])

    def test_short_write_no_retry(self):
        t, _, _ = self.make_io()
        with mock.patch.object(a.os, "write", return_value=2) as w:
            with self.assertRaisesRegex(ValueError, "short"):
                t.send("midi-tx", bytes.fromhex("903c51"))
            w.assert_called_once()
        self.assertEqual(t.raw[0]["actualHex"], "903c")

    def test_monitor_target_path_seq_gap_and_truncation(self):
        pack = lambda *args: (datagram(*args), [], 0, (0, 1))
        m = simulate_monitor([pack("remove", "3-1", 1), pack("change", "3-2", 2),
                              pack("bind", "3-1/3-1:1.0", 3, "usb_interface"),
                              pack("add", "3-10", 4), pack("add", "3-1", 5)])
        self.assertEqual([x["props"]["ACTION"] for x in m["events"]], ["remove", "bind", "add"])
        self.assertEqual(m["errors"], [])
        control = dict(m, kind="watch")
        expected = plan()["generation"]
        self.assertIsNone(a.control_check(control, expected, a.us()))
        self.assertIn("not the selected", a.control_check(control, dict(expected, address=60), a.us()))
        self.assertIn("not from", a.control_check(control, expected, a.us() + 901_000_000))
        self.assertIn("did not capture", a.control_check(dict(control, events=m["events"][1:]), expected, a.us()))
        m = simulate_monitor([pack("remove", "3-1", 1), pack("add", "3-1", 3),
                              (b"partial", [], socket.MSG_TRUNC, (0, 1))])
        self.assertIn("discontinuity", m["errors"][0]["reason"])
        self.assertIn("TRUNC", m["errors"][1]["reason"])
        self.assertEqual(m["events"][-1]["rawHex"], b"partial".hex())

    def test_monitor_event_prevents_further_send(self):
        t, midi, _ = self.make_io()
        t.monitor.events.append({"hidden": False})
        with self.assertRaisesRegex(ValueError, "lifecycle"):
            t.send("midi-tx", b"xx")
        self.assertEqual(t.raw, [])

    def test_incumbent_guard(self):
        d = plan()
        for key in ("profile", "generation"):
            d[key]["product"] = "miniMIDI two-run diagnostic d1-yd4m-t074-v1"
        with self.assertRaisesRegex(ValueError, "incumbent"):
            a.new_plan(d)

    def test_identity_binding_with_synthetic_sysfs(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            s, dev = root / "sys", root / "dev"
            parent = s / "usb3" / "3-1"
            parent.mkdir(parents=True)
            data = dict(idVendor="cafe", idProduct="4010", serial="5044187858B16B0C",
                        product="OFFLINE ONLY", bConfigurationValue="1", busnum="3", devnum="59")
            for k, v in data.items():
                (parent / k).write_text(v + "\n")
            (parent / "descriptors").write_bytes(descriptor())
            null = Path("/dev/null")
            devnum = null.stat().st_rdev
            loc = (s / "bus/usb/devices"); loc.mkdir(parents=True)
            (loc / "3-1").symlink_to(parent)
            for iface_no, cls, sub, drv in [(0, "02", "02", "cdc_acm"), (2, "01", "01", "snd-usb-audio"),
                                            (3, "01", "03", "snd-usb-audio")]:
                iface = parent / f"3-1:1.{iface_no}"
                iface.mkdir()
                driver = s / "bus/usb/drivers" / drv
                driver.mkdir(parents=True, exist_ok=True)
                (iface / "driver").symlink_to(driver)
                (iface / "bInterfaceClass").write_text(cls)
                (iface / "bInterfaceSubClass").write_text(sub)
                (iface / "bAlternateSetting").write_text(" 0\n")
            for cls, drv, node, n in [("tty", "bench-serial", "ttyACM9", 0), ("sound", "snd", "midiC9D0", 2)]:
                leaf = parent / f"3-1:1.{n}" / "example" / node
                leaf.mkdir(parents=True)
                (leaf / "dev").write_text(f"{os.major(devnum)}:{os.minor(devnum)}")
                anchor = s / "class" / cls
                anchor.mkdir(parents=True)
                (anchor / node).symlink_to(leaf)
                (dev / drv).mkdir(parents=True)
                (dev / drv / node).symlink_to(null)
            (dev / "bus/usb/003").mkdir(parents=True)
            (dev / "bus/usb/003/059").symlink_to(null)
            with mock.patch.multiple(a, SYS=s, DEV=dev):
                snap = a.snapshot(plan())
                self.assertEqual(snap["midiStreaming"], [3,0])
                self.assertEqual(snap["streams"]["midi-rx"]["parent"], snap["streams"]["cdc"]["parent"])
                wrong = plan()
                wrong["profile"]["bcdDevice"] = wrong["generation"]["bcdDevice"] = "0103"
                with self.assertRaisesRegex(ValueError, "unexpected bcdDevice"):
                    a.snapshot(wrong)
                wrong = plan()
                wrong["generation"]["address"] = 58
                with self.assertRaisesRegex(ValueError, "unexpected USB generation"):
                    a.snapshot(wrong)
                # Re-parent just CDC, retaining a plausible tty node.
                link = s / "class/tty/ttyACM9"
                link.unlink()
                wrong_parent = s / "usb3/3-2/3-2:1.0/tty/ttyACM9"
                wrong_parent.mkdir(parents=True)
                link.symlink_to(wrong_parent)
                with self.assertRaisesRegex(ValueError, "cdc: expected exactly one native endpoint"):
                    a.snapshot(plan())


if __name__ == "__main__":
    unittest.main(verbosity=2)
