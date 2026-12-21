"""Offline regression for the actual linked application images, USB bootstrap and R73 framing."""

from upload import BASE, FEATURE, LIMIT, SECTOR, Error, application, frame, receipt
from pathlib import Path
import binascii
import contextlib
import io
import struct
import unittest
from unittest.mock import patch

import upload

root = Path(__file__).resolve().parents[2] / "build/r9/update"


class TestUpdate(unittest.TestCase):
    def test_preflight_never_opens_a_transport(self):
        with patch.object(upload, "bridge") as hub, patch.object(upload.serial, "Serial") as serial:
            with patch("sys.argv", ["upload", "check", str(root / "link_b.uf2")]):
                with contextlib.redirect_stdout(io.StringIO()) as out:
                    upload.main()
                self.assertIn("MM-RP2040-V1 base=0x10010000", out.getvalue())
            for args in (
                ["check", str(root / "bootstrap.uf2")],
                ["install", str(root / "link_a.uf2")],
            ):
                with patch("sys.argv", ["upload", *args]), self.assertRaises(Error):
                    upload.main()
            hub.assert_not_called()
            serial.assert_not_called()

    def test_bounds(self):
        blob = (root / "bootstrap.uf2").read_bytes()
        self.assertEqual(len(blob), 256 * 512)
        parts = []
        for i in range(256):
            block = blob[i * 512 : (i + 1) * 512]
            self.assertEqual(
                struct.unpack_from("<8I", block),
                (0x0A324655, 0x9E5D5157, 0x2000, 0x10000000 + i * 256, 256, i, 256, 0xE48BFF56),
            )
            self.assertEqual(struct.unpack_from("<I", block, 508)[0], 0x0AB16F30)
            parts.append(block[32:288])
        self.assertEqual(
            b"".join(parts), (root / "resident.bin").read_bytes().ljust(65536, b"\xff")
        )
        self.assertEqual(parts[-16:], [b"\xff" * 256] * 16)
        with self.assertRaises(Error):
            application(blob)
        for name in ("link_a", "link_b"):
            image = (root / (name + ".uf2")).read_bytes()
            data = application(image)
            self.assertTrue(data.startswith((root / (name + ".bin")).read_bytes()))
            self.assertLessEqual(len(data), LIMIT - BASE)
            for i in (0, 8, 12, 16, 20, 24, 28, 508, 512 + 32 + 3, 512 + 32 + 4):
                bad = bytearray(image)
                bad[i] ^= 0x80 if i != 512 + 32 + 4 else 1
                with self.assertRaises(Error):
                    application(bad)
            with self.assertRaises(Error):
                application(image[:-512])
            with self.assertRaises(Error):
                application(image.replace(FEATURE, b"~" * len(FEATURE)))

    def test_receipt(self):
        payload = frame(17, b"D", struct.pack(">H", 2) + bytes(SECTOR))
        self.assertEqual(payload[:4], b"Us\x10\x07")
        self.assertEqual(binascii.crc_hqx(payload[4:], 65535), 0)
        data = b"\x00\x11ACK".ljust(58, b"\x00")
        msg = data + struct.pack(">H", binascii.crc_hqx(data, 65535))
        self.assertEqual(receipt(msg, 17), "ACK")
        with self.assertRaises(Error):
            receipt(msg, 18)
        for i in range(60):
            bad = bytearray(msg)
            bad[i] ^= 1
            with self.assertRaises(Error):
                receipt(bad, 17)


if __name__ == "__main__":
    unittest.main()
