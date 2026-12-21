"""Reopen private FAT16 files and check both the score and every delivered MIDI event."""
import ctypes as c
from hashlib import sha256
import json
import os
from pathlib import Path
import struct
import sys
import tempfile
import zlib

out = Path(sys.argv[1]).resolve() / 'r91'
base = out.parent / 'r65'
original = base / 'NIGHT 8'
edited = base / 'replacement/JAZZ 90'
assert edited.is_dir(), 'Run R65 rehearse.py first'
engine = c.CDLL(str(out/(sys.argv[2] if len(sys.argv)>2 else 'engine.so')))
engine.action.restype = engine.state.restype = c.c_char_p
engine.trace.restype = c.c_void_p
engine.media.restype = c.c_bool
night = (base/'night.img').read_bytes()
expected = json.loads((original/'events.json').read_text())
score = (original/'song.sqc').read_bytes()
reference = '104d387fbc025ba55ab19858d317c6deb0e2fc9a0259c2eaac3f149ce7d84625'
steps, cuts, checks, trials = [], [], [], {}
images = {}
disk = None
identity = 0x210


def guard():
    if os.path.lexists('/tmp/minimidi-watch-20261219/STOP'):
        raise SystemExit('STOP')


def digest(data):
    return sha256(data).hexdigest()


def read():
    return os.pread(disk.fileno(), len(night), 0)


def opened(data):
    global disk
    if disk:
        disk.close()
    disk = tempfile.TemporaryFile(dir=out)
    assert disk.write(data) == 8 << 20
    disk.flush()
    assert engine.media(disk.fileno())


def current():
    return json.loads(engine.state())


def step(op, arg=0, expect='ok'):
    guard()
    if op == 0:
        opened(read())  # discard file handle, FatFs mount and application state
    result = engine.action(op, arg).decode()
    s = current()
    if expect is not None:
        assert result == expect, (op, arg, result, expect, s)
    row = dict(op=op, arg=arg, result=result, state=s, disk=digest(read()))
    steps.append(row)
    if op == 11:
        frames, count, attacks, peak, soft, samples, fallback, errors, clips, steals = s['meter']
        assert not any([fallback, errors, clips, steals]) and peak
        raw, final, log = [c.string_at(engine.trace(i), n)
                           for i, n in enumerate((frames*2, frames*2, count*20))]
        row['trace'] = list(map(digest, (raw, final, log)))
        midi = list(struct.iter_unpack('<5I', log))
        rig = s['rig']
        assert int.from_bytes(raw[:2], 'little') == 0
        if rig['song']['title'] == 'Night 8':
            assert (frames, count, attacks) == (737280, 350, 122)
            translated = []
            for at, track, status, a, b in expected:
                slot = rig['song']['binding'][track]
                target = (status & 240) | (rig['channels'][slot]-1)
                translated.append((at, track, target, rig['programs'][slot] if status >> 4 == 12 else a, b))
            assert midi == translated
            if rig['instrument'] == 'Soft Keys':
                assert soft and not samples and digest(raw) != reference
            else:
                assert samples and not soft and digest(raw) == reference
        else:
            assert (frames, count, attacks) == (230400, 24, 8)
    return s


def verify(name):
    guard()
    checks.append(name)
    print('PASS', name, flush=True)


def save_image(label):
    images[label] = read()
    steps.append(dict(keep=label))


def fresh(label):
    opened(images[label])
    steps.append(dict(reset=label))
    return step(0)


def render(name):
    s = step(11)
    assert not s['playing'] and not s['armed']
    data = dict(rig=s['rig'], meter=s['meter'], sha256=steps[-1]['trace'])
    if name in trials:
        assert trials[name] == data
    trials[name] = data
    return data


# R65's independent reader has no knowledge of the extension. Confirm every
# original file is byte-identical to the completed replacement fixture.
def compare_pack(name, folder, rig=None):
    old = c.CDLL(str(base/'test.so'))
    old.image.restype = old.buffer.restype = c.c_void_p
    old.act.restype = c.c_char_p
    c.memmove(old.image(), read(), len(night))
    assert old.act(b'start', b'', 1) in (b'ok', b'invalid')
    assert old.act(b'load', name.encode(), 0) == b'ok'
    paths = [p for p in folder.rglob('*') if p.is_file()]
    assert len(paths) == 18
    total = 0
    for p in paths:
        n = old.member(str(p.relative_to(folder)).encode())
        assert n == p.stat().st_size and c.string_at(old.buffer(), n) == p.read_bytes(), p
        total += n
    if rig:
        n = old.member(b'RIG.JSON')
        assert 0 < n <= 1024 and json.loads(c.string_at(old.buffer(), n)) == rig
        total += n
    return total


guard()
with (base/'night.img').open('rb') as f:
    assert not engine.media(f.fileno())  # even a valid named file is refused
opened(night)
assert engine.action(0, 0) == b'builtIn'
assert engine.action(17, 0) == b'ok'
images['day'] = read()
(out/'day.img').write_bytes(images['day'])
today = fresh('day')['rig']
assert today['song']['title'] == 'Daybreak' and today['channels'] == [5, 7, 12]
render('daybreak')
yesterday = step(1)['rig']
assert yesterday['song']['crc32'] == '%08x' % zlib.crc32(score)
assert yesterday['channels'] == [1, 2, 10] and yesterday['controls'] == [7, 10, 91]
assert yesterday['instrument'] == 'R46 sampler' and yesterday['effect'] == 'Ember'
source = render('yesterday')
assert read() == images['day']
s = step(2)
assert (s['boot'], s['source'], s['snapshot']) == ('DAYBREAK', 'DAYBREAK', 1)
assert s['rig'] == today
save_image('snapshot')
snapshot_bytes = compare_pack('JAZZ 90', edited, yesterday)
compare_pack('NIGHT 8', original)
verify('R65 replacement plus control map, all 18 original files and RIG.JSON')
for arg, error in [(0x21f, 'unbound'), (0x200, 'collision')]:
    s = step(4, arg, error)
    assert not s['plan'] and s['rig'] == today
    step(6, expect='preview')
for op in (4, 5):
    s = step(op, identity, 'ready')
    assert s['needs'] == (1 if op == 4 else 19)
    assert s['rig'] == today and s['plan'] and s['next'] != today
    step(7)
    assert step(6, expect='preview')['rig'] == today
for flag in (1, 2):
    step(4, identity, 'ready')
    step(15, flag)
    assert step(6, expect='busy')['rig'] == today
    step(15, 0)
step(4, identity, 'ready')
step(16, 7*256 + 66, 'unmapped')
assert step(16, 74*256 + 66)['rig']['level'] == 66
assert step(6, expect='stale')['rig']['level'] == 66
step(3)
assert read() == images['snapshot']
verify('Unassigned, duplicate, cancelled, playing, armed and stale plans write zero bytes')

s = step(4, 0x201, 'ready')
assert s['next']['song']['binding'] == [1, 0, 2]
step(6)
render('swapped')
step(3)
s = step(4, identity, 'ready')
remix = {**today, 'song': yesterday['song']}
assert s['next'] == remix
s = step(6)
assert s['rig'] == remix and s['dirty'] and s['boot'] == 'DAYBREAK'
assert read() == images['snapshot']
soft = render('selective')
assert soft['sha256'][2] != trials['swapped']['sha256'][2]
step(16, 7*256 + 66, 'unmapped')
step(16, 74*256 + 58)
assert step(16, 71*256+96)['rig']['monitor'] == 'aux'
assert step(16, 11*256+0)['rig']['record'] == 'musical'
step(16, 71*256+32)
assert step(16, 11*256+96)['rig'] == remix
s = step(8)
assert s['mix'] == 1 and not s['dirty'] and s['boot'] == 'DAYBREAK'
save_image('saved')
assert step(0)['rig'] == today
assert step(10)['rig'] == remix
render('selective')
verify('Only the song changes, including 106 program translations and two channel maps')
s = step(5, 0, 'ready')
assert s['next'] == yesterday
assert step(6)['rig'] == yesterday
assert read() == images['saved']
assert render('full') == source
step(16, 74*256 + 58, 'unmapped')
step(16, 7*256 + 72)
step(8, 0, 'replace')
assert read() == images['saved']
assert step(8, 1)['mix'] == 2
assert step(0)['rig'] == today
assert step(10)['rig'] == yesterday
render('full')
step(3)
step(4, identity, 'ready')
step(6)
for version in [3, 4]:
    s = step(8, 1)
    assert s['mix'] == version and s['rig'] == remix
    assert step(10)['rig'] == remix
render('selective')
verify('Full restore equals R46 PCM before level and R65 edit after level, replacement reread')
fresh('saved')
assert step(9, 1)['rig'] == today
s = step(0)
assert s['boot'] == 'REMIX' and s['rig'] == remix and not s['armed'] and not s['playing']
step(9, 2)
assert step(0)['rig'] == yesterday
step(9, 0)
assert step(0)['rig'] == today
verify('Explicit boot choice is independent of Apply and Save As, always stopped and disarmed')

for kind in (1, 2, 3, 4):
    fresh('snapshot')
    step(5, 0, 'ready')
    step(12, kind)  # damage after preview, before apply
    broken = read()
    reason = 'song' if kind == 2 else 'assets'
    assert step(6, expect=reason)['rig'] == today
    assert step(5, expect=reason)['rig'] == today
    assert step(9, 2, 'invalid')['boot'] == 'DAYBREAK'
    if kind == 2:
        step(4, identity, 'song')
        step(6, expect='preview')
        assert current()['rig'] == today
    else:
        step(4, identity, 'ready')
        assert step(6)['rig'] == remix
        render('selective')
    assert read() == broken
    if kind == 1:  # no Bells/Chime.wav, including while saving and restarting
        step(8)
        step(9, 1)
        assert step(0)['rig'] == remix
        render('selective')
    step(12, kind if kind != 1 else 0)
    step(5, 0, 'ready')
    assert step(6)['rig'] == yesterday
    render('full')
fresh('snapshot')
step(4, identity, 'ready')
step(12, 2)
assert step(6, expect='song')['rig'] == today
fresh('snapshot')
step(5, 0, 'ready')
step(14, 0, 'missing')
step(6, expect='preview')
step(8, 0, 'missing')
assert step(14, 1)['rig'] == today
assert read() == images['snapshot']
verify('Missing Chime, changed sample, corrupt rig or song, removal after preview and repair')

# Cut after part of the song, before/inside/after a seal, or on FAT mirror 2.
for task, label, command, argument in [('capture', 'day', 2, 0), ('save', 'snapshot', 8, 0),
                                       ('replace', 'saved', 8, 1), ('boot', 'saved', 9, 1)]:
    for fault in ([2, 3, 4] if task == 'boot' else [1, 2, 3, 4, 5]):
        fresh(label)
        if task == 'capture':
            step(1)
        if task in ('save', 'replace'):
            step(4 if task == 'save' else 5, identity, 'ready')
            step(6)
        before = current()
        step(13, fault)
        after = step(command, argument, None)
        status = steps[-1]['result']
        assert status in ['failed', 'uncertain'], (task, fault, status)
        assert after['dirty'] == before['dirty'] and after['rig'] == before['rig']
        stopped = read()
        booted = step(0)
        new = int(fault == 4)  # complete marker reached media but ack lost
        assert booted['writable'] == (fault != 5)
        assert booted['snapshot'] == before['snapshot'] + new*(task == 'capture')
        assert booted['mix'] == before['mix'] + new*(task in ('save', 'replace'))
        assert booted['boot'] == ('REMIX' if task == 'boot' and new else 'DAYBREAK')
        assert booted['rig'] == (remix if task == 'boot' and new else today)
        assert not booted['armed'] and not booted['playing']
        if not booted['writable']:
            step(8, 0, 'readOnly')
        if booted['snapshot']:
            step(5, 0, 'ready')
            step(7)
        if booted['mix']:
            assert step(10)['rig'] == (yesterday if task == 'replace' and new else remix)
        compare_pack('NIGHT 8', original)
        assert read() == stopped
        cuts.append(dict(task=task, fault=['', 'song193', 'before', 'torn256', 'lostAck', 'fat2'][fault],
                         sectorWrite=after['writes'], result=status, snapshot=booted['snapshot'],
                         remix=booted['mix'], boot=booted['boot'], writable=bool(booted['writable'])))
    verify('Interrupted '+task+' reopens only a verified generation')

assert len(cuts) == 18 and (base/'night.img').read_bytes() == night
disk.close()
arm = {name: dict(text_rodata=int(text), data_bss=int(ram), bank=int(bank))
       for name, text, ram, bank in (s.split() for s in (out/'arm.txt').read_text().splitlines())}
summary = dict(scoreBytes=len(score), scoreSHA256=digest(score), snapshotBytes=snapshot_bytes,
               meter=['frames', 'events', 'attacks', 'peak', 'softVoices', 'sampleVoices',
                      'fallbacks', 'errors', 'clips', 'cuts'],
               sha256Order=['monoS16BeforeLevel', 'monoS16AfterProcessing', 'deliveredMidiLE5xU32'],
               trials=trials, checks=checks, interruptions=cuts, arm=arm,
               commands=sum('op' in row for row in steps))
(out/'results.json').write_text(json.dumps(summary, indent=2)+'\n')
(out/'parity.json').write_text(json.dumps(steps, separators=(',', ':')))
print(summary['commands'], 'commands,', len(cuts), 'cuts,', len(score), 'score bytes,', snapshot_bytes, 'snapshot bytes')
