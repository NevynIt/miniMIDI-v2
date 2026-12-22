"""Produce a relocatable HTML document with no external code or data."""
from pathlib import Path
from base64 import b64encode
from hashlib import sha256
import re

root = Path(__file__).resolve().parent
out = root.parent / 'build/r145'
fonts = root.parents[1] / 'sequencer/web/fonts'
style = ''
for font, weight in [('Space', '300 700'), ('Plex', '500')]:
    style += '/*\n' + (fonts / f'{font}-LICENSE.txt').read_text() + '\n*/\n'
    data = b64encode((fonts / f'{font}.woff2').read_bytes()).decode('ascii')
    style += (f'@font-face{{font-family:{font};font-weight:{weight};'
              f'src:url(data:font/woff2;base64,{data}) format("woff2")}}\n')
style += (root / 'style.css').read_text() + (root.parent / 'web/three/sound.css').read_text()
script = '/*\n' + (root.parents[2] / 'LICENSE').read_text() + '\n*/\n'
sources = [out / 'travel.js', root.parent / 'web/three/sound.js', root.parent / 'r116/midi.mjs',
           *(root / f'{name}.mjs' for name in ('player', 'client', 'view'))]
for source in sources:
    body = re.sub(r"^import .*? from '[^']+'\n", '', source.read_text(), flags=re.M)
    # Only the shared contact ledger and the permission helper apply to rev 6.
    if source.name == 'midi.mjs':
        body = body[:body.index('// The UI calls this after a separate port selection.')]
    assert not re.search('^import ', body, re.M)
    script += '\n;\n' + body
assert '</script' not in script
page = (root / 'index.html').read_text().replace('@@style@@', style).replace('@@script@@', script)
page = page.replace('@@digest@@', b64encode(sha256(script.encode()).digest()).decode('ascii'))
assert '@@' not in page
(out / 'Join.html').write_text(page)
print('Join.html', len(page.encode()), 'bytes', sha256(page.encode()).hexdigest())
