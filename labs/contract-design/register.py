#!/usr/bin/env python3
"""Preview contract-design registration; never write the primary plan or ledger."""
import argparse
import contextlib
import hashlib
import io
import json
from pathlib import Path
import re
import sys
import tempfile

HERE = Path(__file__).resolve().parent
ROUND_DIR = HERE.parent / "orchestration" / "rounds"
sys.path.insert(0, str(ROUND_DIR))
from rounds import read_plan, dependency_map

PREFIX = "API-"

def digest(data):
    return hashlib.sha256(data).hexdigest()

def tasks():
    data = json.loads((HERE / "rounds.json").read_text())
    assert data["schema"] == "minimidi.contract-design/1"
    result = data["tasks"]
    if len(result) != 128 or len({t["id"] for t in result}) != 128:
        raise ValueError("Unexpected stage count or duplicate IDs")
    seen = set()
    for t in result:
        if not set(t["requires"]) <= seen:
            raise ValueError("Missing or forward required dependency: " + t["id"])
        seen.add(t["id"])
    if any(not set(t["helpful"]) <= seen for t in result):
        raise ValueError("Unknown optional dependency")
    return result

def title(t):
    return PREFIX + t["id"] + " — " + t["title"]

def stage_map(plan, ts):
    by_title = {title(t): t["id"] for t in ts}
    found = {}
    for rid, item in plan.items():
        if not item.title.startswith(PREFIX):
            continue
        if item.title not in by_title:
            raise ValueError("Unknown or changed campaign stage: " + item.title)
        tid = by_title[item.title]
        if tid in found:
            raise ValueError("Duplicate stage: " + tid)
        found[tid] = rid
    if found and len(found) != len(ts):
        raise ValueError("Partially registered campaign; reconcile, do not renumber")
    return found

def expected_resources(t):
    return [] if t["resources"] == ["offline"] else t["resources"]

def verify(plan, ts, mapping):
    if list(plan)[-1] != "R32":
        raise ValueError("R32 must remain the final brief")
    for t in ts:
        p = plan[mapping[t["id"]]]
        if (p.owner, p.size, p.title, p.resources, p.needs, p.helpful) != (
            t["owner"], t["size"], title(t), expected_resources(t),
            [mapping[x] for x in t["requires"]],
            [mapping[x] for x in t["helpful"]],
        ):
            raise ValueError("Registered scope mismatch: " + t["id"])

def make_candidate(source):
    ts = tasks()
    original = read_plan(source)
    raw = source.read_bytes()
    text = raw.decode("utf-8")
    mapping = stage_map(original, ts)
    if mapping:
        verify(original, ts, mapping)
        return raw, original, mapping
    if list(original)[-1] != "R32":
        raise ValueError("Expected R32 as final existing brief")
    first = max(int(r[1:]) for r in original) + 1
    mapping = {t["id"]: f"R{first+i}" for i, t in enumerate(ts)}
    sections = []
    for t in ts:
        lines = [f"## {mapping[t['id']]} | {t['owner']} | {t['size']} | {title(t)}", ""]
        if t["requires"]:
            lines += ["Requires " + " ".join(mapping[x] for x in t["requires"]), ""]
        if t["helpful"]:
            lines += ["Helpful " + " ".join(mapping[x] for x in t["helpful"]), ""]
        lines += [
            "Resources " + " ".join(t["resources"]), "",
            "Read the [campaign](../../contract-design/README.md), "
            "[workflow](../../contract-design/WORKFLOW.md), "
            "[plan](../../contract-design/PLAN.md) and the matching rounds.json entry.", "",
            t["brief"], "",
            "Deliver under labs/contract-design/" + t["artifact"] +
            ": " + ", ".join(t["files"]) + " and handoff.json. "
            "Follow the accepted predecessor pins and stage-specific gate. "
            "Do not start a later stage yourself. Physical work, if applicable, "
            "needs separate equipment authorization.", "",
        ]
        sections.append("\n".join(lines))
    marker = re.search(r"(?m)^## R32 \|", text)
    if not marker:
        raise ValueError("Missing R32 marker")
    candidate = (text[:marker.start()] + "\n".join(sections) + "\n" +
                 text[marker.start():]).encode("utf-8")
    with tempfile.TemporaryDirectory() as td:
        tmp = Path(td) / "PLAN.md"
        tmp.write_bytes(candidate)
        parsed = read_plan(tmp)
        verify(parsed, ts, mapping)
        if any(parsed[k] != p for k, p in original.items()):
            raise ValueError("Existing brief changed")
    return candidate, parsed, mapping

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--plan", type=Path, default=ROUND_DIR / "PLAN.md")
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    source_digest = digest(args.plan.read_bytes())
    candidate, parsed, mapping = make_candidate(args.plan)
    if digest(args.plan.read_bytes()) != source_digest:
        raise SystemExit("Source plan changed during preview; retry")
    args.output.mkdir(parents=True, exist_ok=True)
    # Never overwrite an existing preview, the live plan or a symlink.
    names = ("PLAN.md", "MAP.md", "registration.json")
    if any((args.output / name).exists() or (args.output / name).is_symlink()
           for name in names):
        raise SystemExit("Choose an empty output directory")
    if args.output.resolve() == args.plan.parent.resolve():
        raise SystemExit("Output must not be the live round directory")
    stream = io.StringIO()
    with contextlib.redirect_stdout(stream):
        dependency_map(parsed)
    (args.output / "PLAN.md").write_bytes(candidate)
    (args.output / "MAP.md").write_text(stream.getvalue())
    (args.output / "registration.json").write_text(json.dumps({
        "source_plan_sha256": source_digest,
        "candidate_plan_sha256": digest(candidate),
        "mapping": mapping,
        "status": "preview only; no live changes or authorizations",
    }, indent=2) + "\n")
    print(f"Preview: {len(mapping)} assignments; {len(parsed)} total rounds. No live changes.")

if __name__ == "__main__":
    main()
