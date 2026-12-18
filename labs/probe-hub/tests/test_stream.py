"""Run the real host framing and sequence checks against a POSIX pseudo-terminal."""

from concurrent.futures import ThreadPoolExecutor
import os
import pty
from queue import Queue
from select import select
import struct
import unittest
from unittest.mock import patch
from link import USB
from streams import frame, stream


class Traffic(unittest.TestCase):
    def exercise(self, corrupt, uid="0102030405060708"):
        m, s = pty.openpty()
        self.addCleanup(os.close, m)
        self.addCleanup(os.close, s)
        d = USB(
            "virtual",
            "0",
            "0",
            "1111222233334444",
            "hub",
            ("ctl", os.ttyname(s), "b", "c"),
        )
        q = Queue()
        pending = bytearray()
        with patch("streams.discover", return_value=[d]), ThreadPoolExecutor(1) as pool:
            worker = pool.submit(stream, d, 1, uid, 0.2, False, q)
            while not worker.done():
                if not select([m], [], [], 0.05)[0]:
                    continue
                pending.extend(os.read(m, 1024))
                while len(pending) >= 32:
                    seq = struct.unpack_from("<I", pending, 2)[0]
                    self.assertEqual(pending[:32], frame(1, seq))
                    del pending[:32]
                    response = bytearray(frame(1, seq, uid))
                    if corrupt and seq == 3:
                        response[16] ^= 1
                    os.write(m, response)
        return q.get_nowait()

    def test_roundtrip(self):
        r = self.exercise(False)
        self.assertNotIn("error", r)
        self.assertEqual(r["sent_bytes"], r["verified_bytes"])
        self.assertGreater(r["sent_bytes"], 64)
        self.assertEqual(r["corrupt_bytes"], 0)

    def test_internal_echo(self):
        r = self.exercise(False, None)
        self.assertEqual(r["sent_bytes"], 68 * 32)
        self.assertEqual(r["sent_bytes"], r["verified_bytes"])
        self.assertEqual(r["corrupt_bytes"], 0)

    def test_corruption(self):
        r = self.exercise(True)
        self.assertEqual(r["missing"], 1)
        self.assertEqual(r["gaps"], 1)
        self.assertEqual(r["corrupt_bytes"], 32)
