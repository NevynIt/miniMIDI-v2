"""Pack only the isolated runner and its digital evidence. Verify it without NODE_PATH."""
from hashlib import sha256
from pathlib import Path
from tempfile import TemporaryDirectory
from zipfile import ZipFile, ZIP_DEFLATED
import json
import os
import subprocess

root = Path('../build/r11')
target = root / 'miniMIDI-R11.zip'
prefix = 'miniMIDI-R11/'
# The JS implementation in the installed Labs runner includes ws 8.17.1.
# Keep the original module intact with its notices. No browser binaries.
locate = """
const {createRequire} = require('node:module')
const pw = createRequire(require.resolve('playwright'))
console.log(pw.resolve('playwright-core/package.json'))
"""
package = Path(subprocess.check_output(['node', '-e', locate], text=True).strip())
if json.loads(package.read_text())['version'] != '1.51.0':
    raise SystemExit('Bundle requires the pinned Playwright Core 1.51.0')
vendor = {
    'LICENSE': '45873d00a0dd243596deb4aa23b2493b3d1f0671921bf2538ea431d7380220eb',
    'NOTICE': '6d602191187b35b9b01d2cffa01c8469c2c8d9de8a96f1bf868e0f264f51c81d',
    'ThirdPartyNotices.txt': '481365fc2fc6634aee0f9e6651c04ce5e816d4f1f065661edc5192ad844f7b14',
    'lib/utilsBundleImpl/index.js': '672b9141fc7ccea86fd8c0dd4e128e3701d50ef172a46b6eeac9ce84b47c6b1a',
}
web = ['web/' + p.name for p in Path('web').iterdir() if p.is_file()]
web += [p['output'] for p in json.loads(Path('pins.json').read_text()).values()
        if p['output'].startswith('web/')]
web += ['web/ports.js', 'web/phrase.js', 'web/sequencer.js', 'web/studio.mjs', 'web/sound.js', 'web/sound.css']
with ZipFile(target, 'w', compression=ZIP_DEFLATED) as out:
    for name in sorted(web + ['server.mjs', 'room.mjs', 'package.json', 'LICENSE',
                               'GRIDPICO-LICENSE', 'unit.mjs', 'fixtures/gestures.json']):
        out.write(root / name, prefix + name)
    for name in ['README.md', 'pins.json', 'results/timing.json']:
        out.write(name, prefix + name)
    for name, digest in vendor.items():
        data = (package.parent / name).read_bytes()
        if sha256(data).hexdigest() != digest:
            raise SystemExit('Unexpected Playwright Core input ' + name)
        out.writestr(prefix + 'vendor/playwright-core/' +
                     ('utilsBundleImpl.cjs' if name.endswith('.js') else name), data)

smoke = """
import {listen} from './server.mjs'
import assert from 'node:assert/strict'
import {once} from 'node:events'
import wsBundle from './vendor/playwright-core/utilsBundleImpl.cjs'
const app=await listen()
try {
  assert.equal((await fetch(app.url)).status,200)
  assert.equal((await fetch(app.url+'studio.mjs')).status,200)
  assert.equal((await fetch(app.url+'r10/')).status,404)
  assert.equal((await fetch(app.url+'fixtures/gestures.json')).status,404)
  const socket=new wsBundle.ws(app.url.replace(/^http/,'ws')+'midi','minimidi.r11',
                               {origin:new URL(app.url).origin})
  await once(socket,'open')
  socket.send(JSON.stringify({type:'join',role:'controller'}))
  assert.equal(JSON.parse((await once(socket,'message'))[0]).type,'joined')
  socket.close()
  await once(socket,'close')
} finally { await app.stop() }
"""
with TemporaryDirectory() as scratch, ZipFile(target) as packed:
    packed.extractall(scratch)
    for args in [['unit.mjs'], ['--input-type=module', '-e', smoke]]:
        subprocess.run(['node', '--no-global-search-paths', *args], cwd=Path(scratch)/prefix,
                       env={**os.environ, 'NODE_PATH': ''}, timeout=15, check=True)
print('Verified', target, target.stat().st_size, 'bytes')
