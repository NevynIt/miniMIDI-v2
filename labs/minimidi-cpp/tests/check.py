"""Replay the approved imports and exercise both package layouts."""
import hashlib
import json
import os
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
pins = json.loads((root / "provenance.json").read_text())
headers = root / "include/minimidi"
if set(pins) != set("D01 D02 D03R D04R D05 D06 D07 D08 D09 D10 D11 D12".split()):
    raise SystemExit("Unexpected contract set")

includes = []
for revision, pin in pins.items():
    original = subprocess.check_output(
        ["git", "show", pin["commit"] + ":" + pin["source"]], cwd=root)
    if hashlib.sha256(original).hexdigest() != pin["sha256"]:
        raise SystemExit(f"{revision} digest mismatch")
    expected = original
    for dep, entry in pins.items():
        expected = expected.replace(
            f'#include "../../{dep}/final/contract.hpp"'.encode(),
            f'#include <minimidi/{entry["header"]}>'.encode())
    actual = (headers / pin["header"]).read_bytes()
    if revision == "D01":
        # Undo only standalone documentation lines and the three expanded
        # multi-declarations. Reject continuations before stripping comments.
        if b"\\\n" in actual or b"\r" in actual:
            raise SystemExit("Unexpected line splice in D01")
        # D01's standalone notes are now incorporated into the API comments.
        expected = b"".join(line for line in expected.splitlines(True)
                            if not line.lstrip(b" ").startswith(b"// "))
        actual = b"".join(line for line in actual.splitlines(True)
                          if not line.lstrip(b" ").startswith(b"///"))
        actual = actual.replace(b"Slots,\n        future", b"Slots, future")
        for first in (b"struct Ticket {", b"struct Transfer {"):
            start = actual.index(first)
            end = actual.index(b"};", start)
            actual = actual[:start] + b" ".join(
                line.strip() for line in actual[start:end].splitlines()) + actual[end:]
    if expected != actual:
        raise SystemExit(f"{revision} differs beyond include rewrites")
    includes.append(f'#include <minimidi/{pin["header"]}>\n')

umbrella = "#include <minimidi/minimidi.hpp>\n"
if (headers / "minimidi.hpp").read_text() != "#pragma once\n" + "".join(includes):
    raise SystemExit("Unexpected umbrella contents")


def run(*args, **kwargs):
    subprocess.run(args, check=True, **kwargs)


with tempfile.TemporaryDirectory(dir=root) as temp:
    work = Path(temp)
    build = work / "build"
    run("cmake", "-S", root, "-B", build)
    run("cmake", "--install", build, "--prefix", work / "install")
    run("cmake", "--build", build, "--target", "package")
    run("cmake", "-E", "tar", "xzf", build / "miniMIDI.tar.gz", cwd=work)
    for prefix in [work / "install", work / "miniMIDI"]:
        for source in includes + [umbrella, "".join(reversed(includes)) + umbrella]:
            run(os.getenv("CXX", "c++"), "-std=c++17", "-pedantic-errors",
                "-I", prefix / "include", "-x", "c++", "-fsyntax-only", "-",
                input=source.encode(), cwd=work)
        app = work / (prefix.name + "-app")
        run("cmake", "-S", prefix / "share/miniMIDI/starter", "-B", app,
            f"-DminiMIDI_DIR={prefix}/lib/cmake/miniMIDI")
        run("cmake", "--build", app)
        run(app / "first_block")
