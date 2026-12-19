"""Reproduce the observed USB data with simulated boards. No hardware access."""

from collections import Counter
import gzip
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "host"))
import compare

BUILD, RESULTS = ROOT / "build", ROOT / "docs/results"


def stock_images():
    for board, tag in (("pico", 0xE48BFF56), ("pico2", 0xE48BFF59)):
        image = (ROOT / f"artifacts/switchback-{board}.uf2").read_bytes()
        assert len(image) % 512 == 0
        # The Pico 2 binary also has one absolute RP2 partition marker.
        if board == "pico2":
            assert struct.unpack_from("<I", image, 28)[0] == 0xE48BFF57
            image = image[512:]
        payload = bytearray()
        for idx in range(len(image) // 512):
            block = image[512 * idx : 512 * (idx + 1)]
            assert struct.unpack_from("<8I", block) == (
                0x0A324655,
                0x9E5D5157,
                0x2000,
                0x10000000 + 256 * idx,
                256,
                idx,
                len(image) // 512,
                tag,
            )
            assert block[-4:] == bytes.fromhex("306fb10a")
            payload.extend(block[32:288])
        assert b"miniMIDI Switchback" in payload and b"R02 idle" not in payload


def main():
    stock_images()
    render = BUILD / "render"
    assert (RESULTS / "score.csv").read_bytes() == subprocess.check_output(
        [render, "--score"]
    )
    cases = {}
    for lead in (1, 2, 3):
        for stress in (False, True):
            raw = subprocess.check_output(
                [render, str(lead)] + (["--stress"] if stress else [])
            )
            assert len(raw) == compare.N * 8
            cases[lead, stress] = raw
    counts = Counter()
    takes = json.loads((RESULTS / "r02.json").read_text())["takes"]
    for take in takes:
        m, boards = take["metrics"], take["boards"]
        key = m["lead"], take["stress"]
        counts[key] += 1
        raw = cases[key]
        miss = key == (1, True)
        assert hashlib.sha256(raw).hexdigest() == take["pcm_sha256"]
        if "--captures" in sys.argv:
            folder = BUILD / take["take"]
            start = m["usb_prefix_frames"] * 8
            assert (
                raw == (folder / "capture.s16le").read_bytes()[start : start + len(raw)]
            )
            assert json.loads((folder / "boards.json").read_bytes()) == boards
        assert m["match"] == (not miss)
        assert m["note_to_dry_frames"] == 32 * (key[0] + 1)
        assert (
            m["note_to_bypass_frames"] == m["note_to_echo_frames"] == 64 * (key[0] + 1)
        )
        assert m["repeat_frames"] == 12000
        assert m["b_late_releases"] == m["c_late_releases"] == 0
        assert m["b_missing_releases"] == m["c_missing_releases"] == (4 if miss else 0)
        for role, stats in boards.items():
            assert (
                stats["end"] == 1 and stats["slots"] == 7500 and stats["lead"] == key[0]
            )
            assert stats["tx_late"] == (62 if miss and role == "B" else 0)
            assert stats.get("spikes", 0) == (62 if key[1] and role == "B" else 0)
            assert stats["bad"] == (62 if miss and role != "B" else 0)
            assert stats["on"] == (21 if miss and role != "B" else 24)
            assert stats["off"] == (20 if miss and role != "B" else 24)
            assert not any(
                stats[x]
                for x in (
                    "held",
                    "lost",
                    "late_off",
                    "pio",
                    "usb_over",
                    "usb_under",
                    "usb_bad",
                )
            )
        if take["take"] in ("load1", "base2"):
            with tempfile.TemporaryDirectory() as tmp:
                measured = compare.measure(raw, cases[key[0], False], key[0], Path(tmp))
                measured["usb_prefix_frames"] = m["usb_prefix_frames"]
                measured["source"] = "external capture"
                assert measured == m
                assert (Path(tmp) / "trace.csv").read_bytes() == gzip.decompress(
                    (RESULTS / (take["take"] + ".csv.gz")).read_bytes()
                )
    assert counts == {key: 3 if key[1] else 4 for key in cases}
    print(
        "Both stock UF2 families, 21 capture digests, score, ordinary and missed-slot traces match"
    )


if __name__ == "__main__":
    main()
