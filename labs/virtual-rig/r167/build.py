"""Add the Crossing mode to the actual R11 runner. Verify every external input."""
from hashlib import sha256
from pathlib import Path
from shutil import copyfile
from subprocess import run
from os import environ

root = Path(__file__).resolve().parent
lab = root.parent
pins = Path(environ.get('PARITY_INPUTS', '/mnt/data/miniMIDI-parity'))
dest = lab / 'build/r11'
run(['make', '-C', lab / 'r11', 'build'], check=True)
for path in [*root.glob('*.mjs'), *root.glob('*.cjs'), *(root / 'web').glob('*')]:
    copyfile(path, dest / path.relative_to(root))
for path, name, digest in [
    ('R157/web/apc-key-25.js', 'panel.js', '000285780eeb8cb200c43948f02c782d3635a1582ecc44e336cf901ae2798e65'),
    ('R164/bin/check.wasm', 'check.wasm', '5d5083a0fa7cf65f8a048a0f86065f8d4fa9cec17eee26a8666c2ed3068049dd'),
    ('R164/bin/player.wasm', 'player.wasm', '0c89a91780495e8dbc29bd1085fe7ca7a517778fc5d39e0b21f54a63d74ecb61'),
    ('R164/reference/Crossing.mmp', 'Crossing.mmp', 'bad10d9bb40924064e549c820bcb7d11bc68f188f03d087fde542f09273acc57'),
    ('R164/reference/After.mmp', 'After.mmp', '82d58b88ee2561b37da85843e91e55e519cf6a9188693e7ef3e4ba722e493330'),
]:
    data = (pins / path).read_bytes()
    if sha256(data).hexdigest() != digest:
        raise SystemExit('Pin mismatch ' + path)
    (dest / 'web' / name).write_bytes(data)
native = (pins / 'R164/bin/check').read_bytes()
if sha256(native).hexdigest() != 'dcbcfadcb37ac8a48cc94887ce78cc9b860c03dec185c7c673430e0761e6088e':
    raise SystemExit('Native check mismatch')
(dest / 'check').write_bytes(native)
(dest / 'check').chmod(0o755)
print('R167 verified Crossing and APC inputs')
