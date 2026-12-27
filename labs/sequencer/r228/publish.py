import base64
from pathlib import Path
src = Path(__file__).resolve().parent
wasm = base64.b64encode((src/'build/transport.wasm').read_bytes()).decode()
out = src.parent/'dist/transport'
out.mkdir(parents=True, exist_ok=True)
(out/'index.html').write_text((src/'page.html').read_text().replace('WASM64',wasm))
