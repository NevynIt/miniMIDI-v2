"""Package the P85 lab with Pocket's pinned controller and AudioWorklet WASM."""
from pathlib import Path
import subprocess

root = Path(__file__).resolve().parent
destination = root / 'web' / 'index.html'
revision = '551788eb6a15abade4d79f2d77cad2c9a341b5d3'


def pocket(file):
    return subprocess.check_output(
        ['git', 'show', revision + ':labs/apc-emulator/' + file], cwd=root, text=True)


# Use the original build in the shared repository. A standalone handoff can
# refresh the same three marked inserts without a second checkout or network.
original = (root / '../../.git').exists() and subprocess.run(
    ['git', 'cat-file', '-e', revision], cwd=root, stderr=subprocess.DEVNULL).returncode == 0
if original:
    html = pocket('web/p85-wrap/index.html')
    notice = pocket('pocket/engine/NOTICE.TXT')
    html = html.replace('</body>', '<!-- Pocket engine notices\n' + notice + '\n-->\n</body>')
else:
    html = destination.read_text()

for filename in ['wrap.html', 'wrap.js', 'wrap-ui.js']:
    marker = '<!-- {} -->' if filename.endswith('html') else '/* {} */'
    begin = marker.format('begin ' + filename)
    end = marker.format('end ' + filename)
    if original:
        old = pocket('pocket/' + filename)
    else:
        old = html[html.index(begin):html.index(end) + len(end)]
    assert html.count(old) == 1, filename
    block = begin + '\n' + (root / filename).read_text() + end
    html = html.replace(old, block + ('\n' if original else ''), 1)

destination.parent.mkdir(exist_ok=True)
destination.write_text(html)
