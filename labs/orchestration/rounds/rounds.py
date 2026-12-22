"""Track Jill's authorized rounds across linked Git worktrees."""
import argparse
import datetime
import fcntl
import json
import os
from pathlib import Path
import re
import subprocess
import uuid
from typing import NamedTuple


REGULAR_LIMIT = 4
MAX_ACTIVE = REGULAR_LIMIT + 1  # One extra place for the standalone PiZero.


class Round(NamedTuple):
    owner: str
    size: str
    title: str
    needs: list[str]
    helpful: list[str]
    body: str

    @property
    def resources(self):
        labels = re.findall(r"^Resources (.+)$", self.body, re.M)
        if not labels:
            return None  # Historical briefs predate hardware reservations.
        names = labels[0].split()
        if (len(labels) != 1 or not names or len(set(names)) != len(names)
                or not set(names) <= {"bench", "rp2350", "spare-probe", "pizero", "offline"}
                or ("offline" in names and len(names) != 1)):
            raise SystemExit(f"Check resources for {self.title}")
        return [] if names == ["offline"] else names


def conflict(plan, active, key):
    """Evaluate while holding the same lock as the history append."""
    task = plan[key]
    if len(active) >= MAX_ACTIVE:
        return f"{MAX_ACTIVE} rounds already active"
    regular = sum(plan[other].resources != ["pizero"] for other in active)
    if task.resources != ["pizero"] and regular >= REGULAR_LIMIT:
        return f"{REGULAR_LIMIT} rounds already active outside the standalone PiZero"
    for other in active:
        current = plan[other]
        if current.owner == task.owner:
            return f"{task.owner} already owns {other}"
        if current.resources is None and task.resources is None:
            continue
        if current.resources is None or task.resources is None:
            return f"Unspecified hardware scope for {key} or {other}"
        overlap = set(task.resources) & set(current.resources)
        if overlap:
            return f"{' '.join(sorted(overlap))} reserved by {other}"
    return None


def git(*args):
    return subprocess.check_output(["git", *args], text=True).strip()


def read_plan(path):
    plan = {}
    for entry in path.read_text().split("\n## ")[1:]:
        header, body = entry.strip().split("\n", 1)
        key, owner, size, title = header.split(" | ", 3)
        deps = re.findall(r"^Requires (R[0-9]+(?: R[0-9]+)*)$", body, re.M)
        needs = deps[0].split() if deps else []
        if (key in plan or not re.fullmatch("R[0-9]+", key) or size not in ("S", "M", "L")
                or body.count("Requires ") != len(deps) or len(deps) > 1):
            raise SystemExit(f"Check brief {header}")
        hints = re.findall(r"^Helpful (.+)$", body, re.M)
        helpful = re.findall(r"\bR[0-9]+\b", " ".join(hints))
        if (len(hints) > 1 or (hints and not helpful)
                or len(set(needs + helpful)) != len(needs + helpful) or key in helpful):
            raise SystemExit(f"Check related rounds for {key}")
        plan[key] = Round(owner, size, title, needs, helpful, body.strip())
    for key, task in plan.items():
        if set(task.helpful) - plan.keys():
            raise SystemExit(f"Unknown optional dependency for {key}")
    if not plan:
        raise SystemExit("Empty plan")
    remaining = set(plan)
    while remaining:
        ready = {k for k in remaining if set(plan[k].needs) <= (set(plan) - remaining)}
        if not ready:
            raise SystemExit(f"Missing or circular prerequisites for {sorted(remaining)}")
        remaining -= ready
    return plan


def dependency_map(plan):
    print("""# Choose a branch

Generated from [the briefs](PLAN.md) by `rounds.py map`. Arrows are **required** handoffs.
The table shows direct links in both directions. Helpful results can be used in either order.
See [how to get live choices](README.md#choosing-a-branch) before starting a round.

```mermaid
flowchart LR""")
    for key, task in plan.items():
        print(f'    {key}["{key} · {task.owner}"]')
    for key, task in plan.items():
        for dep in task.needs:
            print(f"    {dep} --> {key}")
    print("""```

| Round | Requires | Helpful | Required by | Also helps |
|---|---|---|---|---|""")
    for key, task in plan.items():
        links = (task.needs, task.helpful, [k for k in plan if key in plan[k].needs],
                 [k for k in plan if key in plan[k].helpful])
        cells = [" ".join(row) or "—" for row in links]
        print("|", key, task.title, "|", " | ".join(cells), "|")


def choices(plan, state, last):
    """Offer branches without reserving any. Fall back to independent work."""
    ready = {k: t for k, t in plan.items() if k not in state
             and all(state.get(d) == "done" for d in t.needs)}
    if not ready:
        print("No new ready rounds. Check status for holds or completed work.")
        return
    print("Choices by dependency only. Check bench access separately.")

    def priority(k):
        task = ready[k]
        if last in task.needs:
            return 0, f"uses {last}"
        for goal, target in plan.items():
            if (last in target.needs and k in target.needs and goal not in state
                    and all(d == k or state.get(d) == "done" for d in target.needs)):
                return 1, f"opens {goal} with {last}"
        if last in task.helpful:
            return 2, f"can reuse {last}"
        if last in plan and k in plan[last].helpful:
            return 3, f"complements {last}"
        return 4, "ready"

    def rank(k):
        return priority(k)[0], -sum(state.get(d) == "done" for d in ready[k].helpful)

    for k in sorted(ready, key=rank)[:4]:
        task = ready[k]
        print(f"{k}  {task.size}  {task.title} ({priority(k)[1]})")
    if len(ready) > 4:
        print(f"Plus {len(ready) - 4} more in status.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="action", required=True)
    commands.add_parser("map")
    commands.add_parser("explore")
    commands.add_parser("choices").add_argument("--after", metavar="ID")
    for action in ("status", "history", "show", "start", "note", "done", "hold"):
        sub = commands.add_parser(action)
        if action == "status":
            sub.add_argument("--json", action="store_true", help="locked snapshot for the coordinator")
        if action in ("show", "start", "note", "done", "hold"):
            sub.add_argument("id")
        if action == "start":
            sub.add_argument("session")
        if action in ("note", "done", "hold"):
            sub.add_argument("claim")
            sub.add_argument("message")
    args = parser.parse_args()
    base = Path(git("worktree", "list", "--porcelain").splitlines()[0].removeprefix("worktree "))
    folder = base / "labs/orchestration/rounds"
    log = folder / ".runs.jsonl"
    plan_file = folder / "PLAN.md"
    if not plan_file.is_file():
        parser.error(f"Install the plan in the primary worktree at {folder}")
    plan = read_plan(plan_file)
    if hasattr(args, "id") and args.id not in plan:
        parser.error("Unknown ID")
    if args.action == "explore":
        template = (folder / "explore.html.in").read_text()
        data = json.dumps({k: t._asdict() for k, t in plan.items()}).replace("<", r"\u003c")
        print(template.replace(">[]</script>", ">" + data + "</script>"))
        return
    if args.action == "map":
        dependency_map(plan)
        return
    if args.action == "show":
        t = plan[args.id]
        print(args.id, t.owner, t.size, t.title, "\n\n" + t.body)
        return
    # Serialize read/check/append even when two lab sessions race to claim.
    with plan_file.open() as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        events = [json.loads(line) for line in log.read_text().splitlines()] if log.exists() else []
        state, active, last = {}, {}, None
        for e in events:
            if args.action == "history":
                print(e["utc"], e["id"], e["session"], e["action"], e["claim"], e["message"])
            if e["action"] == "note":
                continue
            state[e["id"]] = e["action"]
            if e["action"] == "start":
                active[e["id"]] = e
            else:
                active.pop(e["id"], None)
                if e["action"] == "done":
                    last = e["id"]
        if args.action == "history":
            return

        def missing(key):
            return [d for d in plan[key].needs if state.get(d) != "done"]

        def show_active():
            for key, entry in active.items():
                print(f'Active {key} by {entry["session"]} ({entry["claim"]})')

        if args.action == "choices":
            show_active()
            if args.after:
                if args.after not in plan or missing(args.after):
                    parser.error("Choose a known ID with completed prerequisites")
                last = args.after
                state[last] = "done"
                print("Preview only, assuming completion of", last)
            choices(plan, state, last)
            return
        if args.action == "status" and args.json:
            rows = {}
            for key, task in plan.items():
                status = state.get(key, "wait" if missing(key) else "ready")
                rows[key] = dict(state="active" if status == "start" else status, owner=task.owner,
                                 resources=task.resources, conflict=conflict(plan, active, key)
                                 if status == "ready" else None)
            print(json.dumps(dict(rounds=rows, active=active, limit=MAX_ACTIVE, regular_limit=REGULAR_LIMIT,
                                  starts=[e["utc"] for e in events if e["action"] == "start"])))
            return
        if args.action == "status":
            print("Ledger", log)
            show_active()
            if not active:
                print("Idle")
            for key, task in plan.items():
                status = state.get(key, "wait" if missing(key) else "ready")
                if status == "start":
                    status = "active"
                print(key, status.ljust(6), task.owner.ljust(16), task.size, task.title, *missing(key))
            return
        current = active.get(args.id)
        if args.action == "start":
            if current:
                parser.error(f'Already active {args.id} by {current["session"]}')
            if state.get(args.id) == "done" or missing(args.id) or not args.session.strip():
                parser.error("Check session, completed work and prerequisites with status")
            reason = conflict(plan, active, args.id)
            if reason:
                parser.error(reason)
            claim = uuid.uuid4().hex[:12]
            session, message = args.session, plan[args.id].title
        else:
            if not current or args.claim != current["claim"]:
                parser.error("No matching active claim")
            claim, session, message = args.claim, current["session"], args.message.strip()
            if not message:
                parser.error("Include a handoff")
        event = dict(utc=datetime.datetime.now(datetime.timezone.utc).isoformat(timespec="seconds"),
                     id=args.id, action=args.action, session=session, claim=claim, message=message)
        with log.open("a") as out:
            print(json.dumps(event), file=out)
            out.flush()
            os.fsync(out)
        print(args.action, args.id, session, claim, message)
        if args.action in ("done", "hold"):
            state[args.id] = args.action
            del active[args.id]
            show_active()
            choices(plan, state, args.id if args.action == "done" else last)


if __name__ == "__main__":
    main()
