import base64, csv, json
from pathlib import Path
src = Path(__file__).resolve().parent
with (src/'golden.csv').open() as f:
    inputs = [row[:3] for row in csv.reader(f) if row[3]=='0']
wasm = base64.b64encode((src/'build/clock.wasm').read_bytes()).decode()
out = src.parent/'dist/clock'
out.mkdir(parents=True, exist_ok=True)
(out/'index.html').write_text((src/'page.html').read_text().replace('WASM64',wasm).replace('INPUTS',json.dumps(inputs)))
