"""Verify retained C timings or import a captured C status line and T response."""
import csv
from math import ceil
from pathlib import Path
import struct
import sys

here = Path(__file__).resolve().parent
fields = 'case mode first total bytes reads events late lag gap active stack'.split()


def capture(out, *logs):
    # The operator stores one 'mode=...' line and one trace per successful request.
    runs, trace = [], []
    for path in logs:
        for line in path.read_text().splitlines():
            if " b'mode=" not in line:
                continue
            name, values = line.rstrip("'").split(" b'", 1)
            row = dict(item.split('=') for item in values.split())
            row['case'] = name
            assert name.isalnum() and name not in {r['case'] for r in runs}
            runs.append(row)
            raw = (path.parent / (name + '.trace')).read_bytes()
            assert len(raw) == 4 * int(row['reads'])
            for i, (word,) in enumerate(struct.iter_unpack('<I', raw)):
                trace.append((name, i, word >> 24, word & 0xffffff))
    with (out / 'runs.csv').open('x') as stream:
        writer = csv.DictWriter(stream, fields, lineterminator='\n')
        writer.writeheader()
        writer.writerows(runs)
    with (out / 'reads.csv').open('x') as stream:
        writer = csv.writer(stream, lineterminator='\n')
        writer.writerow(['case', 'index', 'sectors', 'us'])
        writer.writerows(trace)


def report(root):
    with (root / 'reads.csv').open() as stream:
        data = list(csv.DictReader(stream))
    with (root / 'runs.csv').open() as stream:
        runs = list(csv.DictReader(stream))
    print('case reads sectors sum_us p50_us p95_us p99_us max_us events late max_lag_us')
    assert len({r['case'] for r in runs}) == len(runs) > 0
    assert {r['case'] for r in runs} == {r['case'] for r in data}
    for r in runs:
        name = r['case']
        rows = [d for d in data if d['case'] == name]
        assert [int(d['index']) for d in rows] == list(range(int(r['reads'])))
        sectors = [int(d['sectors']) for d in rows]
        times = sorted(int(d['us']) for d in rows)
        assert 1 <= min(sectors) <= max(sectors) <= 4
        assert 0 < times[0] and sum(times) <= int(r['total'])
        assert 0 < int(r['first']) < int(r['total']) and int(r['active']) == 0
        assert abs(ceil(int(r['total']) / 1000) - int(r['events'])) <= 1
        assert 0 < int(r['stack']) < 8192
        assert r['mode'] in ('Q', 'S')
        if r['mode'] == 'S':
            assert int(r['total']) >= int(r['bytes']) * 10_000_000 / 115300
        percentiles = (times[ceil(len(times) * q / 100) - 1] for q in (50, 95, 99, 100))
        print(name, len(times), sum(sectors), sum(times), *percentiles,
              r['events'], r['late'], r['lag'])


if __name__ == '__main__':
    if len(sys.argv) > 2:
        capture(*map(Path, sys.argv[1:]))
    report(Path(sys.argv[1]) if len(sys.argv) > 1 else here / 'usb')
