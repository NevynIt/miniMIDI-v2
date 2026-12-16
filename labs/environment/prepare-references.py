#!/usr/bin/env python3
"""Host-side anonymous snapshots. Never mount host home or credentials."""
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

root = Path(__file__).resolve().parent
state = root / ".state" / "references"
state.mkdir(parents=True, exist_ok=True)
env = dict(os.environ, GIT_TERMINAL_PROMPT="0", GIT_CONFIG_NOSYSTEM="1",
           GIT_CONFIG_GLOBAL=os.devnull, GIT_ASKPASS="false")
for key in list(env):
    if key.startswith("GIT_CONFIG_") and key not in ("GIT_CONFIG_GLOBAL", "GIT_CONFIG_NOSYSTEM"):
        env.pop(key)
def git(*args):
    return subprocess.check_output(["git", "-c", "credential.helper=", *args], env=env, text=True).strip()
for ref in json.loads((root / "repositories.json").read_text())["references"]:
    name, url, revision = (ref[k] for k in ("name", "url", "ref"))
    if not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9_-]*", name) or not re.fullmatch(r"https://github\.com/[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+\.git", url):
        raise SystemExit("References must use a simple name and public GitHub HTTPS URL")
    dest = state / name
    if dest.exists():
        if dest.is_symlink() or not (dest / ".git").is_dir():
            raise SystemExit(f"Unexpected reference path: {dest}")
        print(f"Keep existing {name}: {git('-C', str(dest), 'rev-parse', 'HEAD')}")
        continue
    with tempfile.TemporaryDirectory(dir=state) as tmp:
        clone = Path(tmp) / "repo"
        git("clone", "--no-checkout", url, str(clone))
        git("-C", str(clone), "checkout", "--detach", revision)
        clone.rename(dest)
    print(f"Prepared {name}: {git('-C', str(dest), 'rev-parse', 'HEAD')}")
