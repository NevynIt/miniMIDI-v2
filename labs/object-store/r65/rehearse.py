"""One real FAT16 image, disposable copies. No block device handles."""
import ctypes as c
from hashlib import sha256
import subprocess
import json
import os
from pathlib import Path
import sys
import zlib

out = Path(sys.argv[1]).resolve()
ref = out / 'NIGHT 8'
lib = c.CDLL(str(out / 'test.so'))
lib.act.argtypes = [c.c_char_p, c.c_char_p, c.c_uint]
lib.act.restype = lib.label.restype = c.c_char_p
lib.image.restype = lib.buffer.restype = c.c_void_p
lib.seed.restype = lib.fill.restype = c.c_bool
disk, buf = lib.image(), lib.buffer()
size = 8 << 20
manifest = json.loads((ref / 'manifest.json').read_text())
payload = {f['path']: (ref / f['path']).read_bytes() for f in manifest['files']}
base = 'NIGHT 8'
copy = 'JAZZ 90'


def check_stop():
    if os.path.lexists('/tmp/minimidi-watch-20261219/STOP'):
        raise SystemExit('STOP')


def act(op, name='', n=0, expect='ok'):
    result = lib.act(op.encode(), name.encode(), n).decode()
    if expect is not None:
        assert result == expect, (op, name, n, result, expect)
    return result


def image():
    return c.string_at(disk, size)


def restore(data, expected='builtIn', volume=1):
    assert len(data) == size
    c.memmove(disk, data, size)
    act('start', n=volume, expect=expected)


def seed():
    blank = (out / 'blank.img').read_bytes()
    assert len(blank) == size
    c.memmove(disk, blank, size)
    dest = 'Sets/NIGHT 8/A'
    for d in ['Sets', 'Sets/NIGHT 8', dest, *(dest+'/'+p for p in ['Keys','Bells','Kit','Kit/Hits'])]:
        assert lib.seed(d.encode(), 0), d
    for p in [*payload, 'manifest.json']:
        data = (ref / p).read_bytes()
        assert 0 < len(data) <= 65536
        c.memmove(buf, data, len(data))
        assert lib.seed((dest+'/'+p).encode(), len(data)), p
    assert lib.seed(b'', 0)
    clean = image()
    restore(clean)
    act('load', base)
    assert image() == clean
    (out / 'night.img').write_bytes(clean)


check_stop()
if sys.argv[2:] == ['seed']:
    seed()
    sys.exit(0)

clean = (out / 'night.img').read_bytes()
get = lib.field
label = lambda slot: lib.label(slot).decode()
changed = 72 | 1 << 8 | 2 << 16 | 1 << 24
changed_again = 55 | 3 << 24
results = {'pack': 'a26b3941703abfce9aa8b159f024fb93729b49cc',
           'cases': [], 'interruptions': []}


def expect_state(name, revision, tone=100, dirty=False):
    packed = sum(get(i + 3) << (8*i) for i in range(4))
    got = (label(-2), get(2), packed, bool(get(7)))
    assert got == (name, revision, tone, dirty), got


def directory():
    return {label(i): get(20+i) for i in range(get(0))}


def expected(name, tone=100):
    p = json.loads(json.dumps(manifest))
    p['name'] = name
    p['mix']['levelPercent'] = tone & 255
    ports = ['musical', 'pc', 'keys', 'aux']
    p['settings'].update(recordStart='firstNote' if tone & 256 else 'play',
                         monitorInputs=ports[(tone >> 16) & 255], recordInputs=ports[tone >> 24])
    return {**payload, 'manifest.json': (json.dumps(p, indent=2)+'\n').encode()}


def verify(name, tone=100, dest=None):
    assert label(-2) == name and not get(8) and not get(9)
    for path, data in expected(name, tone).items():
        length = lib.member(path.encode())
        assert length == len(data) and c.string_at(buf, length) == data, (name, path, length)
        if dest:
            f = out / dest / name / path
            f.parent.mkdir(parents=True, exist_ok=True)
            f.write_bytes(c.string_at(buf, length))
    if dest and tone == 100:
        subprocess.run(['node', out/'labs/mmedia/r46/pack.mjs', 'verify', out/dest/name], check=True)


def log(name):
    check_stop()
    results['cases'].append(name)
    print('PASS', name, flush=True)


def unsaved(boot=base):
    assert label(-1) == boot
    expect_state(base, 1, changed, True)
    act('load', copy, expect='dirty' if get(1) else 'missing')


# Stock operations, mistyped filenames and disconnection never write a byte.
writes_before = get(16)
restore(clean)
assert directory() == {base: 1} and not label(-2) and not label(-1)
act('load', base)
verify(base, dest='original')
for op in ['play', 'arm', 'stop']:
    act(op)
act('edit', n=changed)
for bad in ['', ' ', ' JAZZ', 'JAZZ ', 'a', 'ABC/', 'A.B', '../NIGHT 8',
            "X');RUN()", 'COM1', 'AUX', 'NUL', 'A'*25, 'Café', 'A\tB']:
    act('preview', bad, expect='name')
for name in ['A'*24, 'JAZZ 91', copy]:
    act('preview', name, expect='new')
    act('cancel')
    act('save', expect='confirm')
act('preview', copy, expect='new')
act('replace', expect='confirm')
act('preview', copy, expect='new')
act('edit', n=changed_again)
act('save', expect='confirm')
act('restart', expect='builtIn')
assert not label(-2) and not get(8) and not get(9)
assert image() == clean and get(16) == writes_before
log('No autosave on load, edits, Play, Stop, cancel, stale preview or restart')

act('load', base)
act('boot', base)
only_base = image()
act('preview', copy, expect='new')
assert image() == only_base
act('save')
verify(copy, dest='renamed')
assert label(-1) == base
two = image()
act('restart')
verify(base)
act('load', copy)
act('preview', copy, expect='replace')
act('save', expect='confirm')
act('preview', copy, expect='replace')
act('cancel')
act('replace', expect='confirm')
assert image() == two
log('JAZZ 90 Save As and separate overwrite confirmation, unchanged NIGHT 8 boot')

act('boot', copy)
both = image()
act('restart')
verify(copy)
act('play')
act('arm')
act('edit', n=changed)
act('preview', copy, expect='replace')
act('replace')
v2 = image()
assert label(-1) == copy and get(10) == 2
act('restart')
expect_state(copy, 2, changed)
verify(copy, changed, dest='replacement')
act('load', base)
verify(base)
assert image() == v2
log('Replacement recalled by name, 18 files, independent inputs, mix, First note, stopped and unarmed')

restore(only_base, 'ok')
act('edit', n=changed)
act('preview', copy, expect='new')
act('eject', expect='missing')
act('save', expect='missing')
act('preview', copy, expect='missing')
act('boot', base, expect='missing')
unsaved('')
act('insert', n=2)
act('preview', copy, expect='stale')
act('save', expect='confirm')
unsaved()
act('insert', n=1)
act('save', expect='confirm')
unsaved()
assert image() == only_base
act('preview', copy, expect='new')
act('save')
verify(copy, changed)
act('eject', expect='missing')
act('restart', expect='missing')
assert not label(-2) and not get(8) and not get(9)
act('insert', n=1)
assert label(-1) == base and not label(-2)
act('load', copy)
verify(copy, changed)
log('Missing, remounted and substituted media, manual late load and deliberate retry')

restore(only_base, 'ok')
assert lib.fill()
act('edit', n=changed)
act('preview', copy, expect='new')
act('save', expect='full')
unsaved()
act('restart')
verify(base)
assert directory() == {base: 1}
log('FAT volume full, original recalled, edits kept until deliberate restart')

# Same-size corruption or a missing component invalidates an otherwise sealed
# pack. Stale data must not replace the live set or activate on restart.
for what in ['Kick', 'manifest', 'missing']:
    if what == 'missing':
        # Delete only the SFN entry for the source in the disposable image.
        pattern, offset = b'KICK    WAV', 0
    elif what == 'Kick':
        pattern, offset = payload['Kit/Hits/Kick.wav'][:192], 128
    else:
        pattern, offset = expected(base)['manifest.json'][:96], 43
    pos = only_base.index(pattern) + offset
    corrupted = bytearray(only_base)
    corrupted[pos] = 0xe5 if what == 'missing' else corrupted[pos] ^ 1
    restore(bytes(corrupted), 'invalid')
    assert not label(-2) and not get(8) and not get(9)
    act('load', base, expect='invalid')
    act('boot', base, expect='invalid')
    assert image() == corrupted
log('Same-size kick and manifest edits and missing WAV rejected, built-in fallback')

restore(only_base, 'ok')
act('edit', n=changed)
act('preview', copy, expect='new')
pos = only_base.index(payload['Kit/Hits/Kick.wav'][:192])+128
c.c_ubyte.from_address(disk+pos).value ^= 1
act('save', expect='invalid')
assert get(12) == 0
unsaved()
log('Source changed after preview, zero writes')

for mode, reason in [(1, 'failed'), (2, 'uncertain'), (3, 'uncertain'), (4, 'uncertain')]:
    restore(two, 'ok')
    act('edit', n=changed)
    act('preview', copy, expect='replace')
    act('replace', n=mode, expect=reason)
    unsaved()
    if mode != 4:
        assert directory()[copy] == 1
        act('preview', copy, expect='replace')
        act('replace')
    act('restart')
    verify(base)
    act('load', copy)
    expect_state(copy, 2, changed)
    verify(copy, changed)
log('Interrupted replacement keeps edits for retry, lost acknowledgement reopens a complete revision')

restore(both, 'ok')
act('edit', n=changed)
act('boot', base, 3, 'uncertain')
expect_state(copy, 1, changed, True)
act('restart')
verify(copy)
act('boot', base)
act('restart')
verify(base)
act('load', copy)
verify(copy)
log('Interrupted boot change preserves the previous choice, explicit retry changes only boot')

restore(two, 'ok')
act('edit', n=changed)
act('preview', copy, expect='replace')
act('replace', n=5, expect='failed')
unsaved()
assert not get(15)
locked = image()
act('preview', copy, expect='readOnly')
act('boot', copy, expect='readOnly')
assert image() == locked and get(12) == 0
act('restart')
verify(base)
act('load', copy)
verify(copy)
assert image() == locked
log('Divergent FATs force read-only recovery, no automatic repair')


def begin(kind, snapshot):
    restore(snapshot, 'ok')
    if kind == 'boot':
        return 'boot', copy
    act('edit', n=changed_again if kind == 'reuse' else changed)
    create = kind == 'create'
    act('preview', copy, expect='new' if create else 'replace')
    return ('save' if create else 'replace'), ''


def sweep(kind, snapshot):
    # Discover the boundaries of this exact FatFs build rather than guessing
    # which physical writes represent a directory, payload or commit marker.
    op, dest = begin(kind, snapshot)
    act(op, dest)
    count, syncs, seal = get(12), get(13), get(14)
    assert 0 < seal <= count
    before = after = split_fats = 0
    cuts = [(i, n) for i in range(1, count+1) for n in (0, 256)]
    cuts += [(seal, n) for n in (1, 508, 511, 512)]
    for i, n in cuts:
        if i % 16 == 1:
            check_stop()
        begin(kind, snapshot)
        lib.inject(i, n)
        committed = i > seal or (i == seal and n == 512)
        act(op, dest, expect='uncertain' if i >= seal else 'failed')
        assert get(12) == i
        if kind != 'boot':
            assert get(7) and get(3) == (55 if kind == 'reuse' else 72)
        mismatch = c.string_at(disk+512, 32*512) != c.string_at(disk+33*512, 32*512)
        split_fats += mismatch
        assert bool(get(15)) == (not mismatch)
        act('restart')
        assert not get(8) and not get(9)
        if mismatch:
            act('preview', copy, expect='readOnly')
            act('replace', expect='readOnly')
            act('boot', base, expect='readOnly')
            assert get(12) == 0
        if kind == 'boot':
            verify(copy if committed else base)
            assert directory() == {base: 1, copy: 1}
        else:
            assert label(-1) == (base if kind == 'create' else copy)
            if kind == 'create' and not committed:
                assert directory() == {base: 1}
            else:
                revision = {'create': 0, 'replace': 1, 'reuse': 2}[kind] + int(committed)
                assert directory() == {base: 1, copy: revision}, (kind, i, n, directory())
                act('load', copy)
                verify(copy, [0, 100 if kind != 'create' else changed, changed, changed_again][revision])
            act('load', base)
            verify(base)
        after += committed
        before += not committed
    row = dict(operation=kind, sectors=count, syncs=syncs, commitSector=seal,
               cuts=len(cuts), prior=before, complete=after, divergentFatCopies=split_fats)
    print('PASS', row, flush=True)
    results['interruptions'].append(row)


for kind, snapshot in [('create', only_base), ('replace', both), ('reuse', v2), ('boot', two)]:
    sweep(kind, snapshot)

results['manifests'] = {key: sha256(expected(name, tone)['manifest.json']).hexdigest()
    for key, name, tone in [('original', base, 100), ('renamed', copy, 100), ('replacement', copy, changed)]}
(out / 'results.json').write_text(json.dumps(results, indent=2)+'\n')


def replay():
    """A short deterministic handoff for a second implementation."""
    c.memmove(disk, clean, size)
    with (out / 'replay.jsonl').open('w') as stream:
        def step(op, name='', arg=0, status='ok'):
            before = get(16)
            act(op, name, arg, status)
            writes = get(16)-before
            if op not in ('save','replace','boot'):
                assert not writes
            row = dict(op=op, name=name, arg=arg, status=status, writes=writes,
                       current=label(-2), revision=get(2), boot=label(-1),
                       dirty=get(7), writable=get(15), tone=[get(i) for i in range(3, 7)],
                       files=directory(), sha256=sha256(image()).hexdigest())
            print(json.dumps(row, separators=(',', ':')), file=stream)
        step('start', arg=1, status='builtIn')
        step('load', base)
        step('boot', base)
        step('preview', copy, status='new')
        step('cancel')
        step('preview', copy, status='new')
        step('save')
        step('edit', arg=changed)
        step('preview', copy, status='replace')
        step('eject', status='missing')
        step('replace', status='missing')
        step('insert', arg=1)
        step('replace', status='confirm')
        for mode, status in [(1,'failed'), (2,'uncertain'), (3,'uncertain'), (0,'ok')]:
            step('preview', copy, status='replace')
            step('replace', arg=mode, status=status)
        step('restart')
        step('boot', copy, 3, 'uncertain')
        step('restart')
        step('boot', copy)
        step('restart')
        step('eject', status='missing')
        step('restart', status='missing')
        step('insert', arg=1)
        step('load', copy)
        step('edit', arg=changed_again)
        step('preview', copy, status='replace')
        step('replace', arg=4, status='uncertain')
        step('restart')
        step('preview', base, status='replace')
        step('replace', arg=5, status='failed')
        step('boot', base, status='readOnly')
        step('restart')


replay()
