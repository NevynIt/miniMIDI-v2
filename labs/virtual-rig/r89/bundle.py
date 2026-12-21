"""One self-contained, silent WASM page for both Labs and file URLs."""
from base64 import b64encode
from pathlib import Path
from hashlib import sha256
import re

out = Path('../build/r89')


def encode(path):
    return b64encode(path.read_bytes()).decode('ascii')


styles = ''
for font, weight in [('Space','300 700'), ('Plex','500')]:
    source = Path('../../sequencer/web/fonts') / font
    styles += '/*\n'+source.with_name(font+'-LICENSE.txt').read_text()+'\n*/\n'
    styles += ('@font-face{font-family:'+font+';font-weight:'+weight+';src:url(data:font/woff2;base64,'+
               encode(source.with_suffix('.woff2'))+') format("woff2")}\n')
styles += Path('style.css').read_text()
styles += Path('../web/three/sound.css').read_text()
view = re.sub(r"^import \{.*?\} from './host.mjs'\n", '', Path('view.mjs').read_text(), flags=re.S)
script = ('/*\n'+Path('../../../LICENSE').read_text()+'\n*/\n'+
          'const binary="'+encode(out/'rig.wasm')+'"\n'+'const evidence='+Path('results/report.json').read_text()+'\n'+Path('host.mjs').read_text()+'\n'+view)
script = Path('../web/three/sound.js').read_text() + '\n' + script
assert '</script' not in script and 'import ' not in script
page = Path('index.html').read_text().replace('@@style@@',styles).replace('@@script@@',script)
page = page.replace('@@digest@@', b64encode(sha256(script.encode()).digest()).decode('ascii'))
assert '@@' not in page
(out/'Patch-views.html').write_text(page)
print('Built standalone WASM page',len(page.encode()),'bytes')
