"""Exercise the actual service executable against the pinned R164 action file."""
import hashlib
from pathlib import Path
import sys
from crossing import Engine

engine = Engine(sys.argv[1:] + ['--trace'])
pcm = bytearray()
ref = Path('../reference')


def ok(*commands):
    for cmd in commands:
        result = engine.call(cmd)
        assert result == 'ok', (cmd, result, engine.call('status'))


def raw(role, status, note, velocity):
    ok(f'midi {role} {status} {note} {velocity}')


def tap(port, key):
    raw(port, 144, key, 127)
    raw(port, 128, key, 0)


def page(port, index):
    tap(port, 98)
    tap(port, (4 - index // 8) * 8 + index % 8)


def advance(frame):
    assert frame >= len(pcm) // 4
    while frame > len(pcm) // 4:
        _, good, data = engine.block(min(240, frame - len(pcm) // 4))
        assert good
        pcm.extend(data)


def load(data):
    assert engine.call(f'load {len(data)}', data) == 'ok'


for line in (ref / 'actions.inc').read_text().splitlines():
    if not line.startswith('X('):
        continue
    at, action, *args = line[2:-1].split(',')
    advance(int(at))
    if action == 'Start':
        load((ref / 'Crossing.mmp').read_bytes())
    elif action == 'Connect':
        for role in range(101, 107):
            ok(f'attach {role}')
        assert engine.call('attach 101').startswith('error')
    elif action == 'Patch':
        page(103, 12)
        tap(103, 25)
        tap(103, 0)
        page(106, 6)
        tap(106, 26)
        assert engine.binary('lights 0')[221:223] != engine.binary('lights 1')[221:223]
    elif action == 'Follow':
        page(103, 4)
        page(106, 11)
        tap(103, 6)
        tap(103, 91)
    elif action == 'Paint':
        step = int(args[0]) - 1
        a, b = engine.binary('lights 0'), engine.binary('lights 1')
        assert a[4 * (32 + step//4) + 3] == a[4 * (8*(step%4)+2) + 3] == 3
        assert b[4 * (8 + step) + 3] == 3
        print('frame', at, 'Steps and Detail', step + 1)
    elif action == 'Edit':
        raw(102, 144, 71, 117)
        raw(103, 128, 10, 0)
        raw(102, 128, 71, 0)
    elif action == 'Browse':
        tap(103, 81)
        tap(103, 5)
    elif action == 'Refuse':
        result = engine.call('activate 3')
        assert result.startswith('error')
        print('fourth load', result)
    elif action == 'Exchange':
        ok('streams 3')
        saved = engine.binary('save')
        load(saved)
        ok('enable', 'loop')
        advance(352000)
        ok('unloop', 'undo', 'loop')
        advance(400000)
        ok('unloop')
    else:
        commands = {
            'Enable': ['enable'], 'Load': ['activate ' + ' '.join(args)],
            'Note': ['local ' + ' '.join(args)],
            'Raw': ['midi ' + ' '.join(args)], 'Jump': ['seek ' + ' '.join(args)],
            'Record': ['play', 'arm 2'], 'End': ['end', 'stop'],
            'Print': ['streams 3', 'print 48000', 'play'], 'StopScore': ['stop'],
            'Free': ['stop', 'streams 0', 'disable 1', 'disable 2', 'disable 10'],
            'Dub': ['program 3 4', 'dub'], 'Loop': ['disable 3'],
            'Recover': ['unloop', 'activate 1', 'activate 2', 'activate 10'],
            'Unplug': ['detach 101'], 'Retry': ['disable 2', 'activate 3', 'attach 101'],
            'Panic': ['panic'], 'Resume': ['resume', 'enable']
        }
        ok(*commands[action])

for name, data in [('events.bin', engine.binary('trace')), ('take.pcm', pcm), ('After.mmp', saved)]:
    gold = Path(name).read_bytes()
    if name == 'After.mmp':
        Path('LinuxAfter.mmp').write_bytes(data)
    assert data == gold, (name, len(data), next((i for i, pair in enumerate(zip(data, gold))
                                                if pair[0] != pair[1]), None))
    print('service exact', name, len(data), hashlib.sha256(data).hexdigest())
engine.close()
