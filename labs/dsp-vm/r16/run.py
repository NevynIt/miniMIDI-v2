"""One finite R16 take per explicit invocation, no audio endpoint."""

import datetime
import json
import os
import sys
import time

from evidence import proof
from session import BUILD, authorize, b, confirmed, local, measure


def take(port, case, v, mhz):
    b.check(
        len(case) == 4 and case.isdigit() and mhz in (120, 150) and 1 <= v <= 48,
        "arguments",
    )
    b.guard()
    b.check(b.request(port, "CASE " + case) == "R16 ready", "case rejected")
    b.guard()
    now = datetime.datetime.now(datetime.UTC).strftime("%Y%m%dT%H%M%S.%fZ")
    port.write(f"RUN {mhz} {v:02d}\n".encode())
    line = b""
    until = time.monotonic() + 6
    try:
        while time.monotonic() < until:
            b.guard()
            line += port.readline()
            if line.endswith(b"\n"):
                break
    except BaseException:
        port.write(b"STOP\n")
        raise
    line = line.decode().strip()
    print(line, flush=True)
    b.check(line.startswith("R33 end="), "no report")
    row = dict(pair.split("=") for pair in line.split()[1:])
    b.check(
        row["end"] in ("complete", "overrun") and int(row["hz"]) == mhz * 1000000,
        "take failed",
    )
    b.check(
        "".join(row[k] for k in ("mode", "text", "data", "bus")) == case,
        "configuration",
    )
    n = int(row["slots"])
    b.check(600 < n <= 3300, "length")
    timings = measure.binary(port, "TIMING", n * 8)
    pcm = measure.binary(port, "CAPTURE", (n - 600) * 64)
    row = {"time": now, "requested": v, **row}
    record = {**row, **proof(row, timings, pcm)}
    with (BUILD / (now + ".timing")).open("xb") as f:
        f.write(timings)
    with (BUILD / "runs.jsonl").open("a") as f:
        print(json.dumps(record, separators=(",", ":")), file=f)
    print(
        f"{now} {case} {v} voices. Exact samples {record['samples']}, peak slot {record['peakSlot']}, p99 {record['p99']} us.",
        flush=True,
    )


if __name__ == "__main__":
    os.umask(0o077)
    authorize()
    local()
    with b.lock():
        b.guard()
        with b.connect() as port:
            confirmed(port)
            take(
                port,
                sys.argv[1],
                int(sys.argv[2]),
                int(sys.argv[3]) if len(sys.argv) > 3 else 150,
            )
            confirmed(port)
