from pathlib import Path
import base64
web=Path('../web')
shared=web/'r94'
html=Path('demo.html').read_text()
for key,path in [('EXTRA',Path('extra.html')),('TOOLS',Path('TOOLS-LICENSE')),('READER',Path('session.mjs')),('ZIP',Path('../r203/zip.js')),('CONTROLS',Path('controls.js')),('PREVIEW',web/'preview.js'),('SESSION',shared/'session.js'),('NOTICES',shared/'licenses.txt'),('LINK',Path('circuit.mjs'))]:
    html=html.replace('/*'+key+'*/',path.read_text())
import sys
if '--studio' in sys.argv:
    html=html.replace('</header>','</header><a style="color:inherit" href="./index.html">← Studio playlist</a>')
if '--gallery' in sys.argv:
    html=html.replace('href="/minimidi"','href="../../"')
print(html.replace('WASM64',base64.b64encode((shared/'engine.wasm').read_bytes()).decode()).rstrip())
