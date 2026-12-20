"""Generate the read-only, embedded R38 record for the existing static workbench."""

from pathlib import Path
import base64
import gzip
import io
import json
import sys
import zipfile
import analyze as a


def encode():
    summary, samples, received, plan = a.verify()
    words = sorted({x for sm in samples.values() for series in sm.values() for x in series})
    key = {x: chr(65 + i) for i, x in enumerate(words)}
    data = dict(
        frames=a.N,
        owners=plan[::16],
        words=words,
        modes={},
        edges=(a.RESULTS / "edges.csv").read_text(),
    )
    for name in a.FULL:
        status = summary[name]
        # At each receiver the three bits are GP4, GP5 and GP6.
        readings = [
            "".join(str(int("".join(bits), 2)) for bits in zip(*received[name][b])) for b in a.ABC
        ]
        data["modes"][name] = dict(
            pins=["".join(key[x] for x in samples[name][b]) for b in a.ABC],
            rx=readings,
            multi=status.get("multiple", 0),
            opposed=status.get("opposed", 0),
            missing=status["missing"],
            opposedExample=status["worst_opposed"],
        )
    trace = json.dumps(data, separators=(",", ":")).encode()
    return base64.b64encode(gzip.compress(trace, mtime=0)).decode()


def bundle():
    stream = io.BytesIO()
    with zipfile.ZipFile(stream, "w") as archive:
        for name in ("captures.tar.xz", "stats.json", "edges.csv", "handback.txt", "summary.json"):
            archive.writestr(
                zipfile.ZipInfo(name), (a.RESULTS / name).read_bytes(), zipfile.ZIP_DEFLATED
            )
    return base64.b64encode(stream.getvalue()).decode()


if __name__ == "__main__":
    path = Path(__file__).resolve().parents[1] / "web/index.html"
    text = path.read_text()
    begin, end = "<!-- R38 data -->", "<!-- end R38 -->"
    old = text.split(begin)[1].split(end)[0]
    new = (
        '\n<script type="application/json" id="r38-data">'
        + json.dumps(dict(trace=encode(), bundle=bundle()), separators=(",", ":"))
        + "</script>\n"
    )
    if "--check" in sys.argv:
        a.require(new == old, "Rebuild the R38 workbench record")
    else:
        path.write_text(text.replace(begin + old + end, begin + new + end))
