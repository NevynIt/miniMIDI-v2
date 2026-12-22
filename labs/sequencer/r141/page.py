"""Package the rendered deck for offline use and the local lab."""
import base64
from pathlib import Path
import sys

sys.path.insert(0, str(Path("tools").resolve()))
from sound_header import with_sound

src, build = Path('r141'), Path('build/r141')
page = with_sound((src/'index.html').read_text())
css = (src/'style.css').read_text()
credits = ''
for font in ('Plex','Space'):
    fonts = Path('web/fonts')
    credits += '\n' + (fonts/f'{font}-LICENSE.txt').read_text()
    data = base64.b64encode((fonts/f'{font}.woff2').read_bytes()).decode()
    css = css.replace(font+'.woff2', 'data:font/woff2;base64,'+data)
page = page.replace('<link rel="stylesheet" href="style.css">',
                    '<style>'+css+'</style><!--\n'+credits.replace('--','—')+'\n-->')
for script in [build/'reel.js', src/'page.js']:
    page = page.replace(f'<script src="{script.name}"></script>',
                        '<script>\n'+script.read_text().replace('</script>',r'<\/script>')+'\n</script>')
(build/'Tape-relay.html').write_text(page)
if '--install' in sys.argv:
    Path('dist').mkdir(exist_ok=True)
    stage = build/'tape.new'
    stage.write_text(page)
    stage.replace('dist/tape.html')
