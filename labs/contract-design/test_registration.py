"""Offline registration/gate tests using temporary copies, never the live ledger."""
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

import gate
from register import ROUND_DIR, make_candidate, read_plan, tasks

class Registration(unittest.TestCase):
    def test_registration_and_idempotence(self):
        ts = tasks()
        with tempfile.TemporaryDirectory() as td:
            p = Path(td) / "PLAN.md"
            source = (ROUND_DIR / "PLAN.md").read_bytes()
            p.write_bytes(source)
            old = read_plan(p)
            candidate, parsed, mapping = make_candidate(p)
            self.assertEqual(p.read_bytes(), source)
            self.assertEqual(len(mapping), 128)
            self.assertEqual(list(parsed)[-1], "R32")
            for rid, prior in old.items():
                self.assertEqual(parsed[rid], prior)
            for t in ts:
                self.assertEqual(parsed[mapping[t["id"]]].needs,
                                 [mapping[k] for k in t["requires"]])
            p.write_bytes(candidate)
            again, _, same = make_candidate(p)
            self.assertEqual(candidate, again)
            self.assertEqual(mapping, same)

    def test_collision_and_partial(self):
        with tempfile.TemporaryDirectory() as td:
            p = Path(td) / "PLAN.md"
            p.write_text("# Plan\n\n## R999 | other | S | Independent\n\n"
                         "Resources offline\n\n## R32 | test | S | Final\n\nResources offline\n")
            _, _, mapping = make_candidate(p)
            self.assertEqual(mapping["D01-draft"], "R1000")
            p.write_text("# Plan\n\n## R999 | contract-architect | L | API-D01-draft — "
                         "Draft and research: Shared Memory & Circular Buffers\n\n"
                         "Resources offline\n\n## R32 | test | S | Final\n\nResources offline\n")
            with self.assertRaises(ValueError):
                make_candidate(p)

    def test_order_and_review_gate(self):
        ts = tasks()
        lookup = {t["id"]: t for t in ts}
        self.assertEqual(lookup["D01-listen"]["requires"], ["D01-final"])
        self.assertIn("D01-listen", lookup["D02-draft"]["requires"])
        previous = "D02-final"
        for n in range(3,13):
            d = f"D{n:02}" + ("R" if n<5 else "")
            self.assertIn(previous, lookup[d+"-draft"]["requires"])
            for num,stage,source in [(1,"refine","draft"),(2,"final","refine")]:
                children = [f"{d}-{role}-{num}" for role in ("planner","runtime","consumer")]
                self.assertEqual(lookup[d+"-"+stage]["requires"], children)
                for key in children:
                    self.assertEqual(lookup[key]["requires"],[d+"-"+source])
                self.assertEqual(len({lookup[k]["owner"] for k in children}),3)
            previous = d+"-final"
        self.assertIn("D03-audit",lookup["D03R-draft"]["requires"])
        self.assertIn("block",gate.allowed_outcomes("consumer-2"))
        with tempfile.TemporaryDirectory() as td, patch.object(gate, "REVIEWS", Path(td)):
            mapping = {"D01-planner-2": "R1", "D01-runtime-2": "R2"}
            events = {"R1": {"action": "done", "claim": "one"},
                      "R2": {"action": "done", "claim": "two"}}
            final = lookup["D01-final"]
            with self.assertRaises(ValueError):
                gate.accepted_inputs(final, mapping, events)
            for tid, rid in mapping.items():
                (Path(td) / (rid+".json")).write_text(json.dumps({
                    "stage": tid, "claim": events[rid]["claim"], "commit": rid,
                    "outcome": "approve"}))
            self.assertEqual(gate.accepted_inputs(final, mapping, events),
                             {"D01-planner-2": "R1", "D01-runtime-2": "R2"})
            file = Path(td) / "R2.json"
            record = json.loads(file.read_text())
            record["outcome"] = "block"
            file.write_text(json.dumps(record))
            with self.assertRaises(ValueError):
                gate.accepted_inputs(final, mapping, events)
            record["outcome"] = "approve"
            record["claim"] = "old"
            file.write_text(json.dumps(record))
            with self.assertRaises(ValueError):
                gate.accepted_inputs(final, mapping, events)

if __name__ == "__main__":
    unittest.main()
