#!/usr/bin/env python3
"""Local evidence acceptance for the existing ledger, not a second scheduler."""
import argparse
import fcntl
import json
from pathlib import Path
import subprocess
import tempfile

from register import HERE, ROUND_DIR, read_plan, tasks, stage_map, verify

REVIEWS = ROUND_DIR / ".contract-design-reviews"
REPO = HERE.parents[1]

def git(*args):
    return subprocess.check_output(["git", "-C", str(REPO), *args], text=True).strip()

def read_json(path):
    return json.loads(path.read_text())

def latest_events():
    path = ROUND_DIR / ".runs.jsonl"
    result = {}
    if path.exists():
        for line in path.read_text().splitlines():
            event = json.loads(line)
            if event["action"] != "note":
                result[event["id"]] = event
    return result

def accepted_inputs(task, mapping, events):
    result = {}
    for tid in task["requires"]:
        rid = mapping[tid]
        event = events.get(rid, {})
        record = REVIEWS / (rid + ".json")
        if event.get("action") != "done" or not event.get("claim") or not record.is_file():
            raise ValueError(tid + " needs a completed and accepted handoff")
        review = read_json(record)
        if review.get("claim") != event["claim"] or review.get("stage") != tid or not review.get("commit"):
            raise ValueError(tid + " has stale acceptance")
        if tid.endswith(("-planner-2", "-runtime-2", "-consumer-2")) and review["outcome"] != "approve":
            raise ValueError(tid + " blocked; obtain Jill's decision")
        if tid.startswith("V") and review["outcome"] != "pass":
            raise ValueError(tid + " is not a usable required provider")
        result[tid] = review["commit"]
    return result

def allowed_outcomes(stage):
    if stage in ("draft", "refine", "audit"):
        return {"ready"}
    if stage in ("planner-1", "runtime-1", "consumer-1"):
        return {"approve", "changes"}
    if stage in ("planner-2", "runtime-2", "consumer-2"):
        return {"approve", "block"}
    if stage in ("final", "publication"):
        return {"approved"}
    if stage == "experiment":
        return {"pass", "negative", "partial"}
    raise ValueError("Unknown stage")

def accept(task, rid, event, inputs, commit_arg, evidence):
    if event.get("action") != "done" or not event.get("claim"):
        raise ValueError("Cannot accept unfinished stage")
    if not evidence.strip():
        raise ValueError("Supply the coordinator's actual evidence and scope")
    commit = git("rev-parse", "--verify", "--end-of-options", commit_arg + "^{commit}")
    folder = "labs/contract-design/" + task["artifact"] + "/"
    handoff = json.loads(git("show", commit + ":" + folder + "handoff.json"))
    if (handoff.get("stage") != task["id"]
            or handoff.get("inputs") != inputs
            or handoff.get("outcome") not in allowed_outcomes(task["stage"])):
        raise ValueError("Wrong stage, predecessor commits or outcome")
    for name in task["files"]:
        if not git("show", commit + ":" + folder + name).strip():
            raise ValueError("Missing/empty artifact: " + name)
    if task["stage"]=="final" and "support.hpp" in task["files"]:
        prefix=task["id"].removesuffix("-final")
        consumer=inputs[prefix+"-consumer-2"]
        base=folder.removesuffix("final/")
        revisions = {json.loads(git("show", sha+":"+base+folder_name+"/handoff.json"))["inputs"][prefix+"-refine"]
                     for role,folder_name in (("planner","reviews/planner-2"),("runtime","reviews/runtime-2"),("consumer","consumers/2"))
                     for sha in [inputs[prefix+"-"+role+"-2"]]}
        if len(revisions)!=1:
            raise ValueError("Second pass did not review one revision")
        revised=revisions.pop()
        for name in ("contract.hpp","acceptance.md","examples.cpp","support.hpp","listen.cpp"):
            api=name in ("contract.hpp","acceptance.md")
            source=(revised if api else consumer)+":"+base+("v2/" if api else "consumers/2/")+name
            target=commit+":"+folder+name
            if name=="listen.cpp" and not any(git("ls-tree",sha,"--",path) for sha,path in (source.split(":",1),target.split(":",1))):
                continue
            if git("rev-parse","--verify",source)!=git("rev-parse","--verify",target):
                raise ValueError("Final differs from approved source: "+name)
    value = {"stage": task["id"], "claim": event["claim"], "commit": commit,
             "inputs": inputs, "outcome": handoff["outcome"], "evidence": evidence}
    REVIEWS.mkdir(exist_ok=True)
    path = REVIEWS / (rid + ".json")
    if path.exists():
        if read_json(path) != value:
            raise ValueError("Acceptance already recorded; reconcile with coordinator, do not replace")
        return value
    with tempfile.NamedTemporaryFile(mode="w", dir=REVIEWS, delete=False) as out:
        json.dump(value, out, indent=2)
        out.write("\n")
        tmp = Path(out.name)
    tmp.replace(path)
    return value

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="action", required=True)
    check = sub.add_parser("check")
    check.add_argument("rid")
    approve = sub.add_parser("accept")
    approve.add_argument("rid")
    approve.add_argument("commit")
    approve.add_argument("evidence")
    args = parser.parse_args()
    # Primary checkout only; same plan lock as rounds.py. Do not edit plan concurrently.
    primary = Path(git("worktree", "list", "--porcelain").splitlines()[0].removeprefix("worktree "))
    if REPO.resolve() != primary.resolve():
        raise SystemExit("Run gate.py from the primary checkout")
    plan_file = ROUND_DIR / "PLAN.md"
    try:
        with plan_file.open() as lock:
            fcntl.flock(lock, fcntl.LOCK_EX)
            ts = tasks()
            plan = read_plan(plan_file)
            mapping = stage_map(plan, ts)
            if not mapping or args.rid not in mapping.values():
                raise ValueError("Unknown/unregistered campaign round")
            verify(plan, ts, mapping)
            task = next(t for t in ts if mapping[t["id"]] == args.rid)
            events = latest_events()
            inputs = accepted_inputs(task, mapping, events)
            if args.action == "check":
                print(json.dumps({"stage": task["id"], "inputs": inputs}, indent=2))
            else:
                print(json.dumps(accept(task, args.rid, events.get(args.rid, {}),
                                        inputs, args.commit, args.evidence), indent=2))
    except (ValueError, KeyError, OSError, subprocess.CalledProcessError) as exc:
        raise SystemExit(str(exc)) from exc

if __name__ == "__main__":
    main()
