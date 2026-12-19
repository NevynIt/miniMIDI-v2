"""Test the live service on an ephemeral loopback port with a fake operator."""

import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch, AsyncMock
from aiohttp import WSServerHandshakeError, WSMsgType
from aiohttp.test_utils import AioHTTPTestCase

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import remote

ORIGIN = "https://ai.dweomyr.it"


class KeyStorage(unittest.TestCase):
    def test_operator_key_stays_private_and_ignored(self):
        # Use the shipped ignore rules in an isolated checkout. No real key
        # is opened or passed to a subprocess by this test.
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            path = root / remote.KEY.relative_to(remote.LAB)
            (root / ".gitignore").write_bytes((remote.LAB / ".gitignore").read_bytes())
            subprocess.run(["git", "init", "-q"], cwd=root, check=True)
            with patch.object(remote, "KEY", path):
                remote.pairing_key()
            self.assertEqual(path.stat().st_mode & 0o077, 0)
            self.assertEqual(path.parent.stat().st_mode & 0o077, 0)
            subprocess.run(
                ["git", "check-ignore", "-q", "--", str(path)], cwd=root, check=True
            )


class Web(AioHTTPTestCase):
    async def get_application(self):
        self.station = remote.Station("temporary-test")
        return remote.make_app(self.station)

    async def test_passive_and_paired(self):
        with patch.object(remote, "discover", return_value=[]), patch.object(
            remote, "experiment", new_callable=AsyncMock
        ) as worker:
            for path in ("/", "/bench.js", "/observations.json"):
                async with self.client.get(path) as r:
                    self.assertEqual(r.status, 200)
                    await r.read()
            for path in (
                "/.private/operator.key",
                "/host/bench.py",
                "/latest.jpg",
                "/experiments?op=check",
                "/unknown",
            ):
                self.assertGreaterEqual((await self.client.get(path)).status, 400)
            self.assertGreaterEqual(
                (await self.client.post("/experiments", data="check")).status, 400
            )
            for origin in (None, "https://example.org"):
                with self.assertRaises(WSServerHandshakeError):
                    await self.client.ws_connect("/experiments", origin=origin)
            async with self.client.ws_connect("/experiments", origin=ORIGIN) as ws:
                await ws.send_str("wrong")
                self.assertEqual((await ws.receive()).type, WSMsgType.CLOSE)
            async with self.client.ws_connect("/experiments", origin=ORIGIN) as ws:
                await ws.send_str("temporary-test")
                self.assertTrue((await ws.receive_json())["paired"])
                for op in (
                    "reboot",
                    "bootsel",
                    "RESET 1",
                    "padB40",
                    "mic",
                    "iso 3 1000",
                ):
                    await ws.send_str(op)
                    self.assertIn("error", await ws.receive_json())
                worker.assert_not_awaited()
                worker.return_value = {
                    "rows": [{"slot": 2, "at": 1, "output": "tagHI"}]
                }
                await ws.send_str("tagHI")
                self.assertEqual(
                    (await ws.receive_json())["rows"][0]["output"], "tagHI"
                )
                worker.assert_awaited_once_with("tagHI")
                self.assertNotIn(
                    "tagHI", await (await self.client.get("/observations.json")).text()
                )
                await ws.send_str("check")
                self.assertIn("error", await ws.receive_json())
                worker.assert_awaited_once()


if __name__ == "__main__":
    unittest.main()
