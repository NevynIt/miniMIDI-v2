"""Validate R139 PLAY rows against R142. Export only matched scores.

No serial access. Accepts line-delimited JSON objects of numeric PLAY fields,
or validates the published space-delimited table with no arguments.
"""
import json
import re
import sys
from collections import defaultdict
from pathlib import Path

here = Path(__file__).parent
columns = (
    "patch mode n pages roll preload ms us attacks peak files cursors releases "
    "held active steals drop clip starve missing late firstMiss firstLate zero "
    "level crc reads bytes sectors p95 worst sector render schedule max io "
    "stack worker resident zones warnings"
).split()
oracle = {}
for i, line in enumerate((here.parent/'r142/vectors.txt').read_text().splitlines()[1:]):
    a = line.split()
    oracle[i//25, int(a[1]), int(a[2]) if a[1] != '3' else 1] = a
assert len(oracle) == 150
for (patch, mode, n), vector in oracle.items():
    if mode < 3:
        assert int(vector[3]) == int(vector[4]) == n
        if n>1:
            assert vector[-1] != oracle[patch,mode,n-1][-1]
published = here/'runs.txt'
build = len(sys.argv) > 1
rows = []
if build:
    for source in sys.argv[1:]:
        for line in Path(source).read_text().splitlines():
            raw = json.loads(line)
            assert raw['ok'] == '1'
            rows.append({k: str(raw[k]) for k in columns})
else:
    header, *data = published.read_text().splitlines()
    assert header.split() == columns + ['expected', 'clean']
    rows = [dict(zip(header.split(), line.split(), strict=True)) for line in data]

groups = defaultdict(list)
text = [' '.join(columns+['expected', 'clean'])]
for row in rows:
    assert re.fullmatch('[a-f0-9]{8}', row['crc'])
    a = {k:int(row[k]) for k in columns if k!='crc'}
    assert min(a.values())>=0
    patch, mode, n, pages = (a[k] for k in columns[:4])
    v = oracle[patch,mode,n]
    assert pages in (8,64) and a['roll']==(5 if pages==8 else 16)
    assert a['reads']<=4096 and a['p95']<65535 and a['p95']<=a['worst']
    assert a['ms']==4000 and a['us']>=4000000
    clean = int(row['crc']==v[-1] and row['attacks']==v[3] and row['peak']==v[4]
                and a['level'] and a['us']<=4001500 and not any(a[k] for k in
                'held active steals drop clip starve missing late zero'.split()))
    if not build:
        assert row['expected']==v[-1] and int(row['clean'])==clean
    text.append(' '.join([row[k] for k in columns]+[v[-1],str(clean)]))
    groups[pages,mode,patch,n].append(clean)
if build:
    published.write_text('\n'.join(text)+'\n')

print(len(rows), 'four-second runs')
for key in sorted({k[:3] for k in groups}):
    counts = {n:x for (*prefix,n),x in groups.items() if tuple(prefix)==key}
    print(*key, ' '.join(f'{n}×{sum(x)}/{len(x)}' for n,x in sorted(counts.items())))
    if not build and key[1]!=3:
        assert set(counts)==set(range(1,max(counts)+1))
        first = next((n for n in sorted(counts) if not all(counts[n])),9)
        assert first==1 or len(counts[first-1])>=3
        assert first==9 or len(counts[first])>=3

# Human-readable comparison. Only public, generated scores enter this table.
if not build:
    names = ('Tide', 'Straight', 'Octaves', 'Dense', 'Loop', 'Small')
    modes = ('Chord', 'Staggered', 'Shared region', 'Split crossings')
    report = [
        '# PiZero results by score', '',
        f'{len(rows)} four-second trials on microSD. Each row gives the worst value of each metric across the stated runs. Different trials can set different maxima. '
        'CPU columns show the percentage of four seconds spent rendering and scheduling requests on core 0, and inside sample reads on core 1. '
        'Refill includes the wait for the mixer to accept the page. Read bytes exclude preload. See [field definitions](README.md#reading-the-trials) and [every trial](runs.txt).',
    ]
    for pages,mode in ((8,0),(64,0),(64,1),(64,2),(64,3)):
        report.extend(['', f'## {modes[mode]} · {pages*2} KiB','',
        '| Preset | Notes | Clean | Voices | Beyond start | Files | Load ms | Read B | p95 ms | Max ms | CPU 0 % | CPU 1 % | Starved | Late |',
        '|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|'])
        for key in sorted(groups):
            if key[:2]!=(pages,mode):
                continue
            _,_,patch,n=key
            runs = [r for r in rows if tuple(int(r[k]) for k in ('pages','mode','patch','n'))==key]
            def peak(*fields):
                return max(sum(int(r[k]) for k in fields) for r in runs)
            fields=[names[patch],10 if mode==3 else n,
                    f'{sum(groups[key])}/{len(runs)}',peak('peak'),peak('cursors'),peak('files'),
                    f'{peak("preload")/1000:.2f}',f'{peak("bytes"):,}',
                    f'{peak("p95")/1000:.2f}',f'{peak("worst")/1000:.2f}',
                    f'{peak("render","schedule")/40000:.1f}',f'{peak("io")/40000:.1f}',
                    peak('starve'),peak('late')]
            report.append('| '+' | '.join(map(str,fields))+' |')
    (here/'measured.md').write_text('\n'.join(report)+'\n')

if not build:
    # Live notes are host-timed. Never compare their waveform with the dry
    # oracle, which assumes exact millisecond timestamps.
    keys, *log = (here/'midi.txt').read_text().splitlines()
    midi = defaultdict(list)
    for line in log:
        event = dict(zip(keys.split(), map(int,line.split()), strict=True))
        patch, count = event['patch'], event['notes']
        assert event['attacks']==event['peak']==event['off']==count
        assert event['level']>0 and not event['held'] and not event['active']
        passed = int(not any(event[k] for k in ('steals','drop','clip','starve','late')))
        assert event['passed']==passed
        midi[patch,count].append(passed)
    assert set(midi)=={(3,2),(3,4),(5,3),(4,5)}
    for (patch, count), status in midi.items():
        assert len(status)==3
        print('USB MIDI',names[patch],count,sum(status),'of',len(status))
