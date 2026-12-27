from pathlib import Path
import base64,sys
sys.path.insert(0,'tools')
from sound_header import with_sound
src=Path('r192')
Path("dist").mkdir(exist_ok=True)
html=with_sound((src/'index.html').read_text())
css=(src/'style.css').read_text()
credits=''
for name in ['Plex','Space']:
    css=css.replace(name+'.woff2','data:font/woff2;base64,'+base64.b64encode(Path('web/fonts/'+name+'.woff2').read_bytes()).decode())
    credits+=Path('web/fonts/'+name+'-LICENSE.txt').read_text()
html=html.replace('<link rel="stylesheet" href="style.css">','<style>'+css+'</style>').replace('NOTICES',Path('../../LICENSE').read_text()+Path('r188/TOOLS-LICENSE').read_text()+credits)
for name in ['profile.js','page.js']:
    html=html.replace('<script src="'+name+'"></script>','<script>'+(src/name).read_text()+'</script>')
Path('dist/circuit.html').write_text(html.replace('CLOCK64',base64.b64encode((src/'clock.wasm').read_bytes()).decode()))
