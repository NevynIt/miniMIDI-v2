"""Generate storage, not a second copy of the playable samples in firmware."""
from pathlib import Path
import json
import re
import sys

out = Path(sys.argv[1])
root = out / "NIGHT 8"
manifest = json.loads((root / "manifest.json").read_text())
assert len(manifest["kit"]["pads"]) == 8
night = (out / "night.inc").read_text()
offsets = night[night.index("inline constexpr unsigned offsets"):]
assert re.search(r",183414 };", offsets)
(out / "night.inc").write_text("""
alignas(4) inline unsigned char mmi[922];
#ifdef R78_PSRAM
__attribute__((section(".psram")))
#endif
alignas(4) inline unsigned char originals[183414];
""" + offsets)
assert (root / "song.sqc").stat().st_size == 6819
(out / "score.hpp").write_text("inline unsigned char night8[6819];\n")
with (out / "pack.hpp").open("w") as f:
    files = [a["path"] for a in manifest["files"][:12]]
    hits = manifest["kit"]["pads"]
    print("constexpr const char *files[] =", json.dumps(files).replace("[", "{").replace("]", "}"), ";", file=f)
    print("constexpr unsigned keys[] = {", ",".join(str(h["key"]) for h in hits), "};", file=f)
    print("constexpr const char *drums[] = {", ",".join(json.dumps(h["name"]) for h in hits), "};", file=f)

# Only the host has an 8 MiB block device. Omit the zero-filled tail when bundling.
image = (out / "night.img").read_bytes()
assert len(image) == 8 << 20
with (out / "seed.inc").open("w") as f:
    data = image.rstrip(b"\0")
    for start in range(0, len(data), 48):
        print(",".join(map(str, data[start:start+48])) + ",", file=f)
