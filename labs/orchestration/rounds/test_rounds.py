"""Exercise claims only in disposable linked worktrees."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import shutil
import json
import re
import subprocess
import sys
import tempfile
import unittest


class RoundTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.base = Path(tmp.name) / "base"
        self.other = Path(tmp.name) / "other"
        self.base.mkdir()
        folder = self.base / "labs/orchestration/rounds"
        folder.mkdir(parents=True)
        for name in ("PLAN.md", "rounds.py", "explore.html.in", ".gitignore"):
            shutil.copy(Path(__file__).with_name(name), folder)
        self.log = folder / ".runs.jsonl"

        def git(*args):
            subprocess.run(["git", "-c", "user.email=test@example.org", "-c", "user.name=Test",
                            *args], check=True, cwd=self.base, capture_output=True)
        git("init")
        git("add", "labs")
        git("commit", "-m", "Plan")
        git("worktree", "add", "-b", "lab", str(self.other))

    def call(self, *args, cwd=None, ok=True):
        result = subprocess.run([sys.executable, "labs/orchestration/rounds/rounds.py", *args],
                                text=True, capture_output=True, cwd=cwd or self.base)
        self.assertEqual(result.returncode == 0, ok, result.stderr)
        return result.stdout if ok else result.stderr

    def test_handoff(self):
        self.assertIn("Idle", self.call("status"))
        self.assertIn("No chase", self.call("show", "R03"))
        self.assertFalse(self.log.exists())
        self.call("start", "R04", "seq", ok=False)
        claim = self.call("start", "R03", "seq").split()[3]
        self.call("note", "R03", claim, "trace pending", cwd=self.other)
        self.call("done", "R03", claim, "  ", ok=False)
        self.call("hold", "R03", claim, "clock mismatch")
        self.assertIn("R03 hold", self.call("status", cwd=self.other))
        new = self.call("start", "R03", "seq2", cwd=self.other).split()[3]
        self.call("done", "R03", claim, "stale", ok=False)
        self.call("done", "R04", new, "wrong task", ok=False)
        self.call("done", "R03", new, "trace passed")
        self.call("start", "R03", "seq", ok=False)
        status = self.call("status", cwd=self.other)
        self.assertIn("Idle", status)
        self.assertIn("R04 ready", status)
        self.assertIn("trace pending", self.call("history"))
        self.assertEqual(subprocess.check_output(["git", "status", "--porcelain"], cwd=self.base), b"")

    def test_branches(self):
        preview = self.call("choices", "--after", "R13", cwd=self.other)
        self.assertIn("R15  L", preview)
        self.assertIn("opens R14 with R13", preview)
        self.assertIn("opens R14 with R12", self.call("choices", "--after", "R12"))
        self.assertIn("can reuse R13", preview)
        self.assertNotIn("R14  L", preview)
        self.call("choices", "--after", "R14", ok=False)
        self.assertFalse(self.log.exists())
        for key in ("R13", "R12"):
            claim = self.call("start", key, "sampler").split()[3]
            result = self.call("done", key, claim, "fixture checked")
            if key == "R13":
                self.call("start", "R14", "sampler", ok=False)
        self.assertIn("R14  L", result)
        self.assertIn("R14 ready", self.call("status"))
        self.assertIn("Idle", self.call("status"))
        self.assertIn("R14  L", self.call("choices", cwd=self.other))

    def test_map_and_dependencies(self):
        expected = Path(__file__).with_name("MAP.md").read_text()
        self.assertEqual(self.call("map"), expected)
        self.assertEqual(sum(row.startswith("| R") and row[3].isdigit()
                             for row in expected.splitlines()), 30)
        plan = self.log.with_name("PLAN.md")
        original = plan.read_text()
        for bad in ("Helpful R99 for unknown sources.", "Requires R04"):
            plan.write_text(original.replace("Helpful R26 for an independent event trace.", bad))
            self.call("status", ok=False)

    def test_offline_preview(self):
        html = self.call("explore", cwd=self.other)
        tasks = json.loads(re.search(r'<script id="data" type="application/json">(.*?)</script>', html)[1])
        self.assertEqual(len(tasks), 30)
        self.assertEqual(tasks["R30"]["needs"], ["R01"])
        self.assertEqual(tasks["R14"]["needs"], ["R12", "R13"])
        self.assertIn("R13", tasks["R12"]["helpful"])
        self.assertFalse(self.log.exists())

    def test_race(self):
        def start(path, key):
            return subprocess.run([sys.executable, "labs/orchestration/rounds/rounds.py",
                                   "start", key, "test"], cwd=path, text=True, capture_output=True)
        with ThreadPoolExecutor(2) as pool:
            outcomes = list(pool.map(start, [self.base, self.other], ["R01", "R03"]))
        self.assertEqual(sorted(r.returncode for r in outcomes), [0, 2])
        self.assertIn("Already active", "".join(r.stderr for r in outcomes))
        self.assertEqual(len(self.log.read_text().splitlines()), 1)
        self.assertEqual(self.call("status"), self.call("status", cwd=self.other))


if __name__ == "__main__":
    unittest.main()
