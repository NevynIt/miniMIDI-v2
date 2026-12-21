"""Pin completed inputs. Read only the local checkout and local object store."""
import json
from hashlib import sha256
from pathlib import Path
import subprocess
import sys

out = Path('../build/r89')
out.mkdir(exist_ok=True, parents=True)
pins = {
    '../../patchbay/src/engine.cpp': '4516e31d8422a769b4308c9e0adb2e7100b8af31ff6926c486ae2272e43e4d2e',
    '../../patchbay/include/patchbay/engine.hpp': '20c52974a5b5d3e2528c277a31b331c84c1a99dbbd0b7858f6e321f6ec740133',
    '../../usb-descriptors/r19/score.hpp': 'c0205e717b985561685dd8d63f53cd18a1a499186ad30313e68b1cf2b990c47a',
    '../r11/phrase.cpp': '007505a4a939ab87f8f6e207eb81abbc8240b401386fb362bfd8054705bb3064',
    '../r48/ownership.hpp': '64c9d6bc733b12c4dadfd458b401b58bbae68fe7a2b1dbe53cca733120036226',
    '../r48/instrument.hpp': 'a54d7693b41593b83d69f4c2bd1578fe05186ed29a512ab9bd32c8792c0059ad',
    '../r48/tone.py': 'f43b308a75ca2e5d99e632a041af115b6bfe91fa2bda0e8824edcb9ee34868c9',
    '../docs/browser.json': 'c591d7815675c7465b868aa08329f215a09cd9bccefd2b26d4756a5beaa4ab7e',
    'pc.json': '593a690f86564c0d6743228243d254e657c7110f7fac277481a45bb6b02d9201',
}
for path, digest in pins.items():
    if sha256(Path(path).read_bytes()).hexdigest() != digest:
        raise SystemExit('Retained input differs at ' + path)
pcs = json.loads(Path('pc.json').read_text())
if '--source' in sys.argv:
    upstream = subprocess.check_output(['git', 'show',
        '10cc08607de48bff67017e72e5bd9d96bbb3f3f3:labs/patchbay/r75/replay.json'])
    assert sha256(upstream).hexdigest() == '45c832836f257b7a434a07c5c4fd1f435335216b1640ad55c5b855485f2aa105'
    assert pcs['events'] == json.loads(upstream)['cases']['pair']

# R10 played triplets in recorded order. Use due times, not browser arrival jitter.
render = json.loads(Path('../docs/browser.json').read_text())['replay']
voices = [e for e in render if e['to'] == 'voices']
notes = [[int(e['due'] - voices[0]['due']) * 48, 2, *e['bytes']] for e in voices]
assert len(notes) == 18
# R11's second source uses the R19 events and relative milliseconds.
subprocess.run(['c++', '-std=c++17', '-I../../usb-descriptors/r19', '../r11/phrase.cpp',
                '-o', out/'phrase'], check=True)
studio = subprocess.check_output([out/'phrase'], text=True)
rows = json.loads(studio.split('= ', 1)[1].replace('offset:', '"offset":').replace(
                  'bytes:', '"bytes":').replace(',\n]', '\n]'))
assert len(rows) == 8
notes += [[e['offset'] * 48, 3, *e['bytes']] for e in rows]
notes += [[e['slot'] * pcs['width'], e['pc'] - 1, *bytes.fromhex(e['midi'])]
          for e in pcs['events'] if e['op'] == 'send']
notes.sort(key=lambda e: e[0])
assert len(notes) == 30
# One held-note word per sender and instrument. The tone table has 128 entries.
assert all(0 <= frame < 96000 and 0 <= src < 4 and status in (128, 144)
           and 48 <= key < 80 and 0 <= vel < 128 for frame,src,status,key,vel in notes)
content = ''.join('    {' + ', '.join(map(str, row)) + '},\n' for row in notes)
path = out/'score.inc'
if not path.exists() or path.read_text() != content:
    path.write_text(content)
print('Verified R10, R11/R19, Patchbay, R48 and R75 pair inputs')
