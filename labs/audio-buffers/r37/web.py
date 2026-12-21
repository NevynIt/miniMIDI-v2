"""Inject measured timings and the downloadable public trace into Switchback."""

import base64
import csv
import gzip
import io
import json
import struct


def assets(lab):
    results = lab / "r37/results"
    trace = (results / "trace.csv.gz").read_bytes()
    work = bytearray()
    for k, row in enumerate(
        csv.DictReader(io.StringIO(gzip.decompress(trace).decode()))
    ):
        assert int(row["slot"]) == k
        for board in "ABC":
            # 1/3 microsecond fixed point. Each board times local packet
            # completion relative to slot zero on its own microsecond timer.
            work.extend(
                struct.pack(
                    "<hh",
                    int(row[board + "_work"]),
                    3 * int(row[board + "_us"]) - 2000 * k,
                )
            )
    assert len(work) == 90000
    blob = lambda v: base64.b64encode(v).decode()
    data = dict(timing=blob(work), download=blob(trace))
    return (
        (lab / "build/r37/web.js").read_text()
        + "\n;const r37Data="
        + json.dumps(data)
        + ";\n"
        + (lab / "r37/view.js").read_text()
    )
