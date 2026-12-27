"""Coordinator review of firmware provider handoffs, independent of ledger completion."""
import json
from pathlib import Path
import subprocess
import sys
from rounds import read_plan

root = Path(__file__).resolve().parent
reviews = root / ".firmware-reviews"

def check(task, events, accepted):
    for dep in task.needs:
        event = events.get(dep, {})
        review = accepted.get(dep, {})
        if (event.get("action") != "done" or not event.get("claim")
                or review.get("claim") != event["claim"]
                or not review.get("commit") or not review.get("evidence")):
            raise SystemExit(f"{dep} needs a verified provider handoff")

def main(action, rid, *args):
    task = read_plan(root / "PLAN.md")[rid]
    if not task.title.startswith("FW-") or task.resources != [] and not (rid in ['R271', 'R281', 'R280', 'R275', 'R276', 'R284'] and task.resources == ["bench", "rp2350"] or rid in {"R235", "R277", "R278"} and task.resources == ["bench"] or rid == "R279" and task.resources == ["pizero"]):
        raise SystemExit("Outside authorized firmware scope")
    events = {}
    for line in (root / ".runs.jsonl").read_text().splitlines():
        event = json.loads(line)
        if event["action"] != "note":
            events[event["id"]] = event
    accepted = {p.stem: json.loads(p.read_text()) for p in reviews.glob("R*.json")}
    check(task, events, accepted)
    if action == "check":
        return
    if action != "accept" or len(args) != 2 or not args[1].strip():
        raise SystemExit("Expected accept ID COMMIT 'verified evidence and scope'")
    if events.get(rid, {}).get("action") != "done":
        raise SystemExit("Cannot accept an unfinished provider")
    commit = subprocess.check_output(["git", "rev-parse", "--verify", "--end-of-options",
                                      args[0] + "^{commit}"], cwd=root, text=True).strip()
    reviews.mkdir(exist_ok=True)
    path = reviews / (rid + ".json")
    tmp = path.with_suffix(".tmp")
    tmp.write_text(json.dumps(dict(claim=events[rid]["claim"], commit=commit, evidence=args[1])))
    tmp.replace(path)

if __name__ == "__main__":
    main(*sys.argv[1:])
