"""Generate the narrow NIGHT 8 codec and a blank file-backed test volume."""
from pathlib import Path
import json
import re
import struct
import sys
import zlib

out = Path(sys.argv[1])
root = out / 'NIGHT 8'
raw = (root / 'manifest.json').read_text()
manifest = json.loads(raw)
# Only these fields vary in the rehearsal. Remaining bytes, references and
# format are pinned to R46. No input from a card becomes source or a path.
parts = [raw]
for key in ('name', 'levelPercent', 'recordStart', 'monitorInputs', 'recordInputs'):
    last = parts.pop()
    val = re.search(r'"' + key + r'": (?:"([^"]+)"|(\d+))', last)
    i, j = val.span(1 if val[1] else 2)
    parts.extend([last[:i], last[j:]])
assert len(parts) == 6 and len(raw) + 64 < 4096
catalog = []
for item in manifest['files']:
    path = item['path']
    data = (root / path).read_bytes()
    assert len(data) == item['bytes'] and zlib.crc32(data) == int(item['crc32'], 16)
    assert re.fullmatch(r'[A-Za-z0-9._/]+', path) and len(path) < 48
    catalog.append(f'  {{"{path}", {len(data)}, 0x{item["crc32"]}u}},')
assert len(catalog) == 17
(out / 'catalog.hpp').write_text(
    'constexpr const char *parts[] = {\n' +
    ',\n'.join('  ' + json.dumps(p) for p in parts) +
    '\n};\nconstexpr Asset files[] = {\n' + '\n'.join(catalog) + '\n};\n')

# A fresh 8 MiB FAT16 superfloppy in a temporary directory. Like R34, use
# 512-byte sectors. Two FATs, 2 sectors/cluster, 32 sectors per FAT.
image = bytearray(8 << 20)
image[:11] = b'\xeb\x3c\x90miniMIDI'
struct.pack_into('<HBHBHHBHHHII', image, 11, 512, 2, 1, 2, 512, 16384, 248, 32, 63, 255, 0, 0)
struct.pack_into('<BBBI11s8s', image, 36, 128, 0, 41, 0x65000001, b'R65 PRIVATE', b'FAT16   ')
image[510:516] = b'\x55\xaa\xf8\xff\xff\xff'
image[33*512:33*512+4] = image[512:516]
(out / 'blank.img').write_bytes(image)

fat = Path(sys.argv[2])
for name in ['ff.h', 'ff.c', 'diskio.h', 'ffunicode.c']:
    (out / name).write_bytes((fat / name).read_bytes())
cfg = (fat / 'ffconf.h').read_text()
for flag, value in dict(FF_FS_READONLY=0, FF_USE_MKFS=0, FF_VOLUMES=1,
                        FF_USE_LFN=1, FF_MAX_LFN=48, FF_FS_RPATH=0, FF_FS_NORTC=1).items():
    cfg, count = re.subn(r'#define '+flag+r'\s+\d+', f'#define {flag} {value}', cfg)
    assert count == 1
(out / 'ffconf.h').write_text(cfg)
