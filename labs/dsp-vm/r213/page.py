from pathlib import Path
from base64 import b64encode
Path('pulse213.html').write_text(Path('page.in').read_text()
    .replace('PACKAGE',Path('out/pulse.json').read_text())
    .replace('GOLDEN',str(list(map(int,Path('golden.txt').read_text().split()))))
    .replace('MODULE',b64encode(Path('out/test.wasm').read_bytes()).decode()))
