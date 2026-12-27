from pathlib import Path
import base64
Path('index.html').write_text(Path('page.in').read_text().replace('WASM',base64.b64encode(Path('synth.wasm').read_bytes()).decode()).replace('EXAMPLE',str(list(Path('example.cpb').read_bytes()))))
