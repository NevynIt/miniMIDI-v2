"""Bundle the existing Sequencer UI with the shared browser-only I/O adapter."""
from pathlib import Path
import shutil

web, lib, seq = Path('web'), Path('web/lib'), Path('../sequencer/web')
shutil.copytree(seq/'fonts',lib/'fonts',dirs_exist_ok=True)
shutil.copyfile(seq/'style.css',lib/'score.css')

def section(text, start, end, replacement):
    left = text.index(start)
    right = text.index(end, left)
    return text[:left] + replacement + text[right:]

def replace(text, old, new):
    if text.count(old) != 1:
        raise ValueError(f'Sequencer adapter expects exactly one {old!r}')
    return text.replace(old, new)

app = (seq/'app.js').read_text()
# The standalone score uses a global opt-in. The rig also has a mix mute.
app = replace(app, 'const icons = {', """const icons = {
  speaker: 'M3 9H7L12 5V19L7 15H3ZM16 8Q20 12 16 16M19 5Q25 12 19 19',
  silent: 'M3 9H7L12 5V19L7 15H3ZM16 9L22 15M22 9L16 15',""")
app = section(app, 'function enable()', 'function flush()', Path('src/score.js').read_text() + '\n')
app = section(app, '    if (midiOutput &&', '    if (port === 5)', '')
app = section(app, 'function meter() {\n  const el', 'function ui(now)', '')
app = section(app, 'function volume()', 'function keyDown(', """
$('sound').onclick = () => window.rigPost({type:'master',value:+$('volume').value ? 0 : lastLevel})
$('volume').oninput = () => window.rigPost({type:'master',value:+$('volume').value})
""")
app = replace(app,'  if (res.result[0] >= 3)',"""
  if (before && (before.time[3] !== S.time[3] || before.time[6] !== S.time[6]))
    window.rigPost?.({type:'running', playing:S.time[3], recording:S.time[6] >= 0})
  if (res.result[0] >= 3)""")
app = section(app, 'async function renderAudio(', "$('help').onclick", '')
app = section(app, 'WAV renders', '</dl>', 'The master controls the shared performance mix.</dd>\n')
app = section(app, 'function wire()', 'createSequencer()\n  .then', '')
app = replace(app, 'setInterval(flush, 9);', 'attachRig();')
(lib/'score.js').write_text(app)

body = (seq/'index.html').read_text().split('<body>')[1].split('<script')[0]
body = section(body, '<a class="brand"', '<div class="project">', '<strong>Sequencer</strong>\n  ')
body = section(body, '<button id="bounce"', '<input type="file"', '')
body = section(body, '<button id="midi"', '<span class="engine">', '<a id="captureStatus" href="patchbay.html" target="_blank"></a><button hidden id="panic"></button>')
body = replace(body, '<input id="volume"', '<button class="icon flat" id="sound" title="Mute mix" aria-label="Mute mix"></button><input id="volume"')
body = replace(body, 'max="100" value="74"', 'max="127" value="74"')
body = replace(body, 'Master waveform','Stereo peak history')
body += '<script src="lib/engine.js"></script><script src="lib/score.js"></script>'

pages = dict(home='Rig',apc='APC Key 25',sequencer='Sequencer',patchbay='Patchbay',mixer='Mixer',synth='Players')
shell = Path('src/shell.html').read_text()
for page, title in pages.items():
    nav = []
    for name, label in pages.items():
        href = './' if name == 'home' else name+'.html'
        if name == page:
            nav.append(f'<span aria-current="page">{label}</span>')
        else:
            nav.append(f'<a href="{href}" target="_blank" rel="noopener">{label}</a>')
    content = '<main id="rig" class="rig"></main>'
    style = ''
    if page == 'sequencer':
        content = '<script src="surfaces/bridge.js"></script>' + body
        style = '<link rel="stylesheet" href="lib/score.css">'
    if page == 'apc':
        for name in ['apc-key-25', 'surfaces/bridge', 'surfaces/controller', 'surfaces/pages', 'surfaces/labels']:
            content += f'<script src="{name}.js"></script>'
    html = shell.replace('@title',title).replace('@page',page).replace('@nav',''.join(nav))
    (web/('index.html' if page == 'home' else page+'.html')).write_text(
        html.replace('@body',content).replace('@style', style))
