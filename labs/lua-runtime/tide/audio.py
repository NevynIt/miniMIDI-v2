"""Wrap host Fixed16 PCM in a stereo WAV, trimming only trailing silence."""

from pathlib import Path
import wave

root = Path("build-tide")
raw = (root / "tide.raw").read_bytes()
assert len(raw) == 12 * 48000 * 4
end = (len(raw.rstrip(b"\x00")) + 3) // 4
assert 9 * 48000 < end <= 12 * 48000
with wave.open(str(root / "Tide.wav"), "wb") as w:
    w.setparams((2, 2, 48000, 0, "NONE", ""))
    w.writeframes(raw[: 4 * (end + 9600)])
