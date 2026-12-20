"""Use only the retained R37 files from the exact producer commit."""
from hashlib import sha256
from pathlib import Path
import json
import subprocess
import sys

REV = '827357d5287d2acb5d210ab2d373a57d53906498'
OUT = Path('../build/r48')
LAB = Path('../../audio-buffers')
PINS = Path('inputs.json')
SOURCES = ['src/music.hpp', 'src/wire.hpp', 'r37/lane.hpp', 'r37/results/changes.inc']
LOGS = ['r37/replay.py', *('r37/results/' + s for s in (
    'maps.csv', 'stats.json', 'trace.csv.gz', 'witness.bin.gz', 'reference.planes.xz',
    'handback.txt', 'edges.csv', 'midi.csv'))]


def original(name):
    return subprocess.check_output(['git', 'show', REV + ':labs/audio-buffers/' + name])


def materialize(files):
    pins = json.loads(PINS.read_text())
    assert pins['commit'] == REV
    for name in files:
        expected = pins['sha256'][name]
        local = LAB / name
        data = local.read_bytes() if local.is_file() else b''
        if sha256(data).hexdigest() != expected:
            data = original(name)
        if sha256(data).hexdigest() != expected:
            raise SystemExit('R37 mismatch: ' + name)
        target = OUT / name
        target.parent.mkdir(exist_ok=True, parents=True)
        if not target.is_file() or target.read_bytes() != data:
            target.write_bytes(data)


if __name__ == '__main__':
    materialize(SOURCES + (LOGS if '--logs' in sys.argv else []))
