"""Install only the non-playable envelope and cue trace on the existing lab page."""

from pathlib import Path
import base64
import json
import struct
import sys
import textwrap

page = Path(__file__).resolve().parents[1] / "web/index.html"
folder = Path(sys.argv[1])
trace = json.loads((folder / "trace.json").read_text())
report = json.loads((folder / "verified.json").read_text())
assert (
    report["takeSha256"]
    == "8f1ca7dc1d035ef8bb897705cd13cf7ca4ebe66f1bb31a4813956605c7fb33b9"
)
assert len(trace["peaks"]) == len(trace["points"]) == 1200
data = b"".join(
    struct.pack("<HHBB", peak, n, pad + 16 * phase, cc)
    for peak, (n, pad, phase, cc) in zip(trace["peaks"], trace["points"])
)
src = page.read_text()
a = src.index('id="r29-data">') + len('id="r29-data">')
b = src.index("</script>", a)
page.write_text(
    src[:a]
    + "\n"
    + textwrap.fill(base64.b64encode(data).decode(), 120)
    + "\n        "
    + src[b:]
)
