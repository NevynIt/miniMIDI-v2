"""Offline R271 import and rejection checks. No transport dependencies."""

from replay import emulate
from profile import verify, payload, json, Path, sha
from statistics import median


def summarize(s, d):
    _, _, metadata = payload(s)
    assert all(d[k] == v for k, v in metadata.items())
    rows = d["rows"]
    assert len(rows) == 64 and all(
        len(r) == 6 and all(type(v) == int and 0 < v < 10000 for v in r) for r in rows
    )
    assert all(r[0] == (1 if s == 2 else 2) and min(r[1:]) > r[0] for r in rows)
    assert d["elapsedNs"] > sum(map(sum, rows)) * 1000 / d["mhz"]
    result = {}
    for i, (name, col) in enumerate(
        zip(["empty", "alu", "branch", "sram", "helper", "pulse"], zip(*rows))
    ):
        result[name] = dict(
            instructions=d["counts"][i],
            minimum=min(col),
            median=median(col),
            maximum=max(col),
            spread=max(col) - min(col),
            maxUs=round(max(col) / d["mhz"], 6),
            netMax=max(row[i] - row[0] for row in rows),
        )
    return dict(
        **metadata,
        paths=result,
        strict=False,
        cycleBound=None,
        passes=64,
        elapsedNs=d["elapsedNs"],
        clockRegisters=d["clockRegisters"],
    )


def check():
    verify()
    profile = {"schema": "miniMIDI.sram-profile/1", "targets": {}}
    for s in (2, 4):
        emulate(s)
        data = Path(f"p{s}.json").read_bytes()
        d = json.loads(data)
        t = summarize(s, d)
        t["traceSha256"] = sha(data)
        profile["targets"][d["cpu"]] = t
        for bad in [
            dict(rows=d["rows"][:-1]),
            dict(rows=d["rows"] + d["rows"][:1]),
            dict(sha256="changed"),
            dict(mhz=133),
            dict(elapsedNs=1),
            dict(rows=[[0] * 6] * 64),
        ]:
            try:
                summarize(s, {**d, **bad})
            except AssertionError:
                continue
            raise ValueError("bad fixture accepted")
        for k, r in t["paths"].items():
            print(
                d["cpu"],
                k,
                r["instructions"],
                r["minimum"],
                r["median"],
                r["maximum"],
                r["maxUs"],
            )
    return json.dumps(profile, indent=2) + "\n"


if __name__ == "__main__":
    if not __debug__:
        raise RuntimeError("Assertions required")
    assert check() == Path("profile.json").read_text()
