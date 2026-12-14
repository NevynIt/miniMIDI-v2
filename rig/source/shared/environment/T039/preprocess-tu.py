#!/usr/bin/env python3
"""Replay selected T039 native compile database entries as preprocessing only."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import sys
import tempfile


def private(path, root, exists):
    p = path.resolve(strict=exists)
    if root not in p.parents:
        raise ValueError(f"not inside seat TMPDIR: {p}")
    return p


def replay(row):
    args = row.get("arguments") or shlex.split(row["command"])
    gcc = shutil.which("arm-none-eabi-gcc")
    if not gcc or Path(args[0]).resolve(strict=True) != Path(gcc).resolve(strict=True):
        raise ValueError("use a direct pinned arm-none-eabi-gcc command, not a wrapper")
    keep = [args[0]]
    paired = ("-o", "-MF", "-MT", "-MQ")
    i = 1
    while i < len(args):
        a = args[i]
        if a in paired:
            i += 2
            continue
        if a in ("-c", "-MD", "-MMD", "-MP"):
            i += 1
            continue
        if a.startswith(("@", "-save-temps", "-Wp,", "-MJ", "-M", "-o")):
            raise ValueError(f"unsupported compiler option in replay: {a}")
        keep.append(a)
        i += 1
    return keep


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("database", type=Path)
    p.add_argument("output", type=Path, help="new directory in seat scratch")
    p.add_argument("sources", type=Path, nargs="+", help="exact source paths from standalone native image")
    args = p.parse_args()
    try:
        root = Path(os.environ["TMPDIR"]).resolve(strict=True)
        db = private(args.database, root, True)
        output = private(args.output, root, False)
        if os.path.lexists(output):
            raise ValueError("output must be new")
        rows = json.loads(db.read_text())
        with tempfile.TemporaryDirectory(dir=output.parent, prefix="t039-cpp.") as tmp:
            stage = Path(tmp, "cpp")
            stage.mkdir()
            for index, src in enumerate(args.sources):
                path = private(src, root, True)
                matches = [r for r in rows if (Path(r["directory"]) / r["file"]).resolve() == path]
                if len(matches) != 1:
                    raise ValueError(f"expected exactly one native compile command for {path}")
                r = matches[0]
                cwd = private(Path(r["directory"]), root, True)
                argv = replay(r)
                name = f"{index:02d}-{path.name}"
                source_hash = hashlib.sha256(path.read_bytes()).hexdigest()
                (stage / (name + ".json")).write_text(json.dumps(
                    {"source": str(path), "sha256": source_hash, "compile": r, "replayBase": argv},
                    indent=2) + "\n")
                for suffix, flags in ((".macros", ["-dM"]), (".i", ["-dD", "-H"])):
                    proc = subprocess.run([*argv, "-E", *flags], cwd=cwd, capture_output=True)
                    if proc.returncode:
                        raise ValueError(proc.stderr.decode(errors="replace").strip())
                    (stage / (name + suffix)).write_bytes(proc.stdout)
                    (stage / (name + suffix + ".stderr")).write_bytes(proc.stderr)
            stage.rename(output)
    except (OSError, KeyError, ValueError) as error:
        print(f"T039 STOP: {error}", file=sys.stderr)
        return 1
    print(output)
    return 0


if __name__ == "__main__":
    sys.exit(main())
