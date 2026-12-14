#!/usr/bin/env python3
"""Stage exact T023 TinyUSB in a seat's private scratch; never patch the SDK."""
import argparse
import hashlib
import io
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tarfile
import tempfile

MANIFEST_SHA = "297487434b3a7eb04b846f478d45cd0a6c3ec17939ae490d5eb1053af37e36a8"
USBD = "src/device/usbd.c"


def require(ok, reason):
    if not ok:
        raise ValueError(reason)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def git(directory, *args):
    result = subprocess.run(["git", "--no-optional-locks", "-C", str(directory), *args],
                            stdout=subprocess.PIPE, stderr=subprocess.PIPE, check=False)
    require(result.returncode == 0, f"git {' '.join(args)}: {result.stderr.decode(errors='replace')}")
    return result.stdout


def check_pins(sdk, tiny, pins):
    require(git(sdk, "rev-parse", "HEAD").decode().strip() == pins["sdk"], "SDK pin drift")
    gitlink = f'160000 commit {pins["tinyusb"]}\tlib/tinyusb'
    require(git(sdk, "ls-tree", "HEAD", "lib/tinyusb").decode().strip() == gitlink, "SDK TinyUSB gitlink drift")
    require(git(tiny, "rev-parse", "HEAD").decode().strip() == pins["tinyusb"], "TinyUSB HEAD drift")
    for tree in (sdk, tiny):
        require(not git(tree, "status", "--porcelain", "--untracked-files=all", "--ignore-submodules=none"),
                f"installed worktree dirty: {tree}")
    rev = f'{pins["tinyusb"]}:{USBD}'
    require(git(tiny, "rev-parse", rev).decode().strip() == pins["baseUsbdGitBlob"], "base Git blob drift")
    base = git(tiny, "show", rev)
    require(sha(base) == pins["baseUsbdSHA256"] and (tiny / USBD).read_bytes() == base,
            "base usbd.c hash/worktree drift")
    return base


def apply(root, diff, *flags):
    p = subprocess.run(["git", "apply", "--verbose", *flags, "-"], input=diff,
                       cwd=root, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    receipt = (p.stdout + p.stderr).decode(errors="replace")
    require(p.returncode == 0 and not re.search(r"offset|fuzz|fail|skipp", receipt, re.I),
            f"plain git apply rejected exact overlay: {receipt}")
    return receipt.strip()


def prepare(job):
    scratch = Path(os.environ["TMPDIR"]).resolve(strict=True)
    job = job.resolve(strict=True)
    require(job.is_dir() and scratch in job.parents, "JOB must be a private subdirectory of seat TMPDIR")
    final = job / "tinyusb-t023"
    require(not os.path.lexists(final), f"{final} already exists; use fresh scratch")

    share = Path(os.environ["TINYRIG_SHARED"], "architect")
    manifest = (share / "T023-release.json").read_bytes()
    require(sha(manifest) == MANIFEST_SHA, "T023 release manifest hash drift")
    pins = json.loads(manifest)
    require(pins["release"] == "O001-T023-v1", "release identity drift")
    canonical = {}
    for name, digest in pins["sha256"].items():
        require(Path(name).name == name, f"unexpected release path: {name}")
        canonical[name] = (share / name).read_bytes()
        require(sha(canonical[name]) == digest, f"release part hash drift: {name}")
    diff = canonical["T023-reset.patch"]
    paths = [line for line in diff.splitlines() if line.startswith((b"--- ", b"+++ "))]
    require(paths == [b"--- a/src/device/usbd.c", b"+++ b/src/device/usbd.c"], "unexpected patch scope")

    sdk = Path(os.environ["TINYRIG_TOOLCHAINS"], "o001-rp2040-sdk-2.2.0", "pico-sdk").resolve(strict=True)
    tiny = sdk / "lib/tinyusb"
    base = check_pins(sdk, tiny, pins)
    with tempfile.TemporaryDirectory(dir=job, prefix="t028-export.") as tmp:
        overlay = Path(tmp, "overlay")
        overlay.mkdir()
        archive = git(tiny, "archive", "--format=tar", pins["tinyusb"])
        with tarfile.open(fileobj=io.BytesIO(archive), mode="r:") as tar:
            tar.extractall(overlay, filter="data")
        require((overlay / USBD).read_bytes() == base, "exported usbd.c preimage mismatch")
        check = apply(overlay, diff, "--check")
        applied = apply(overlay, diff)
        require(sha((overlay / USBD).read_bytes()) == pins["derivedUsbdSHA256"], "derived usbd.c hash drift")
        require(check_pins(sdk, tiny, pins) == base, "installed source changed")

        metadata = overlay / "t028-provenance"
        metadata.mkdir()
        (metadata / "T023-release.json").write_bytes(manifest)
        (metadata / "T023-reset.patch").write_bytes(diff)
        (metadata / "base-usbd.c").write_bytes(base)
        receipt = {"release": pins["release"], "releaseSHA256": MANIFEST_SHA,
                   "sdkPath": str(sdk), "sdk": pins["sdk"], "tinyusb": pins["tinyusb"],
                   "baseUsbdGitBlob": pins["baseUsbdGitBlob"], "baseUsbdSHA256": pins["baseUsbdSHA256"],
                   "patchSHA256": pins["sha256"]["T023-reset.patch"],
                   "derivedUsbdSHA256": pins["derivedUsbdSHA256"], "overlayPath": str(final),
                   "gitApplyCheck": check, "gitApply": applied}
        payload = json.dumps(receipt, indent=2)
        (metadata / "receipt.json").write_text(payload + "\n")
        overlay.rename(final)
    print(payload)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("job", type=Path, help="existing private child directory of TMPDIR")
    args = parser.parse_args()
    try:
        prepare(args.job)
    except (OSError, KeyError, ValueError, tarfile.TarError) as error:
        print(f"T028 STOP: {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
