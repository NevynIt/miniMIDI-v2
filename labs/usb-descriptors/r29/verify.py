"""Re-render the concert and check the private PCM and metadata, offline."""

from hashlib import sha256
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[1]
binary = root / "build/r29/host/hub_program"
record = struct.Struct("<IHH32h")
rate = 1500


def verify(folder):
    assert __debug__ and sys.byteorder == "little"
    result = json.loads((folder / "result.json").read_text())
    seconds = result["seconds"]
    a, b, c = result["stats"]
    n = seconds * rate
    for row in (a, b, c):
        assert row["end"] == 1 and row["slots"] == n
        for key in (
            "late",
            "pio",
            "bad",
            "localOE",
            "drops",
            "misses",
            "txerr",
            "gone",
            "full",
            "unmounted",
            "suspend",
            "dtrLost",
            "short",
        ):
            assert row[key] == 0, (key, row[key])
    assert a["returns"] == n - 6 and a["records"] == n
    assert (
        a["cues"] == b["cues"] == c["cues"]
        and b["attacks"] == b["releases"]
        and b["peak"] == 6
        and not b["held"]
    )
    assert c["pad"] == -1 and c["bytes"] == 8 * c["moves"]
    e, u = c["edit"], c["undo"]
    edit, join, undo, seen = result["controls"]
    assert [i[0] for i in (edit, join, undo, seen)] == ["eB", "vC", "uC", "vC"]
    assert edit[1] < e < join[1] < undo[1] < u < seen[1] < n
    assert join[2] > edit[2] and seen[2] > join[2] and join[3] == 1 and seen[3] == 2
    assert e % rate == u % rate == 0
    data = (folder / "take").read_bytes()
    assert len(data) == n * record.size
    with tempfile.TemporaryDirectory(dir=folder) as temp:
        dest = Path(temp) / "ref"

        def render(e, u):
            subprocess.run([binary, str(seconds), str(e), str(u), dest], check=True)
            return dest.read_bytes()

        expected = render(e, u)
        assert data == expected, "First differing byte " + str(
            next(i for i, v in enumerate(data) if v != expected[i])
        )
        original = render(0, 0)
    pcm = sha256()
    changed = [0, 0, 0]
    samples = [0, 0, 0]
    peaks = []
    trace = []
    pads = []
    controls = []
    peak = 0
    last = 0
    for k, (slot, cues, flags, *block) in enumerate(record.iter_unpack(data)):
        pad, phase, colour = flags & 15, (flags >> 4) & 15, flags >> 8
        assert slot == k and cues >= last and phase == int(k >= e + 3) + int(k >= u + 3)
        if cues != last:
            controls.append(k)
        last = cues
        if not pads or pads[-1][1] != pad:
            pads.append([k, pad])
        off = k * record.size
        pcm.update(data[off + 8 : off + record.size])
        samples[phase] += sum(x != 0 for x in block)
        alt = struct.unpack_from("<32h", original, off + 8)
        changed[phase] += sum(x != y for x, y in zip(block, alt))
        peak = max(peak, abs(min(block)), max(block))
        if (k + 1) % 150 == 0:
            peaks.append(peak)
            peak = 0
            trace.append([cues, pad, phase, colour])
    assert (
        all(samples) and changed[0] == 0 and changed[1] > 0 and len(pads) == c["moves"]
    )
    assert any(edit[1] < k < join[1] for k in controls)
    assert max(peaks) < 32767 and last == a["cues"]
    print("Capture matched", n, "blocks", n * 32, "samples", len(data), "bytes")
    result.update(
        pcmSha256=pcm.hexdigest(),
        takeSha256=sha256(data).hexdigest(),
        nonzeroSamples=samples,
        changedSamples=changed,
        peak=max(peaks),
        pads=pads,
        gapCueSlots=sum(edit[1] < k < join[1] for k in controls),
    )
    print(
        "PCM",
        pcm.hexdigest(),
        "nonzero",
        samples,
        "changed",
        changed,
        "peak",
        max(peaks),
    )
    # Keep only peak magnitudes and control data for the silent trace.
    (folder / "trace.json").write_text(
        json.dumps(dict(points=trace, peaks=peaks), separators=(",", ":"))
    )
    (folder / "verified.json").write_text(json.dumps(result, indent=2) + "\n")
    return result


if __name__ == "__main__":
    verify(Path(sys.argv[1]))
