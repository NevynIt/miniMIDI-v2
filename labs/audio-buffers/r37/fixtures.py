"""Reproduce the upstream digital captures and extract R29's sparse traffic."""

from pathlib import Path
import hashlib
import json
import struct
import subprocess

lab = Path(__file__).resolve().parents[1]
out = lab / "build/r37"


def digest(data):
    return hashlib.sha256(data).hexdigest()


def extract():
    concert = json.loads(
        (lab.parent / "usb-descriptors/r29/results/take.json").read_text()
    )
    fx = concert["stats"][2]
    args = [str(x) for x in [concert["seconds"], fx["edit"], fx["undo"]]]
    raw = out / "afterglow.raw"
    subprocess.run([out / "upstream/concert/hub_program", *args, raw], check=True)
    assert (
        raw.stat().st_size == 180000 * 72
        and digest(raw.read_bytes()) == concert["takeSha256"]
    )
    raw.unlink()
    clean = subprocess.check_output([out / "switchback", "2"])
    takes = json.loads((lab / "docs/results/r02.json").read_text())["takes"]
    matched = [x for x in takes if x["metrics"]["lead"] == 2]
    assert len(matched) == 7 and all(x["pcm_sha256"] == digest(clean) for x in matched)
    (out / "clean.raw").write_bytes(clean)
    subprocess.run(
        ["python3", "-B", "verify.py"],
        cwd=lab.parent / "stack-boot/r23",
        input=clean,
        check=True,
    )
    source = subprocess.check_output([out / "upstream/traffic"])
    assert len(source) == 7500 * 2048
    # The full A and B wire images are independent host references. The YDs
    # only receive a table of A's events and control changes.
    (out / "source.bin").write_bytes(source)
    changes = []
    prior = None
    for k in range(7500):
        w = struct.unpack_from("<256I", source, k * 2048)
        controls = [w[j * 8] >> 16 for j in (23, 24, 25, 29)]
        count = (w[0] & 255) // 4
        events = [
            [
                w[(3 + i * 2) * 8] & 255,
                (w[(4 + i * 2) * 8] >> 8) & 255,
                w[(4 + i * 2) * 8] & 255,
            ]
            for i in range(count)
        ]
        if controls != prior or count:
            changes.append([k, controls, events])
        prior = controls
    assert len(changes) == 89 and sum(len(r[2]) for r in changes) == 175
    with (out / "changes.inc").open("w") as f:
        for k, ctrl, events in changes:
            notes = ",".join("{3,%u,%u,%u}" % tuple(e) for e in events)
            f.write(
                "{%u,{%s},{{%s},%u}},\n"
                % (k, ",".join(map(str, ctrl)), notes, len(events))
            )
    print(
        "R02 all seven +2 takes, R23 recovery, complete R29 take verified. 175 concert events."
    )


if __name__ == "__main__":
    extract()
