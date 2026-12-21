"""Export simulator RAM as 128x64, two-colour PNGs. Check the static web report."""
from base64 import b64encode
from pathlib import Path
import re
from struct import pack
import sys
import zlib


def chunk(tag, data):
    return pack(">I", len(data)) + tag + data + pack(">I", zlib.crc32(tag + data))


def png(ram):
    # SSD1306 pages use bit 0 for the upper pixel. Pack each horizontal row
    # MSB first, with one unfiltered PNG scanline per physical row.
    assert len(ram) == 1024
    rows = bytearray()
    for y in range(64):
        rows.append(0)
        for x in range(0, 128, 8):
            rows.append(sum(((ram[y // 8 * 128 + x + i] >> (y % 8)) & 1) << (7 - i)
                            for i in range(8)))
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", pack(">IIBBBBB", 128, 64, 1, 3, 0, 0, 0))
            + chunk(b"PLTE", bytes.fromhex("061c25 b9fff3")) + chunk(b"IDAT", zlib.compress(rows, 9))
            + chunk(b"IEND", b""))


if __name__ == "__main__":
    out = Path(sys.argv[1])
    page = Path(__file__).resolve().parents[1] / "web/index.html"
    html = page.read_text()
    for name in ("show", "lost", "mix", "panic"):
        image = png((out / (name + ".oled")).read_bytes())
        (out / (name + ".png")).write_bytes(image)
        prefix = f'data-oled="{name}" src="data:image/png;base64,'
        html, n = re.subn(prefix + '[^"]*', prefix + b64encode(image).decode(), html)
        assert n == 1, name
    if "--update" in sys.argv:
        page.write_text(html)
    assert page.read_text() == html, "Simulator frames changed. Inspect and run frames.py OUT --update."
    print("All four OLED images on the lab page match simulated display memory.")
