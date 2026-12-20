"""Bundle the workbench with local fonts, WASM and offline playback."""
from pathlib import Path
import base64, shutil

dist = Path('dist')
dist.mkdir(exist_ok=True)
for path in ('index.html','app.js','style.css','audio.js','fonts'):
    src = Path('web') / path
    if src.is_dir():shutil.copytree(src,dist/path,dirs_exist_ok=True)
    else:shutil.copyfile(src,dist/path)
shutil.copyfile('build/engine.js',dist/'engine.js')
# A fresh gallery checkout may lack the R46 source branch. Only offer the
# optional player when its verified bundle has been installed by make r47.
if not (dist / 'night8.html').exists():
    index = dist / 'index.html'
    index.write_text(''.join(line for line in index.read_text().splitlines(True) if 'class="night"' not in line))
css = (dist/'style.css').read_text()
for f in (dist/'fonts').glob('*.woff2'):
    css=css.replace('fonts/'+f.name,'data:font/woff2;base64,'+base64.b64encode(f.read_bytes()).decode())
credits = '\n'.join(f.read_text() for f in (dist/'fonts').glob('*.txt'))
html=(dist/'index.html').read_text().replace('<link rel="stylesheet" href="style.css">','<style>'+css+'</style>')
html=html.replace('</head>','<!--\n'+credits+'\n-->\n</head>')
for script in ('engine.js','audio.js','app.js'):
    html=html.replace('<script src="'+script+'"></script>','<script>\n'+(dist/script).read_text().replace('</script>',r'<\/script>')+'\n</script>')
# The offline desk has no neighbouring pages.
html = ''.join(line for line in html.splitlines(True) if 'class="night"' not in line)
(dist/'miniMIDI-sequencer.html').write_text(html)
