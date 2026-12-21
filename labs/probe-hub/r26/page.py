"""Assemble one local inspector. No server, npm or external assets."""
import base64
import json
from pathlib import Path

ui = Path(__file__).resolve().parent / "ui"
lab = ui.parents[1]
wasm = base64.b64encode((lab / 'build/r26/inspector.wasm').read_bytes()).decode()
timing = json.loads((ui.parent/'results/times.json').read_text())
js = '\n'.join((ui / f).read_text() for f in ('main.js','charts.js','preview.js','start.js'))
css = '\n'.join((ui / f).read_text() for f in ('style.css','narrow.css'))
js = js.replace('WASM_BASE64', wasm).replace('/*TIMES*/', json.dumps(timing, separators=(',',':')))
html = (ui/'page.html').read_text().replace('/*STYLE*/',css).replace('/*CODE*/',js)
html = html.replace('/*PREVIEW*/',(lab/'tools/preview.js').read_text())
(lab / 'web/inspector.html').write_text(html)
