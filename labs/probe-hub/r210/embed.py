import base64,sys
from pathlib import Path
panel=Path('panel.html').read_text().replace('@@CONTROL@@',base64.b64encode(Path('build/controls.wasm').read_bytes()).decode())
Path('build/controls.html').write_text('''<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>Control trace · miniMIDI</title><style>*{box-sizing:border-box}body{--teal:#08685f;--mono:monospace;color:#172b32;font:16px/1.45 system-ui;max-width:1160px;margin:2em auto;padding:0 12px}a{color:var(--teal);font-size:20px;text-decoration:none}button{padding:9px;cursor:pointer}</style>
<a href="https://ai.dweomyr.it/minimidi" aria-label="miniMIDI Labs index">▥ <b>miniMIDI</b> Labs</a>'''+panel+'</html>')
if '--publish' in sys.argv:
    path=Path('../web/index.html')
    old=path.read_text()
    start,end='<!-- FW-HAL-CONTROL -->','<!-- /FW-HAL-CONTROL -->'
    if start not in old:
        anchor='<!-- FW-T05 -->'
        assert old.count(anchor)==1
        old=old.replace(anchor,start+end+'\n'+anchor)
    assert old.count(start)==old.count(end)==1
    temp=path.with_suffix('.updating')
    temp.write_text(old.split(start)[0]+start+'\n'+panel+end+old.split(end)[1])
    temp.replace(path)
