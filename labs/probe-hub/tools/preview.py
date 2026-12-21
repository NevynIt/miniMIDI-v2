"""Keep one shared browser preview in the allow-listed, standalone HTML assets."""

from pathlib import Path
import sys

lab = Path(__file__).resolve().parents[1]
script = (lab / 'tools/preview.js').read_text()
assert '</script' not in script.lower()
begin, end = '<script data-sound>', '</script>'
for relative in ('web/index.html', 'web/simulator.html', 'web/inspector.html', 'docs/bench-map.html'):
    path = lab / relative
    text = path.read_text()
    assert text.count(begin) == 1, path
    before, tail = text.split(begin)
    content, after = tail.split(end, 1)
    if '--check' in sys.argv:
        if content != '\n' + script:
            sys.exit(f'Rebuild {relative} with python3 tools/preview.py')
    else:
        path.write_text(before + begin + '\n' + script + end + after)
