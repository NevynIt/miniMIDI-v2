"""Circuit Tracks CPB. Offsets and slot indices are zero based."""
from hashlib import sha256
from pathlib import PurePosixPath
import re

SIZE, STRIDE = 340, 512
FIELDS = {}


def group(start, prefix, names):
    for i, item in enumerate(names.split()):
        name, *bounds = item.split('/')
        lo, hi = map(int, bounds or [0, 127])
        assert start+i not in FIELDS
        FIELDS[start+i] = (prefix+name, lo, hi)


group(16, '', 'category/0/14 genre/0/9')
group(32, '', 'mode/0/2 glide preGlide/52/76 octave/58/69')
for n in range(2):
    group(36+9*n, f'osc{n+1}.', 'wave/0/29 interpolation width sync density spread coarse fine bend/52/76')
    group(84+8*n, f'lfo{n+1}.', 'shape/0/37 phase/0/119 slew delay delaySync/0/35 rate rateSync/0/35')
group(54, 'mix.', 'osc1 osc2 ring noise pre/52/82 post/52/82')
group(60, 'filter.', 'routing/0/2 drive driveType/0/6 type/0/5 cutoff keyTrack resonance normalize envelope')
for n in range(3):
    group(69+5*n, f'env{n+1}.', ('delay' if n == 2 else 'velocity')+' attack decay sustain release')
group(100, 'drive.', 'level')
group(102, 'chorus.', 'level')
group(105, 'eq.', 'lowHzRaw lowGain midHzRaw midGain highHzRaw highGain')
group(116, 'drive.', 'type/0/6 compensation')
group(118, 'chorus.', 'type/0/1 rate sync/0/35 feedback depth delay')
for n in range(20):
    group(124+4*n, f'matrix{n+1}.', 'sourceA/0/12 sourceB/0/12 depth destination/0/17')
for n in range(8):
    base = 204+17*n
    group(base, f'macro{n+1}.', 'position')
    for j, letter in enumerate('ABCD'):
        group(base+1+4*j, f'macro{n+1}.{letter}.', 'destination/0/70 start end depth')


def index(path):
    parts = PurePosixPath(path).parts
    if len(parts) != 4 or parts[0] != 'Tracks' or parts[2] != 'Patches' or '..' in parts:
        raise ValueError('not a Tracks patch bank')
    match = re.fullmatch(r'(0[0-9]|1[0-5])_PATCHBANK\.cpb', parts[3])
    if not match:
        raise ValueError('unknown bank number')
    return int(match[1])


def inspect(data):
    if not isinstance(data, bytes):
        raise TypeError('immutable bytes required')
    count, remainder = divmod(len(data), STRIDE)
    if count > 7 or remainder != SIZE:
        raise ValueError('unknown length, preserve opaque')
    return tuple(data[i:i+SIZE] for i in range(0, len(data), STRIDE))


def decode(record):
    if len(record) != SIZE:
        raise ValueError('bad record length')
    result = {name: record[i] for i, (name, _, _) in FIELDS.items()}
    for n, offset in enumerate((91, 99), 1):
        for shift, name in enumerate(('once', 'keySync', 'common', 'delayTrigger', 'fade')):
            result[f'lfo{n}.{name}'] = (record[offset] >> shift) & (3 if shift == 4 else 1)
    return result


def edit(data, slot, offset, before, after):
    """Return a new file. Require an explicit existing record and old raw byte."""
    rows = inspect(data)
    if any(type(x) is not int for x in (slot, offset, before, after)):
        raise ValueError('integer arguments required')
    if not 0 <= slot < len(rows) or offset not in FIELDS:
        raise ValueError('missing slot or protected field')
    r = rows[slot]
    if not any(r) or max(r) > 127 or not all(32 <= c <= 126 for c in r[:16]):
        raise ValueError('unrecognized record, preserve opaque')
    if any(not low <= r[i] <= high for i, (_, low, high) in FIELDS.items()):
        raise ValueError('unfamiliar parameter range')
    _, low, high = FIELDS[offset]
    if before != r[offset] or not low <= after <= high:
        raise ValueError('stale preview or out of range')
    pos = STRIDE*slot+offset
    return data[:pos]+bytes([after])+data[pos+1:]


def digest(data):
    return sha256(data).hexdigest()
