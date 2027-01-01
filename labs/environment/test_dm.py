"""Offline messaging tests. No real threads are contacted."""
import unittest
from unittest.mock import patch

import dm


@patch.dict(dm.os.environ, CODEX_THREAD_ID="sender")
class Messaging(unittest.TestCase):
    def setUp(self):
        self.target = dict(id="recipient", name="patchbay", cwd=str(dm.ROOT / "patchbay"),
                           status=dict(type="idle"), turns=[dict(id="t", status="inProgress")])
        self.calls = []
        self.seats = {"coordinator": {"sender": dm.ROOT / "probe-hub/labs"},
                      "patchbay": {"recipient": dm.ROOT / "patchbay"}}

    def call(self, method, **params):
        self.calls.append((method, params))
        if method == "thread/resume":
            self.target["status"]["type"] = "idle"
        return dict(thread=self.target, turn={"id": "new"}, turnId="t")

    def send(self, **kw):
        return dm.deliver(self.call, self.seats, "patchbay", "Question", **kw)

    def test_idle(self):
        self.assertIn("new", self.send())
        self.assertEqual(self.calls[-1][0], "turn/start")
        self.assertIn("minimidi-dm coordinator", self.calls[-1][1]["input"][0]["text"])

    def test_active(self):
        self.target["status"]["type"] = "active"
        self.send()
        method, params = self.calls[-1]
        self.assertEqual((method, params["expectedTurnId"]), ("turn/steer", "t"))

    def test_unloaded(self):
        self.target["status"]["type"] = "notLoaded"
        self.send(check=True)
        self.assertEqual(len(self.calls), 1)
        self.send()
        self.assertEqual([m for m, _ in self.calls[-2:]], ["thread/resume", "turn/start"])

    def test_stale(self):
        self.target["status"]["type"] = "active"
        self.target["turns"][0]["status"] = "completed"
        self.assertRaises(ValueError, self.send)
        self.assertTrue(all(m == "thread/read" for m, _ in self.calls))

    def test_duplicate(self):
        self.seats["patchbay"]["duplicate"] = dm.ROOT / "patchbay"
        self.assertRaises(ValueError, self.send)
        self.assertFalse(self.calls)

    def test_filter(self):
        other = dict(self.target, cwd="/other/patchbay")
        pages = iter([dict(data=[other], nextCursor="next"), dict(data=[self.target])])
        self.assertEqual(dm.directory(lambda *a, **k: next(pages)),
                         {"patchbay": self.seats["patchbay"]})


if __name__ == "__main__":
    unittest.main()
