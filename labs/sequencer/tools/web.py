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
css = (dist/'style.css').read_text()
for f in (dist/'fonts').glob('*.woff2'):
    css=css.replace('fonts/'+f.name,'data:font/woff2;base64,'+base64.b64encode(f.read_bytes()).decode())
credits = '\n'.join(f.read_text() for f in (dist/'fonts').glob('*.txt'))
html=(dist/'index.html').read_text().replace('<link rel="stylesheet" href="style.css">','<style>'+css+'</style>')
html=html.replace('</head>','<!--\n'+credits+'\n-->\n</head>')
for script in ('engine.js','audio.js','app.js'):
    html=html.replace('<script src="'+script+'"></script>','<script>\n'+(dist/script).read_text().replace('</script>',r'<\/script>')+'\n</script>')
(dist/'miniMIDI-sequencer.html').write_text(html)
