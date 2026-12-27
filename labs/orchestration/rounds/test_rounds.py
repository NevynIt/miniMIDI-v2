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
        self.ids = re.findall(r"^## (R\d+) \|", (folder / "PLAN.md").read_text(), re.M)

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
        self.assertIn("R32 wait", self.call("status"))
        self.call("start", "R32", "usb-descriptors", ok=False)
        self.assertIn("Idle", self.call("status"))
        self.assertIn("R14  L", self.call("choices", cwd=self.other))

    def test_map_and_dependencies(self):
        expected = Path(__file__).with_name("MAP.md").read_text()
        self.assertEqual(self.call("map"), expected)
        self.assertEqual(re.findall(r"^\| (R\d+) ", expected, re.M), self.ids)
        plan = self.log.with_name("PLAN.md")
        original = plan.read_text()
        unknown = max(int(key[1:]) for key in self.ids) + 1
        for bad in (f"Helpful R{unknown} for unknown sources.", "Requires R04"):
            plan.write_text(original.replace("Helpful R26 for an independent event trace.", bad))
            self.call("status", ok=False)

    def test_firmware_evidence(self):
        from firmware_gate import check
        from rounds import read_plan
        plan = read_plan(Path(__file__).with_name("PLAN.md"))
        for task in plan.values():
            if not task.title.startswith("FW-"):
                continue
            events = {k: dict(action="done", claim=k) for k in task.needs}
            accepted = {k: dict(claim=k, commit="abc", evidence="trace") for k in task.needs}
            check(task, events, accepted)
            for k in task.needs:
                with self.assertRaises(SystemExit):
                    check(task, events, {i:v for i,v in accepted.items() if i != k})
                with self.assertRaises(SystemExit):
                    check(task, events, {**accepted, k:dict(accepted[k], claim="old")})
                with self.assertRaises(SystemExit):
                    check(task, {**events, k:dict(events[k], action="hold")}, accepted)

    def test_firmware_queue(self):
        from rounds import read_plan
        here = Path(__file__).resolve().parent
        plan = read_plan(here / "PLAN.md")
        rows = json.loads((here.parents[1] / "firmware-rounds" /
                           "miniMIDI_v2_lab_rounds.json").read_text())["rounds"]
        ids = {x["id"]: f"R{i}" for i, x in enumerate(rows, 204)}
        self.assertEqual(len(ids), 81)
        self.assertEqual(len({x["unit"] for x in rows if x["unit"]}), 57)
        self.assertEqual(sum(x["bench"] == "offline" for x in rows), 71)
        for x in rows:
            task = plan[ids[x["id"]]]
            self.assertEqual(x["ledger_id"], ids[x["id"]])
            self.assertEqual(x["reservation"], "bench rp2350" if x["ledger_id"] in ['R271', 'R281', 'R280', 'R275', 'R276', 'R284'] else x["bench"].split()[0])
            self.assertTrue(task.title.startswith(x["id"] + " — "))
            self.assertEqual((task.owner, task.size), (x["owner"], x["size"]))
            self.assertEqual(task.needs, [ids[k] for k in x["requires"]])
            self.assertEqual(task.helpful, [ids[k] for k in x["helpful"]])
            self.assertEqual(task.resources, [] if x["bench"] == "offline"
                             else x["reservation"].split())
            if not task.resources:
                self.assertFalse(any(plan[k].resources for k in task.needs))

    def test_offline_preview(self):
        html = self.call("explore", cwd=self.other)
        tasks = json.loads(re.search(r'<script id="data" type="application/json">(.*?)</script>', html)[1])
        self.assertEqual(list(tasks), self.ids)
        self.assertEqual(self.ids[-1], "R32")
        self.assertEqual(tasks["R32"]["owner"], "usb-descriptors")
        pending = list(tasks["R32"]["needs"])
        required = set()
        while pending:
            key = pending.pop()
            if key not in required:
                required.add(key)
                pending.extend(tasks[key]["needs"])
        # R186 onward are independent of the legacy rig release.
        self.assertEqual(required, {f"R{i:02d}" for i in range(1, 186)} - {"R32"})
        self.assertTrue({f"R{i:02d}" for i in range(1, 32)} <= required)
        self.assertEqual(tasks["R30"]["needs"], ["R01"])
        self.assertEqual(tasks["R31"]["needs"], ["R09"])
        self.assertEqual(tasks["R31"]["owner"], "apc-emulator")
        self.assertEqual(tasks["R20"]["needs"], ["R09"])
        self.assertEqual(tasks["R14"]["needs"], ["R12", "R13"])
        self.assertIn("R13", tasks["R12"]["helpful"])
        self.assertFalse(self.log.exists())

    def test_primary_helper_from_older_checkout(self):
        helper = Path("labs/orchestration/rounds/rounds.py")
        (self.other / helper).write_text("raise SystemExit('old protocol')")
        self.call("start", "R03", "sequencer")
        primary = [sys.executable, self.base / helper]
        subprocess.run([*primary, "start", "R10", "rig"], cwd=self.other,
                       capture_output=True, check=True)
        status = subprocess.check_output([*primary, "status"], cwd=self.other, text=True)
        self.assertEqual(status, self.call("status"))
        self.assertIn("Active R03 by sequencer", status)
        self.assertIn("Active R10 by rig", status)

    def race(self, first, second):
        def start(path, key):
            return subprocess.run([sys.executable, "labs/orchestration/rounds/rounds.py",
                                   "start", key, "test"], cwd=path, text=True, capture_output=True)
        with ThreadPoolExecutor(2) as pool:
            return list(pool.map(start, [self.base, self.other], [first, second]))

    def test_same_round_race(self):
        outcomes = self.race("R03", "R03")
        self.assertEqual(sorted(r.returncode for r in outcomes), [0, 2])
        self.assertIn("Already active", "".join(r.stderr for r in outcomes))
        self.assertEqual(len(self.log.read_text().splitlines()), 1)
        self.assertEqual(self.call("status"), self.call("status", cwd=self.other))

    def test_hardware_reservations(self):
        for pair in (("R37", "R40"), ("R49", "R50")):
            outcomes = self.race(*pair)
            self.assertEqual(sorted(r.returncode for r in outcomes), [0, 2])
            self.assertIn("reserved by", "".join(r.stderr for r in outcomes))
        ledger = json.loads(self.call("status", "--json"))
        self.assertEqual(len(ledger["active"]), 2)
        self.assertTrue(ledger["rounds"]["R43"]["conflict"])
        self.assertFalse(ledger["rounds"]["R46"]["conflict"])
        self.call("start", "R46", "mmedia")
        self.assertIn("reserved by", self.call("start", "R43", "lua-runtime", ok=False))
        for key, entry in ledger["active"].items():
            self.call("done", key, entry["claim"], "released")
        self.call("start", "R43", "lua-runtime")

    def test_standalone_pizero_is_exclusive_and_independent(self):
        rows = json.loads(self.call("status", "--json"))["rounds"]
        for key in ("R137", "R138", "R139"):
            self.assertEqual(rows[key]["resources"], ["pizero"])
        # Remove prerequisites only in the disposable plan to exercise contention.
        path = self.log.with_name("PLAN.md")
        path.write_text(re.sub(r"(^## R13[89] .*?\n\n)Requires .*?$", r"\1", path.read_text(), flags=re.M))
        self.call("start", "R37", "audio-buffers")
        results = self.race("R138", "R139")
        self.assertEqual(sorted(r.returncode for r in results), [0, 2])
        self.assertIn("pizero reserved by", "".join(r.stderr for r in results))
        self.assertEqual(len(json.loads(self.call("status", "--json"))["active"]), 2)

    def fill_four_independent_rounds(self):
        for key, lab in (("R37", "audio-buffers"), ("R46", "mmedia")):
            claim = self.call("start", key, lab).split()[3]
            self.call("done", key, claim, "fixture and release")
        for key, lab in (("R38", "probe-hub"), ("R50", "usb-descriptors"),
                         ("R47", "sequencer"), ("R48", "virtual-rig")):
            self.call("start", key, lab, cwd=self.other)

    def test_fill_four_independent_rounds(self):
        self.fill_four_independent_rounds()
        snapshot = json.loads(self.call("status", "--json"))
        self.assertEqual(snapshot["limit"], 5)
        self.assertEqual(snapshot["regular_limit"], 4)
        self.assertEqual(set(snapshot["active"]), {"R38", "R50", "R47", "R48"})
        self.assertIn("4 rounds", self.call("start", "R40", "stack-boot", ok=False))
        self.call("done", "R47", snapshot["active"]["R47"]["claim"], "offline")
        self.assertIn("bench reserved", self.call("start", "R40", "stack-boot", ok=False))
        self.call("done", "R38", snapshot["active"]["R38"]["claim"], "released")
        self.call("start", "R40", "stack-boot")

    def test_extra_place_is_only_for_standalone_pizero(self):
        # Make the isolated trial ready without running its historical prerequisites.
        path = self.log.with_name("PLAN.md")
        path.write_text(path.read_text().replace("Requires R88 R95\n", "", 1))
        self.fill_four_independent_rounds()
        self.assertIn("4 rounds", self.call("start", "R43", "lua-runtime", ok=False))
        self.call("start", "R137", "stack-boot", cwd=self.other)
        snapshot = json.loads(self.call("status", "--json"))
        self.assertEqual(len(snapshot["active"]), 5)
        self.assertIn("5 rounds", self.call("start", "R43", "lua-runtime", ok=False))
        self.call("done", "R38", snapshot["active"]["R38"]["claim"], "released")
        self.call("start", "R43", "lua-runtime")

    def test_race_for_last_slot(self):
        for key, lab in (("R03", "sequencer"), ("R10", "virtual-rig"), ("R12", "dsp-vm")):
            self.call("start", key, lab)
        outcomes = self.race("R02", "R13")
        self.assertEqual(sorted(r.returncode for r in outcomes), [0, 2])
        self.assertIn("4 rounds", "".join(r.stderr for r in outcomes))
        self.assertEqual(len(json.loads(self.call("status", "--json"))["active"]), 4)

    def test_offline_preparation_keeps_physical_gates(self):
        for key in ("R09", "R31", "R16", "R46", "R37"):
            claim = self.call("start", key, "fixture").split()[3]
            self.call("done", key, claim, "fixture ready")
        self.call("start", "R38", "probe-hub")
        for key, lab in (("R64", "dsp-vm"), ("R65", "object-store"), ("R66", "apc-emulator")):
            self.call("start", key, lab)
        snapshot = json.loads(self.call("status", "--json"))
        for key in ("R64", "R65", "R66"):
            self.assertEqual(snapshot["rounds"][key]["resources"], [])
        self.assertIn("4 rounds", self.call("start", "R47", "sequencer", ok=False))
        for key in ("R64", "R65", "R66"):
            self.call("done", key, snapshot["active"][key]["claim"], "offline")
        rows = json.loads(self.call("status", "--json"))["rounds"]
        for key in ("R54", "R55", "R61"):
            self.assertEqual(rows[key]["state"], "wait")
        self.assertIn("bench reserved", rows["R40"]["conflict"])

    def test_combined_rig_and_owner(self):
        self.call("start", "R50", "usb-descriptors")
        self.assertIn("already owns", self.call("start", "R45", "other", ok=False))
        rows = json.loads(self.call("status", "--json"))["rounds"]
        self.assertEqual(rows["R52"]["resources"], ["bench", "rp2350"])
        self.assertTrue(all(rows[f"R{i}"]["resources"] is not None for i in range(37, 67)))

    def test_distinct_round_race(self):
        outcomes = self.race("R10", "R12")
        self.assertEqual([r.returncode for r in outcomes], [0, 0])
        claims = [r.stdout.split()[3] for r in outcomes]
        self.assertNotEqual(*claims)
        self.assertEqual(len(self.log.read_text().splitlines()), 2)
        status = self.call("status")
        self.assertEqual(status, self.call("status", cwd=self.other))
        for key, claim in zip(("R10", "R12"), claims):
            self.assertIn(f"Active {key} by test ({claim})", status)

    def test_parallel_handoffs(self):
        seq = self.call("start", "R03", "sequencer").split()[3]
        rig = self.call("start", "R10", "virtual-rig", cwd=self.other).split()[3]
        dsp = self.call("start", "R12", "dsp-vm").split()[3]
        self.call("note", "R10", rig, "measuring jitter")
        before = self.log.read_bytes()
        self.call("start", "R03", "duplicate", ok=False)
        self.call("start", "R04", "sequencer", ok=False)
        for action in ("note", "hold", "done"):
            self.call(action, "R03", dsp, "wrong claim", ok=False)
        choices = self.call("choices")
        self.assertNotIn("must close", choices)
        for key in ("R03", "R10", "R12"):
            self.assertIn(f"Active {key} by", choices)
            self.assertNotIn(f"{key}  ", choices)
        self.assertIn("R04  M", self.call("choices", "--after", "R03"))
        self.assertEqual(before, self.log.read_bytes())

        self.call("hold", "R10", rig, "checkpoint", cwd=self.other)
        self.assertNotIn("R10  M", self.call("choices", "--after", "R02"))
        result = self.call("done", "R03", seq, "jump passed")
        self.assertIn("R04  M", result)
        self.assertIn(f"Active R12 by dsp-vm ({dsp})", result)
        status = self.call("status")
        self.assertNotIn("Idle", status)
        self.assertIn("R03 done", status)
        self.assertIn("R04 ready", status)
        self.assertIn("R10 hold", status)
        self.assertIn("R12 active", status)
        new = self.call("start", "R10", "rig2").split()[3]
        self.call("done", "R10", rig, "stale", ok=False)
        self.call("done", "R12", dsp, "sampler checked", cwd=self.other)
        self.call("done", "R10", new, "jitter checked")
        self.assertIn("Idle", self.call("status"))
        history = self.call("history")
        self.assertIn(f"R10 virtual-rig note {rig} measuring jitter", history)
        self.assertIn(f"R12 dsp-vm done {dsp} sampler checked", history)


if __name__ == "__main__":
    unittest.main()
