"""Read only pinned, public numerical records. No performance takes or device APIs."""
import csv
import hashlib
import json
import math
import re
from pathlib import Path

labs = Path('../..')
out = Path('../build/r21')
out.mkdir(parents=True, exist_ok=True)
pins = json.loads(Path('pins.json').read_text())
for name, (rev, digest) in pins.items():
    if hashlib.sha256((labs / name).read_bytes()).hexdigest() != digest:
        raise SystemExit(f'Expected {name} at {rev}. Check pins.json before rebuilding.')


def save(name, value):
    path = out / name
    if not path.exists() or path.read_text() != value:
        path.write_text(value)


def read(name):
    assert name in pins
    return json.loads((labs / name).read_text())


def prior():
    takes = []
    for take in read('audio-buffers/docs/results/r02.json')['takes']:
        boards = list(take['boards'][i] for i in 'ABC')
        metrics = take['metrics']
        assert metrics['frames'] == 240000 and metrics['sample_rate'] == 48000
        takes.append(dict(lead=metrics['lead'], slow=take['stress'], hash=take['pcm_sha256'],
                          misses=boards[1]['tx_late'], jobs=[r['work_us'] for r in boards],
                          delays=[metrics['note_to_dry_frames'], metrics['note_to_echo_frames']]))
    with (labs / 'audio-buffers/docs/results/score.csv').open() as f:
        score = [list(map(int, row)) for row in list(csv.reader(f))[1:]]
    assert len(takes) == 21 and len(score) == 48
    log = (labs / 'stack-boot/r23/handback.txt').read_text()
    sha = re.search(r'201 SHA256 (\w{64}) different frames 0 max error 0', log)[1]
    result = re.search(r'loss=C stale=0 missing=(\d+) first=(\d+) resumed=(\d+) wet=(\d+) repeatFrame=(\d+).* changed=(\d+) zeroAgainstNonzero=(\d+)', log)
    recovery = dict(zip(('missing', 'cut', 'back', 'wet', 'repeat', 'changed', 'zeros'),
                        map(int, result.groups())))
    assert 'quiet=230' in log
    return dict(takes=takes, score=score, loss=dict(hash=sha, **recovery))


def router():
    # Keep R10 dispatch order for ties. Offset the entire batch by 400 ms
    # to leave the usual R02 pre-roll, with no change to the original offsets.
    events = read('virtual-rig/docs/browser.json')['replay']
    trace = []
    commands = []
    for e in events:
        frame = (e['due'] - events[0]['due']) * 48
        assert frame % 32 == 0 and e['kind'] == 'received'
        k = 600 + int(frame // 32)
        trace.append([k, e['seq'], e['from'], e['to'], e['bytes']])
        if e['to'] == 'voices':
            commands.append('    {' + ', '.join(map(str, [k, *e['bytes']])) + '},')
    assert len(trace) == 36 and len(commands) == 18
    assert all(a[1] < b[1] and a[0] <= b[0] for a, b in zip(trace, trace[1:]))
    save('phrase.hpp',
        'constexpr struct { unsigned slot; uint8_t status, pitch, velocity; } tabNotes[] = {\n'
        + '\n'.join(commands) + '\n};\n')
    trials = read('virtual-rig/docs/timing-render.json')['trials']
    errors = {}
    for port in ['voices', 'pads']:
        jitter = sorted(abs(x - y) for t in trials for run in t['midi'][port]['delaysMs']
                        for x, y in zip(run, run[1:]))
        assert len(jitter) == 153
        errors[port] = round(jitter[math.ceil(0.95 * len(jitter)) - 1], 1)
    return dict(trace=trace, p95=errors)


def optics():
    # Compare recorded LED requests to statistics only. Never invoke R20.
    pairs = {}
    for name in ['hardware', 'walk', 'clear']:
        fixture = read(f'apc-emulator/fixtures/{name}.json')
        assert fixture['portId'] == 1
        source = 'observed' if name == 'hardware' else name
        rows = (labs / f'apc-emulator/hardware/{source}.jsonl').read_text().splitlines()
        observations = [json.loads(row) for row in rows if '"name"' in row]
        for request, observed in zip(fixture['frames'], observations, strict=True):
            assert request['name'] == observed['name'] and len(observed['samples']) == 2
            pairs[name, request['name']] = request, observed
    corners = []
    for ms in range(2000, 10000, 2000):
        request, observed = pairs['hardware', f'corner-{ms}']
        status, pad, colour = request['messages'][-1]
        assert status == 150 and colour and all(v.index(max(v)) == pad for v in observed['delta'])
        corners.append(pad)
    centres = []
    for i in range(40):
        request, observed = pairs['walk', f'single-{i}']
        a, b = [v['spot'] for v in observed['samples']]
        assert request['expected'] == [i] and math.dist(a[:2], b[:2]) <= 5 and min(a[2], b[2]) >= 150
        for x, y in [a[:2], b[:2]]:
            if i % 8:
                assert x > centres[i-1][0] and y < centres[i-1][1]
            if i >= 8:
                assert x < centres[i-8][0] and y < centres[i-8][1]
        centres.append(a[:2])
    for step in ['off-1', 'off-7', 'zero-7', 'zero-1', 'rgb-only', 'rgb-only-repeat']:
        request, observed = pairs['clear', step]
        if step.startswith('off'):
            assert request['expected'] == [] and all(min(s['red']) > 70 for s in observed['samples'])
        else:
            assert all(s['max'] < 25 for s in observed['samples'])
    log = (labs / 'probe-hub/docs/results/strip.log').read_text()
    strip = re.findall(r'led([RGB])(\d\d) ack', log)
    assert set(strip) == {(c, f'{i:02}') for i in range(22) for c in 'RGB'}
    assert '128×64' in (labs / 'probe-hub/docs/quiet-bench-results.md').read_text()
    return dict(pairs=len(pairs), corners=corners, positions=len(centres), strip=len(strip))


data = {**prior(), 'router': router(), 'led': optics()}
save('inputs.json', json.dumps(data, separators=(',', ':')))
print(f"{len(pins)} pins verified. R10 p95 interval error (ms) {data['router']['p95']}. "
      f"Retained LED comparisons {data['led']}")
