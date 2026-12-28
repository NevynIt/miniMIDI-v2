from pathlib import Path
import base64,zipfile
out=Path('../../web/V04')
out.mkdir(exist_ok=True)
page=Path('view.html').read_text().replace('@WASM@',base64.b64encode(Path('run.wasm').read_bytes()).decode())
(out/'index.html').write_text(page)
with zipfile.ZipFile(out/'source.zip','w') as z:
    for name in 'README.md CHECKS.md dma.cpp sim.cpp range.hpp golden.csv evidence.txt handoff.json pins.py check.sh verify.cjs run.wasm view.html publish.py browser.cjs'.split():
        data=Path(name).read_bytes()
        z.writestr(zipfile.ZipInfo(name),data)
        if name in page:(out/name).write_bytes(data)
