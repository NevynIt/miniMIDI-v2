"""Bundle the workbench with local fonts, WASM and offline playback."""
from pathlib import Path
from sound_header import with_sound
import base64, shutil

dist = Path('dist')
dist.mkdir(exist_ok=True)
for path in ('app.js','style.css','audio.js','fonts'):
    src = Path('web') / path
    if src.is_dir():shutil.copytree(src,dist/path,dirs_exist_ok=True)
    else:shutil.copyfile(src,dist/path)
shutil.copyfile('build/engine.js',dist/'engine.js')
# A fresh gallery build has the two self-contained snapshots without the render toolchain.
for name in ('Afterimage.html', 'Afterimage-AB.html'):
    snapshot = Path('../../docs/showcase/demos/sequencer') / name
    if not (dist / name).exists() and snapshot.is_file():
        shutil.copyfile(snapshot, dist / name)
# Only link performances installed in this checkout. The single-file desk
# below must also work when moved away from the rest of the lab.
def performances(html, *, offline=False):
    first, rest = html.split('<div class="night-links">', 1)
    links, last = rest.split('</div>', 1)
    keep = [line for line in links.splitlines() if 'href="' in line and
            not offline and (dist / line.split('href="', 1)[1].split('"', 1)[0]).is_file()]
    if not keep:
        return first + last
    return (first + '<details class="night-links"><summary>Demos</summary>'
            '<nav aria-label="Sequencer demos">' + ''.join(keep) + '</nav></details>' + last)

index = dist/'index.html'
template = with_sound(Path('web/index.html').read_text())
index.write_text(performances(template))
css = (dist/'style.css').read_text()
for f in (dist/'fonts').glob('*.woff2'):
    css=css.replace('fonts/'+f.name,'data:font/woff2;base64,'+base64.b64encode(f.read_bytes()).decode())
credits = '\n'.join(f.read_text() for f in (dist/'fonts').glob('*.txt'))
html=performances(template, offline=True).replace('<link rel="stylesheet" href="style.css">','<style>'+css+'</style>')
html=html.replace('</head>','<!--\n'+credits+'\n-->\n</head>')
for script in ('engine.js','audio.js','app.js'):
    html=html.replace('<script src="'+script+'"></script>','<script>\n'+(dist/script).read_text().replace('</script>',r'<\/script>')+'\n</script>')
(dist/'miniMIDI-sequencer.html').write_text(html)
