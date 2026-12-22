import os,subprocess
from pathlib import Path
import base64,json
def read(n):return Path(n).read_text()
env=dict(os.environ)
if Path('/opt/emsdk/upstream/emscripten/node_modules').is_dir():env['NODE_PATH']='/opt/emsdk/upstream/emscripten/node_modules'
android=subprocess.check_output(['node','controller.cjs'],env=env,text=True)
for web in [True,False]:
    worker=read('worker.js') if web else ''
    wasm=base64.b64encode(Path('out/pocket.wasm').read_bytes()).decode() if web else ''
    script=f'const WORKER={json.dumps(worker)},WASM="{wasm}";\n'+read('pocket.js')
    html=read('page.html').replace('/*LOGIC*/',script).replace('/*CONTROLLER*/',(read('apc-key-25.js') if web else android).replace('@container (max-width: 739px)','@container (max-width: 545px)'))
    if not web:html=html.replace('if(native)Pocket.ready();',read('legacy.js')+'\nif(apc.releaseAll)Pocket.ready();')
    Path('out/index.html' if web else 'app/assets/index.html').write_text(html)
