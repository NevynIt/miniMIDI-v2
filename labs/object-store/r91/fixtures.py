"""Generate bounds and identities, never a firmware copy of the sampler bank."""
import json
from pathlib import Path
import struct
import sys
import zlib

out = Path(sys.argv[1]) / 'r91'
root = out.parent / 'r65' / 'NIGHT 8'
index = (root / 'set.mmi').read_bytes()
manifest = json.loads((root / 'manifest.json').read_text())
assert len(index) == 922 and struct.unpack_from('<HHHH', index, 12) == (12, 3, 10, 48)
names, offsets = [], [0]
for i in range(12):
    size, crc, at = struct.unpack_from('<III', index, 32+i*12)
    path = index[at:index.index(0, at)].decode()
    data = (root / path).read_bytes()
    assert size == len(data) and zlib.crc32(data) == crc
    assert path == manifest['files'][i]['path']
    offsets.append(offsets[-1]+size)
    names.append(path)
assert offsets[-1] == 183414
(out / 'night.inc').write_text('''
alignas(4) inline unsigned char mmi[922];
#ifdef R91_PAGED
const uint8_t *readPage(unsigned file, unsigned pos, unsigned n);
#else
#ifdef R91_PSRAM
__attribute__((section(".psram")))
#endif
alignas(4) inline unsigned char originals[183414];
#endif
inline constexpr unsigned offsets[] = {''' + ','.join(map(str, offsets)) + '};\n')
day = (out / 'morning.sqc').read_bytes()
night = (root / 'song.sqc').read_bytes()
assert night[:4] == day[:4] == b'SQC1' and len(day) < len(night)
with (out / 'fixtures.hpp').open('w') as f:
    print('constexpr unsigned char morning[] = {', ','.join(map(str,day)), '};', file=f)
    print('constexpr unsigned nightBytes =', len(night), ';', file=f)
    print('constexpr uint32_t nightCrc =', hex(zlib.crc32(night)), ';', file=f)
    print('constexpr uint32_t dayCrc =', hex(zlib.crc32(day)), ';', file=f)
    print('constexpr const char *samples[] = {', ','.join(map(json.dumps,names)), '};', file=f)
