"""Check the R131 record and optionally compare a fresh offline build. No USB access."""
from hashlib import sha256
import json
from pathlib import Path
import re
import struct
import sys

root = Path(__file__).resolve().parent
record = json.loads((root / "handoff.json").read_text())
text = (root / "observations.txt").read_text()
windows = record["paths"]["black_hub"]["windows"]
assert record["round"] == "R131" and record["keep_disabled_from_reset"] == ["local_i2s", "sd_spi1"]
assert len(windows) == 7
for w, block in zip(windows, text.split("\n\n"), strict=False):
    assert block.startswith(f"{w['end_utc']} {w['image']} PIO{w['pio']}\n")
    assert f"END dev={w['devices']} configs={w['configs']} mounts={w['mounts']} states=c ms={w['elapsed_ms']}" in block
    if "ok" in w:
        assert f"ok={w['ok']} fail=0 last=0 audio_oe=0" in block
        assert w["failed"] == 0
    assert (w["devices"], w["configs"], w["mounts"]) in [(0, 0, 0), (3, 3, 2)]
for pio, expected in ((0, [2, 2, 2, 2]), (1, [0, 2, 2])):
    assert [w["mounts"] for w in windows if w["pio"] == pio] == expected
assert sum(w.get("bravo_uid_match", False) for w in windows) == 3
assert text.count("INPUT GP19..16 initial=9 and=9 or=9 changes=0 OE=0") == 4
assert "tx_bad=0 miso_low=0/8359 r1=ff" in text
assert "playing=0 panic=1" in text and "gates=0 voices=0" in text
assert text.count("mode=app build=Halo104") == 2 and "mode=loader" in text
assert len(re.findall(r"^OK DIAG slot=\d enabled=0 ", text, re.M)) == 4
assert "oe=00000000 pulls=00000000" in text and "queued=0 pending=0" in text
release = record["release"]
assert not any(release["bridges"])
assert not any(release[k] for k in ("active", "slot", "queued", "pending", "clients", "audio_oe",
                                    "audio_capture", "pio_usb_active", "sd_active", "playing", "voices"))
print("R131 observations, restrictions and release agree")


def verify_image(path, image):
    data = path.read_bytes()
    if not data or len(data) % 512:
        raise ValueError(f"{path} has incomplete UF2 blocks")
    for offset in range(0, len(data), 512):
        a, b, flags, start, size, index, total, family = struct.unpack_from("<8I", data, offset)
        end, = struct.unpack_from("<I", data, offset + 508)
        if ((a, b, end) != (0x0A324655, 0x9E5D5157, 0x0AB16F30)
                or flags != 0x2000 or family != 0xE48BFF59 or size != 256
                or index != offset // 512 or total != len(data) // 512
                or not 0x20000000 <= start < start + size <= 0x20082000):
            raise ValueError(f"{path} invalid RP2350 SRAM block at {offset}")
    if sha256(data).hexdigest() != record["ram_uf2_sha256"][image]:
        raise ValueError(f"{path} differs from the measured {image} binary")
    print(image, len(data) // 512, "SRAM blocks and SHA-256 verified")


if len(sys.argv) == 3:
    base, card = map(Path, sys.argv[1:])
    verify_image(base / "r95.uf2", "R95g")
    verify_image(base / "trace.uf2", "trace")
    verify_image(card / "trace.uf2", "card")
elif len(sys.argv) != 1:
    raise SystemExit("usage: python3 r131/validate.py [BASE_BUILD CARD_BUILD]")
