"""Generate one portable section in the already hosted, allowlisted index."""
import base64, csv, json
from pathlib import Path
import sys
build = Path('build')
wasm = base64.b64encode((build/'trace.wasm').read_bytes()).decode()
with open('golden.csv') as f:
    rows = csv.reader(f)
    next(rows)
    golden = [list(map(int, row)) for row in rows]
body = Path('trace.html').read_text().replace('@@WASM@@',wasm).replace('@@GOLD@@',json.dumps(golden))
(build/'trace.html').write_text("""<!doctype html><html lang="en"><meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Block trace · miniMIDI</title>
<style>
*{box-sizing:border-box}body{--teal:#08685f;--mono:monospace;color:#172b32;font:16px/1.45 system-ui;max-width:1160px;margin:2em auto;padding:0 12px}
a{color:var(--teal);font-size:20px;text-decoration:none}button{padding:9px;cursor:pointer}
</style><a href="https://ai.dweomyr.it/minimidi" aria-label="miniMIDI Labs index"><span aria-hidden="true">▥</span> <b>miniMIDI</b> Labs</a>"""+body+"</html>")
if '--publish' in sys.argv:
    path = Path('../web/index.html')
    old = path.read_text()
    start, end = '<!-- FW-T05 -->', '<!-- /FW-T05 -->'
    if start not in old:
        anchor = '<main class="wrap">\n'
        assert old.count(anchor)==1
        old = old.replace(anchor,anchor+start+end+'\n')
    assert old.count(start)==old.count(end)==1
    page = old.split(start)[0]+start+'\n'+body+end+old.split(end)[1]
    tmp=path.with_suffix('.updating')
    tmp.write_text(page)
    tmp.replace(path)
