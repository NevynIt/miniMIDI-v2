#!/usr/bin/env python3
"""Stage PCM1's reviewed TinyUSB diff in a new private scratch tree."""
import argparse
import hashlib
import io
import json
import os
from pathlib import Path, PurePosixPath
import re
import subprocess
import sys
import tarfile
import tempfile

RELEASE_SHA = "e908a0de85089ecb7feee028d49c72f205284f59568f5c9b5aecc8b9d65714b3"


def require(ok, why):
    if not ok:
        raise ValueError(why)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def run(cwd, args, data=None):
    r = subprocess.run(args, cwd=cwd, input=data, capture_output=True)
    require(r.returncode == 0, f"{' '.join(args)}: {r.stderr.decode(errors='replace').strip()}")
    return r.stdout, r.stderr


def git(cwd, *args):
    return run(cwd, ["git", "--no-optional-locks", *args])[0]


def check_frozen_contract(share):
    data = (share / "architect/T034-release.json").read_bytes()
    require(sha(data) == RELEASE_SHA, "T034 release digest mismatch")
    pins = json.loads(data)
    for name, digest in pins["sha256"].items():
        require(Path(name).name == name, f"invalid contract member {name}")
        require(sha((share / "architect" / name).read_bytes()) == digest, f"contract drift: {name}")
    require(sha((share / pins["native_source_excerpts"]).read_bytes()) == pins["native_source_excerptsSHA256"],
            "pinned source excerpt drift")
    return data, pins


def tuple_field(spec):
    path, sep, values = spec.partition("=")
    fields = values.split(",")
    p = PurePosixPath(path)
    require(sep and str(p) == path and path.startswith("src/") and ".." not in p.parts
            and re.fullmatch(r"[a-zA-Z0-9._/-]+", path), f"invalid path in --file: {spec}")
    require(len(fields) == 3 and re.fullmatch(r"[a-f0-9]{40}", fields[0]) and
            all(re.fullmatch(r"[a-f0-9]{64}", x) for x in fields[1:]),
            f"expected path=git-blob,base-sha256,derived-sha256: {spec}")
    return path, dict(zip(("gitBlob", "baseSHA256", "derivedSHA256"), fields))


def prepare(args):
    scratch = Path(os.environ["TMPDIR"]).resolve(strict=True)
    job = args.job.resolve(strict=True)
    require(job.is_dir() and scratch in job.parents, "JOB must be a private subdirectory of seat TMPDIR")
    final = job / "tinyusb-pcm1"
    require(not os.path.lexists(final), f"{final} already exists; use fresh scratch")
    share = Path(os.environ["TINYRIG_SHARED"])
    manifest, pins = check_frozen_contract(share)
    diff = args.patch.read_bytes()
    require(sha(diff) == args.patch_sha256, "Device patch SHA mismatch")
    files = dict(tuple_field(spec) for spec in args.file)
    require(len(files) == len(args.file), "duplicate --file path")

    sdk = Path(os.environ["TINYRIG_TOOLCHAINS"], "o001-rp2040-sdk-2.2.0", "pico-sdk").resolve(strict=True)
    tiny = sdk / "lib/tinyusb"
    def stock_clean():
        require(git(sdk, "rev-parse", "HEAD").decode().strip() == pins["sdk"], "SDK pin drift")
        require(git(tiny, "rev-parse", "HEAD").decode().strip() == pins["tinyusb"], "TinyUSB pin drift")
        link = f'160000 commit {pins["tinyusb"]}\tlib/tinyusb'
        require(git(sdk, "ls-tree", "HEAD", "lib/tinyusb").decode().strip() == link, "TinyUSB gitlink drift")
        for root in (sdk, tiny):
            require(not git(root, "status", "--porcelain", "--untracked-files=all", "--ignore-submodules=none"),
                    f"installed tree not clean: {root}")

    stock_clean()
    base = {}
    for path, want in files.items():
        row = git(tiny, "ls-tree", pins["tinyusb"], "--", path).decode().strip()
        require(row in (f'100644 blob {want["gitBlob"]}\t{path}', f'100755 blob {want["gitBlob"]}\t{path}'),
                f"base blob/mode drift: {path}")
        content = git(tiny, "show", f'{pins["tinyusb"]}:{path}')
        require(sha(content) == want["baseSHA256"] and (tiny / path).read_bytes() == content,
                f"base bytes drift: {path}")
        base[path] = content

    with tempfile.TemporaryDirectory(dir=job, prefix="t039-export.") as tmp:
        overlay = Path(tmp, "overlay")
        overlay.mkdir()
        archive = git(tiny, "archive", "--format=tar", pins["tinyusb"])
        with tarfile.open(fileobj=io.BytesIO(archive), mode="r:") as tar:
            tar.extractall(overlay, filter="data")
        require(not run(overlay, ["git", "apply", "--summary", "-"], diff)[0],
                "patch creates/deletes/renames a file or changes its mode")
        raw, _ = run(overlay, ["git", "apply", "--numstat", "-z", "-"], diff)
        rows = [row.split(b"\t", 2) for row in raw.rstrip(b"\0").split(b"\0")]
        require(len(rows) == len(files) and all(len(r) == 3 and r[0].isdigit() and r[1].isdigit() for r in rows),
                "patch does not contain one text hunk set per mapped path")
        require({r[2].decode() for r in rows} == set(files), "patch path set differs from Device map")
        for path, content in base.items():
            f = overlay / path
            require(not f.is_symlink() and f.read_bytes() == content, f"exported base drift: {path}")
        phases = []
        for flags in (["--check"], []):
            out, err = run(overlay, ["git", "apply", "--verbose", *flags, "-"], diff)
            log = (out + err).decode(errors="replace").strip()
            require(not re.search(r"offset|fuzz|fail|skipp", log, re.I), f"non-exact application: {log}")
            phases.append(log)
        for path, want in files.items():
            require(sha((overlay / path).read_bytes()) == want["derivedSHA256"], f"derived SHA drift: {path}")
        stock_clean()
        receipts = overlay / "t039-provenance"
        receipts.mkdir()
        (receipts / "T034-release.json").write_bytes(manifest)
        (receipts / "device.patch").write_bytes(diff)
        for path, content in base.items():
            f = receipts / "base" / path
            f.parent.mkdir(parents=True, exist_ok=True)
            f.write_bytes(content)
        receipt = {"release": pins["release"], "releaseSHA256": RELEASE_SHA, "sdkPath": str(sdk),
                   "sdk": pins["sdk"], "tinyusb": pins["tinyusb"], "overlayPath": str(final),
                   "patchSHA256": args.patch_sha256, "files": files, "gitApply": phases}
        result = json.dumps(receipt, indent=2)
        (receipts / "receipt.json").write_text(result + "\n")
        overlay.rename(final)
    print(result)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("job", type=Path)
    p.add_argument("--patch", type=Path, required=True, help="frozen Device-owned unified diff")
    p.add_argument("--patch-sha256", required=True, help="from immutable Device/Integration receipt")
    p.add_argument("--file", action="append", required=True,
                   help="one per touched path: src/...=git-blob,base-sha256,derived-sha256")
    try:
        prepare(p.parse_args())
    except (OSError, KeyError, ValueError, tarfile.TarError) as error:
        print(f"T039 STOP: {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
