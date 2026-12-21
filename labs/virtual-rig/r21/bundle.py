"""Build one file. No web server or connected Virtual Rig needed."""
from base64 import b64encode
from pathlib import Path
import re

out = Path('../build/r21')


def encode(path):
    return b64encode(path.read_bytes()).decode('ascii')


def module(name):
    source = Path(name).read_text()
    # These four local modules use named ESM exports and no default exports.
    source = re.sub(r'^import \{.*\} from .*\n', '', source, flags=re.MULTILINE)
    assert 'import ' not in source and '</script' not in source
    return source


style = ''
for font in ('Space', 'Plex'):
    base = Path('../../sequencer/web/fonts') / font
    style += '/*\n' + base.with_name(font + '-LICENSE.txt').read_text() + '\n*/\n'
    weight = '300 700' if font == 'Space' else '500'
    style += ('@font-face {font-family:' + font + ';font-weight:' + weight +
              ';src:url(data:font/woff2;base64,' + encode(base.with_suffix('.woff2')) + ') format("woff2")}\n')
style += Path('panel.css').read_text()
style += Path('../web/three/sound.css').read_text()
script = ('/*\n' + Path('../../../LICENSE').read_text() + '\n*/\n'
          + 'const records = ' + (out/'inputs.json').read_text() + '\n'
          + 'const binary = "' + encode(out/'peer.wasm') + '"\n'
          + '\n'.join(module(path) for path in ['../web/three/phrase.js', '../web/three/ports.js',
                                               'model.mjs', 'view.mjs']))
apc = Path('../../apc-emulator/web/apc-key-25.js').read_text()
script = Path('../web/three/sound.js').read_text() + '\n' + Path('../web/pcm.js').read_text() + '\n' + script
html = Path('page.html').read_text()
for key, data in [('style',style), ('apc',apc), ('script',script)]:
    html = html.replace('@@'+key+'@@', data)
assert '@@' not in html
(out/'Stack.html').write_text(html)
print('Offline workbench', out/'Stack.html', len(html.encode()), 'bytes')
