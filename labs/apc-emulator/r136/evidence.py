"""Export only aggregate counters from the private local rehearsal logs."""
from pathlib import Path
import csv
import sys

cache = Path(__file__).resolve().parents[1] / 'build/r136'
rows = csv.writer(sys.stdout, delimiter='\t', lineterminator='\n')
columns = {
    'UI': 'zones full bytes us sectors warn prefix',
    'PCM': 'notes hits high missing first max late clipped nz stereo hash read sectors worst steals dropped',
    'ISO': 'tx l r under dma misses'
}
rows.writerow(['trial'] + [group + '_' + key for group, keys in columns.items() for key in keys.split()])

def export(name, data):
    if not name or name.startswith('pedal'):
        return
    pcm = data['PCM']
    assert int(pcm['nz']) and all(pcm[k] == '0' for k in ('late', 'clipped', 'failed'))
    if name != 'eight simultaneous layers':
        assert pcm['missing'] == '0'
    if 'ISO' in data:
        iso = data['ISO']
        assert all(iso[k] == '0' for k in ('mode', 'alt', 'under', 'dma', 'misses', 'rx', 'closefail'))
        assert min(int(iso[k]) for k in ('l', 'r')) > 0
    rows.writerow([name] + [data.get(group, {}).get(k, '-') for group, keys in columns.items() for k in keys.split()])

for path in sys.argv[1:]:
    name = None
    data = {}
    for line in (cache / path).read_text().splitlines():
        if line.startswith('CASE '):
            export(name, data)
            name, data = line[5:], {}
        elif line.split(' ', 1)[0] in columns:
            group = line.split(' ', 1)[0]
            counters = dict(x.split('=', 1) for x in line.split() if '=' in x)
            if group != 'UI' or counters['phase'] == '5':
                data[group] = counters
    export(name, data)
