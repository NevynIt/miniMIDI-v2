"""One attended, silent take. Run explicitly, never at boot. No audio backend."""

import datetime
import hashlib
import json
import os
import struct
import subprocess
import sys
import time

import board as b

RESULTS = b.BUILD


def reference(width, count):
    """Render the whole score. Hash through count, including the silent lead-in."""
    ref = subprocess.check_output([b.BUILD / "reference", str(width)])
    b.check(len(ref) == 3300 * 64 and not any(ref[: 600 * 64]), "reference")
    digest = 2166136261
    for (x,) in struct.iter_unpack("<H", ref[: count * 64]):
        digest = ((digest ^ x) * 16777619) & 0xFFFFFFFF
    return ref[600 * 64 : count * 64], f"{digest:08x}"


def validate(record, timings, pcm=None):
    """Compare directly when attached. Offline, verify the recorded capture digest."""

    width, count = int(record["width"]), int(record["slots"])
    b.check(6 <= width <= 16 and 600 < count <= 3300, "invalid width or length")
    b.check(
        abs(int(record["khz"]) * 1000 - int(record["hz"])) < 250000, "clock measurement"
    )
    expected, digest = reference(width, count)
    if pcm is not None:
        b.check(pcm == expected, "capture differs from direct render")
    else:
        b.check(
            hashlib.sha256(expected).hexdigest() == record["sha256"]
            and record["differences"] == "0",
            "recorded capture digest",
        )
    b.check(digest == record["hash"], "full rolling trace mismatch")
    samples = [v for (v,) in struct.iter_unpack("<h", expected)]
    b.check(
        max(map(abs, samples)) == int(record["peak"]) and record["clips"] == "0",
        "peak or clipping",
    )
    b.check(int(record["first"]) == 19297, "wrong attack")
    b.check(int(record["voices"]) == width * 3, "peak")
    if count == 3300:
        b.check(
            record["active"] == "0"
            and record["stolen"] == "2"
            and record["ignored"] == "1",
            "ownership",
        )
    blocks = list(struct.iter_unpack("<HHHH", timings))
    work, lag, synth, mixer = zip(*blocks)
    b.check(len(blocks) == count and all(x > 0 for x in work), "timing length")
    for key, value in {
        "work": max(work),
        "worst": max(cost + delay for cost, delay in zip(work, lag)),
        "total": sum(work),
        "slow": sum(x > 666 for x in work),
        "synth": max(synth),
        "render": sum(synth),
        "mix": max(mixer),
        "mixing": sum(mixer),
    }.items():
        b.check(int(record[key]) == value, key + " telemetry")
    return {
        "sha256": hashlib.sha256(expected if pcm is None else pcm).hexdigest(),
        "differences": 0,
        "measuredSamples": len(samples),
        "p99": sorted(work)[(99 * count - 1) // 100],
        "peakSlot": work.index(max(work)),
        "maxLag": max(lag),
        "firstSlow": next((k for k, x in enumerate(work) if x > 666), -1),
    }


def binary(port, cmd, length):
    b.guard()
    port.write((cmd + "\n").encode())
    data = bytearray()
    until = time.monotonic() + 5
    while len(data) < length and time.monotonic() < until:
        b.guard()
        data.extend(port.read(min(8192, length - len(data))))
    b.check(len(data) == length, f"{cmd} timeout {len(data)}/{length}")
    return data


def take(port, name, mhz, voices, abort=False):
    b.guard()
    b.check(mhz in (120, 150) and voices in range(18, 49, 3), "out of range")
    when = datetime.datetime.now(datetime.UTC)
    port.write(f"RUN {mhz} {voices}\n".encode())
    line = b""
    until = time.monotonic() + 5
    stopping = False
    while time.monotonic() < until:
        if not stopping and (
            b.STOP.exists()
            or abort
            or time.time() > float(os.environ.get("R33_CUTOFF", "inf")) - 60
        ):
            port.write(b"STOP\n")
            stopping = True
        line += port.readline()
        if line.endswith(b"\n"):
            break
    text = line.decode().strip()
    print(text, flush=True)
    b.check(text.startswith("R33 end="), "missing result")
    record = dict(pair.split("=") for pair in text.split()[1:])
    if stopping:
        b.check(record["end"] == "aborted", "stop did not abort")
        return
    b.check(
        record["end"] in ("complete", "overrun")
        and int(record["width"]) * 3 == voices
        and int(record["hz"]) == mhz * 1000000,
        "bad run status",
    )
    count = int(record["slots"])
    b.check(600 < count <= 3300, "invalid length")
    timings = binary(port, "TIMING", count * 8)
    pcm = binary(port, "CAPTURE", (count - 600) * 64)
    proof = validate(record, timings, pcm)
    stamp = when.strftime("%Y%m%dT%H%M%SZ")
    result = dict(time=stamp, image=name, **record, **proof)
    print(proof, flush=True)
    with (RESULTS / "runs.jsonl").open("a") as f:
        print(json.dumps(result, separators=(",", ":")), file=f)
    # Keep only timing arrays in the ignored build directory. Discard sample bytes.
    (b.BUILD / (stamp + ".timing")).write_bytes(timings)


def keep(port, name):
    b.info(port, name)
    b.guard()
    b.check(b.request(port, "KEEP") == "R33 KEEP", "missing confirmation")
    b.check("confirmed=1" in b.info(port, name), "watchdog confirmation")


if __name__ == "__main__":
    name = sys.argv[1]
    b.check(name in ("ram33", "fm33"), "image")
    with b.lock():
        b.guard()
        if name == "ram33":
            b.ram(name)
        with b.connect() as port:
            try:
                keep(port, name)
                take(
                    port,
                    name,
                    int(sys.argv[2]),
                    int(sys.argv[3]),
                    sys.argv[4:] == ["abort"],
                )
                b.info(port, name)
            finally:
                if name == "ram33":
                    b.to_rom(port)
