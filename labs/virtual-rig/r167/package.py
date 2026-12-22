"""Produce a reproducible offline MIDI Room runner with its test oracle."""
from hashlib import sha256
from os import environ
from pathlib import Path
from subprocess import check_output, run
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED

root = Path(__file__).resolve().parent
lab = root.parent
built = lab / 'build/r11'
inputs = Path(environ.get('PARITY_INPUTS', '/mnt/data/miniMIDI-parity'))
run(['python3', root / 'build.py'], check=True)
run(['python3', 'bundle.py'], cwd=lab / 'r11', check=True)
# Reuse R11's verified standalone files, including its offline WebSocket module.
files = {}
with ZipFile(built / 'miniMIDI-R11.zip') as archive:
    for name in archive.namelist():
        path = name.split('/', 1)[1]
        if path not in ['README.md', 'results/timing.json']:
            files[path] = archive.read(name)
for path in ['check', 'band.mjs', 'duet.cjs', 'resources.mjs',
             'web/panel.js', 'web/check.wasm', 'web/player.wasm', 'web/Crossing.mmp',
             'web/After.mmp', *('web/' + p.name for p in (root / 'web').glob('*'))]:
    files[path] = (built / path).read_bytes()
for path in ['reference/actions.inc', 'reference/LICENSE.txt', 'results/baseline.sha256',
             'results/events.csv']:
    files['reference/' + Path(path).name] = (inputs / 'R164' / path).read_bytes()
files['README.md'] = (root / 'README.md').read_bytes()
files['REVISION'] = check_output(['git', 'log', '-1', '--format=%H', '--', 'r11',
    'r167/web', 'r167/band.mjs', 'r167/resources.mjs', 'r167/duet.cjs',
    'r167/README.md', 'r167/build.py', 'r167/package.py'], cwd=lab)
files['SHA256SUMS'] = ''.join(f'{sha256(data).hexdigest()}  {name}\n'
    for name, data in sorted(files.items())).encode()
target = lab / 'build/miniMIDI-R167.zip'
with ZipFile(target, 'w') as archive:
    for name, data in sorted(files.items()):
        info = ZipInfo('MIDI-Room/' + name)
        info.external_attr = (0o100755 if name == 'check' else 0o100644) << 16
        archive.writestr(info, data, compress_type=ZIP_DEFLATED)
print(target, target.stat().st_size, sha256(target.read_bytes()).hexdigest())
