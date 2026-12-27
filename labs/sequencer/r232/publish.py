from pathlib import Path
import base64, sys
src=Path(__file__).resolve().parent
sys.path.insert(0,str(src.parent/'tools'))
from sound_header import with_sound
wasm=base64.b64encode((src/'build/tape.wasm').read_bytes()).decode()
reel=(src/'build/reel.js').read_text()
out=src.parent/'dist/sram'
out.mkdir(parents=True,exist_ok=True)
(out/'index.html').write_text(with_sound((src/'page.html').read_text()).replace('WASM64',wasm).replace('REEL_JS',reel))
