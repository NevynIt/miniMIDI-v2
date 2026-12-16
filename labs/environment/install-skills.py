#!/usr/bin/env python3
"""Install selected Agent Skills as the container's agent user."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

SOURCES = [
    ("mattpocock/skills", "0cf239c83ccd814b53e8d526dd7bef0e9a49aca3", [
        "skills/productivity/grill-me",
        "skills/engineering/grill-with-docs",
        "skills/engineering/diagnosing-bugs",
        "skills/engineering/codebase-design",
        "skills/engineering/research",
        "skills/productivity/handoff",
        "skills/engineering/retro",
        "skills/productivity/teach",
        "skills/productivity/grilling",
        "skills/engineering/domain-modeling",
        "skills/productivity/writing-for-agents",
    ]),
    ("nicobailon/visual-explainer", "916b21212eac7ed002d00ef5dd12695099775521",
     ["plugins/visual-explainer"]),
    ("DietrichGebert/ponytail", "c01848810e995f356b91dfcf5d1d24fa8c5dda67",
     ["skills/ponytail"]),
    ("openai/skills", "49f948faa9258a0c61caceaf225e179651397431",
     ["skills/.curated/playwright-interactive"]),
    ("cursor/plugins", "ddb8f8d2a0ba1b73f23431b5f03c80a3dfc6a108", [
        "pstack/skills/sharpen",
        "pstack/skills/why",
        "pstack/skills/benchmark-checklist",
        "pstack/skills/ketchup",
        "pstack/skills/principle-never-block-on-the-human",
        "pstack/skills/principle-outcome-oriented-execution",
        "pstack/skills/principle-prove-it-works",
        "pstack/skills/principle-separate-before-serializing-shared-state",
        "pstack/skills/bro",  # ketchup's voice reference
    ]),
]
DEST = Path.home() / ".agents" / "skills"

def run(*args, **kwargs):
    return subprocess.run(args, check=True, text=True, **kwargs)

def install():
    DEST.mkdir(parents=True, exist_ok=True)
    env = dict(os.environ, GIT_TERMINAL_PROMPT="0", GIT_CONFIG_GLOBAL=os.devnull,
               GIT_CONFIG_NOSYSTEM="1", GIT_ASKPASS="false")
    for repo, revision, paths in SOURCES:
        missing = []
        for path in paths:
            dest = DEST / Path(path).name
            if os.path.lexists(dest):
                if not (dest / "SKILL.md").is_file():
                    raise RuntimeError(f"Existing {dest} is not a valid skill; leaving untouched")
                print(f"Keep existing {dest.name} (not overwritten)", flush=True)
            else:
                missing.append(path)
        if not missing:
            continue
        with tempfile.TemporaryDirectory(prefix="minimidi-skills-") as directory:
            checkout = Path(directory)
            def git(*args, **kwargs):
                return run("git", "-C", directory, "-c", "credential.helper=",
                           "-c", "core.hooksPath=/dev/null", *args, env=env, **kwargs)
            git("init", "-q")
            git("fetch", "--depth=1", "--no-tags",
                "https://github.com/" + repo + ".git", revision)
            if git("rev-parse", "FETCH_HEAD", capture_output=True).stdout.strip() != revision:
                raise RuntimeError("Unexpected upstream revision")
            git("checkout", "FETCH_HEAD", "--", *missing)
            license_text = None
            for filename in ("LICENSE", "LICENSE.md", "LICENSE.txt"):
                result = subprocess.run(["git", "-C", directory, "show", f"FETCH_HEAD:{filename}"],
                                        text=True, capture_output=True, env=env)
                if result.returncode == 0:
                    license_text = result.stdout
                    break
            for path in missing:
                src = checkout / path
                if not (src / "SKILL.md").is_file() or src.is_symlink():
                    raise RuntimeError(f"Missing skill definition: {path}")
                if any(p.is_symlink() for p in src.rglob("*")):
                    raise RuntimeError(f"Unexpected symlink in upstream skill: {path}")
                dest = DEST / src.name
                with tempfile.TemporaryDirectory(prefix=".install-", dir=DEST) as staging:
                    ready = Path(staging) / src.name
                    shutil.copytree(src, ready)
                    # Preserve PStack's upstream explicit-invocation policy in Codex.
                    # Its disable-model-invocation field is from another harness.
                    if repo == "cursor/plugins":
                        metadata = ready / "agents" / "openai.yaml"
                        if not metadata.exists():
                            metadata.parent.mkdir(exist_ok=True)
                            metadata.write_text("policy:\n  allow_implicit_invocation: false\n")
                    (ready / ".minimidi-source.json").write_text(json.dumps({
                        "repository": repo, "revision": revision, "path": path
                    }, indent=2) + "\n")
                    if license_text:
                        (ready / "UPSTREAM-LICENSE.txt").write_text(license_text)
                    if os.path.lexists(dest):
                        continue
                    ready.rename(dest)
                print(f"Installed {src.name} @ {revision[:8]}", flush=True)

def browser_support():
    # Reuse the image's Playwright core for the visual explainer's ESM imports.
    try:
        package = run("node", "-p",
                      "require.resolve('playwright-core/package.json', {paths:[require('path').dirname(require.resolve('playwright/package.json'))]})",
                      capture_output=True).stdout.strip()
        modules = DEST / "visual-explainer" / "node_modules"
        modules.mkdir(exist_ok=True)
        link = modules / "playwright-core"
        if not os.path.lexists(link):
            link.symlink_to(Path(package).parent, target_is_directory=True)
    except (OSError, subprocess.CalledProcessError) as exc:
        print(f"Visual Explainer browser dependency not linked: {exc}")
    # Enable the REPL only when supported by the installed Codex CLI.
    try:
        features = run("codex", "features", "list", capture_output=True).stdout
        line = next((line for line in features.splitlines()
                     if line.split() and line.split()[0] == "js_repl"), "")
        if line and line.split()[-1].lower() == "false":
            run("codex", "features", "enable", "js_repl")
        elif not line:
            print("This Codex does not list js_repl; use regular Playwright scripts if needed.")
    except (OSError, subprocess.CalledProcessError) as exc:
        print(f"Could not configure js_repl automatically: {exc}")

if __name__ == "__main__":
    install()
    browser_support()
    print("Skills available in new Codex sessions:", DEST)
