"""Integration checks with the real parsers, including a private prose fixture."""
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory(dir=root) as tmp:
    work = Path(tmp)
    (work / 'documentation').mkdir()
    script = work / 'documentation/api.py'
    shutil.copy(root / 'documentation/api.py', script)
    shutil.copy(root / 'provenance.json', work)
    shutil.copytree(root / 'include', work / 'include')
    output = work / 'api.json'

    def extract(*args, expected=0):
        proc = subprocess.run([sys.executable, script, output, *args])
        assert proc.returncode == expected
        return json.loads(output.read_text())

    pilot = 'minimidi/windows.hpp'
    original = extract('--enforce', pilot)
    header = work / 'include' / pilot
    source = header.read_text()
    header.write_text('\n'.join(line for line in source.split('\n')
                                if '/// @param frame ' not in line
                                and '/// A PCM block occupies' not in line))
    broken = extract('--enforce', pilot, expected=1)
    gaps = [broken['declarations'][key]['missing']
            for key in broken['headers'][pilot]['declarations']]
    assert ['parameters/0'] in gaps and ['xml', 'prose'] in gaps
    header.write_text(source)
    assert original == extract()
    headers = original['headers']
    umbrella = 'minimidi/minimidi.hpp'
    assert set(headers[umbrella]['includes']) == set(headers) - {umbrella}
    rows = original['declarations']
    for key, row in rows.items():
        assert key == row['id']
        assert set(row['dependencies']) <= rows.keys()
        for child in row['members']:
            assert rows[child]['parent'] == key
    assert any(r['access'] == 'PRIVATE' for r in rows.values())
    assert any(r['kind'] == 'CLASS_TEMPLATE_PARTIAL_SPECIALIZATION' for r in rows.values())
    member = next(r for r in rows.values() if r['qualified'] == 'minimidi::timing::Entry::member')
    assert [t['name'] for t in member['templates']] == ['F','T','A']

    name = 'minimidi/sample.hpp'
    sample = work / 'include' / name
    sample.write_text(r"""/// Evaluate a note.
/// @tparam T Note type.
/// @param note Input note.
/// @return The value.
template<class T> int evaluate(T note);
""")
    documented = extract('--enforce', name)
    key, = documented['headers'][name]['declarations']
    assert not documented['declarations'][key]['missing']
    sample.write_text('\ntemplate<class T> int evaluate(T note);\nint evaluate(int note);\n')
    incomplete = extract('--enforce', name, expected=1)
    assert len(incomplete['headers'][name]['declarations']) == 2
    assert set(incomplete['declarations'][key]['missing']) == {
        'prose', 'templates/0', 'parameters/0', 'returns'}
