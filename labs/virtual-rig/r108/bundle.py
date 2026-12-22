"""Bundle only public, offline WASM, the source fixture and the native reference."""
from base64 import b64encode
from hashlib import sha256
from pathlib import Path
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED
import csv
import json
import re

root = Path(__file__).resolve().parent
out = root.parent / 'build/r108'
shared = root.parent / 'web/three'
fonts = root.parents[1] / 'sequencer/web/fonts'
license_file = root.parents[2] / 'LICENSE'
style = ''
for font, weight in [('Space', '300 700'), ('Plex', '500')]:
    style += '/*\n' + (fonts / f'{font}-LICENSE.txt').read_text() + '\n*/\n'
    data = b64encode((fonts / f'{font}.woff2').read_bytes()).decode('ascii')
    style += (f'@font-face{{font-family:{font};font-weight:{weight};'
              f'src:url(data:font/woff2;base64,{data}) format("woff2")}}\n')
style += (root / 'style.css').read_text() + (shared / 'sound.css').read_text()

kit = out / 'R108-board-kit.zip'
with ZipFile(kit, 'w') as archive:
    for folder, names in [('board', ('README.md', 'rehearsal.hpp', 'check.hpp', 'example.cpp')),
                          ('results', ('runs.csv', 'bars.csv', 'checkpoints.csv', 'lamps.csv'))]:
        for name in names:
            data = (root / folder / name).read_bytes()
            if folder == 'results' and data != (out / name).read_bytes():
                raise RuntimeError(f'Replay evidence differs from the pin in {name}')
            archive.writestr(ZipInfo(f'{folder}/{name}'), data, compress_type=ZIP_DEFLATED)
    for name in ['score.csv', 'panic.csv', 'deliveries.csv']:
        data = (out / 'input/labs/sequencer/r106/fixtures' / name).read_bytes()
        archive.writestr(ZipInfo('r106/' + name), data, compress_type=ZIP_DEFLATED)
    archive.writestr(ZipInfo('LICENSE'),license_file.read_bytes(),compress_type=ZIP_DEFLATED)

script = '/*\n' + license_file.read_text() + '\n*/\n'
script += 'const players={}\n'
for name in ['stock','sessions']:
    script += f'players.{name}=(()=>{{\n' + (out / f'{name}.js').read_text() + '\nreturn Replay\n})()\n'
script += 'const nativeChecks=' + (out / 'native.json').read_text()
bars = list(csv.reader((out / 'bars.csv').read_text().splitlines()))[1:]
script += 'const nativeBars=' + json.dumps(bars,separators=(',',':')) + '\n'
for source in [shared / 'sound.js', root / 'trace.mjs', root / 'view.mjs']:
    body = re.sub(r"^import .*? from '[^']+'\n", '', source.read_text(), flags=re.M)
    assert not re.search('^import ',body,re.M)
    script += '\n;\n' + body
assert '</script' not in script
page = (root / 'index.html').read_text().replace('@@style@@',style).replace('@@script@@',script)
page = page.replace('@@digest@@',b64encode(sha256(script.encode()).digest()).decode('ascii'))
page = page.replace('@@kit@@',b64encode(kit.read_bytes()).decode('ascii'))
assert '@@' not in page
(out / 'Replay.html').write_text(page)
print('Replay.html',len(page.encode()),'bytes',sha256(page.encode()).hexdigest())
