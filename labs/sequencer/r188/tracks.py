"""Lossless desktop adapter. Layout adapted from namirsab/circuit-tracks-tools
f064cee7fd9b (MIT, see TOOLS-LICENSE). No file access in Session.
"""
import argparse
import hashlib
import json
from pathlib import Path

SIZE = 160780
LABELS = 'Synth1 Synth2 Drum1 Drum2 Drum3 Drum4 MIDI1 MIDI2'.split()
TIMING = {'tempo': (52, 40, 240), 'swing': (53, 20, 80), 'swingRate': (54, 0, 35)}
SETTINGS = {'end': 31, 'start': 31, 'rate': 7, 'direction': 3}
SLOTS = {'pitch': 127, 'gate': 255, 'delay': 5, 'velocity': 127}
DRUMS = {'velocity': 127, 'probability': 7, 'sample': 255, 'hits': 63}


def digest(data):
    return hashlib.sha256(data).hexdigest()


def index(n, limit):
    if type(n) is not int or not 0 <= n < limit:
        raise ValueError(f'expected index 0..{limit-1}')
    return n


def settings(track, pattern):
    i = 8 * index(track, 8) + index(pattern, 8)
    if i < 16:
        return 0x664 + i * 3240
    if i < 48:
        return 0xcdf4 + (i-16) * 1704
    return 0x1a5fc + (i-48) * 3240


def field(key):
    if key in TIMING:
        return TIMING[key]
    *numbers, name = key.split('.')
    if not 2 <= len(numbers) <= 4 or any(not n.isdecimal() or str(int(n)) != n for n in numbers):
        raise ValueError(key)
    t, p, *rest = map(int, numbers)
    v = settings(t, p)
    if not rest and name in SETTINGS:
        return v + list(SETTINGS).index(name), 0, SETTINGS[name]
    if rest:
        j = index(rest[0], 32)
        if 2 <= t < 6:
            if len(rest) == 1 and name in DRUMS:
                return v-128+32*list(DRUMS).index(name)+j, 0, DRUMS[name]
        else:
            base = v-896+j*28
            if len(rest) == 1 and name in ('mask','probability'):
                return (base,0,63) if name == 'mask' else (base+1,0,7)
            if len(rest) == 2 and name in SLOTS:
                return base+4+4*index(rest[1],6)+list(SLOTS).index(name), 0, SLOTS[name]
    raise ValueError('unsupported field '+key)


class Session:
    def __init__(self, data):
        if type(data) is not bytes or len(data) != SIZE or data[:4] != b'USER':
            raise ValueError('expected immutable 160780-byte Tracks USER session')
        if int.from_bytes(data[4:8], 'little') != SIZE:
            raise ValueError('declared size mismatch')
        self.original = data
        self.name = data[16:48].decode('ascii','replace').rstrip(' ')
        self.timing = {k:data[i] for k,(i,_,_) in TIMING.items()}
        self.scene_chain = list(data[704:708])
        self.chains = [list(data[i:i+4]) for i in range(708,740,4)]
        self.scenes = [dict(offset=i, flag=data[i], chains=[list(data[j:j+4])
                       for j in range(i+8,i+40,4)]) for i in range(56,696,40)]
        self.issues = []
        if int.from_bytes(data[8:12],'little') > 1 or int.from_bytes(data[12:16],'little') > 13:
            self.issues.append('unknown header variant')
        for k,(i,lo,hi) in TIMING.items():
            if not lo <= data[i] <= hi:
                self.issues.append(k)
        for t in range(8):
            for p in range(8):
                v = settings(t,p)
                end,start,rate,direction = data[v:v+4]
                if not start <= end <= 31 or rate > 7 or direction > 3:
                    self.issues.append(f'unknown settings at {v}')
                if 2 <= t < 6:
                    bad = (max(data[v-128:v-96])>127 or max(data[v-96:v-64])>7
                           or max(data[v-32:v])>63)
                else:
                    bad = max(data[v-896:v:28])>63 or max(data[v-895:v:28])>7
                if bad:
                    self.issues.append(f'unknown step layout before {v}')

    def pattern(self,t,p):
        v = settings(t,p)
        d = self.original
        rows = []
        for j in range(32):
            if 2 <= t < 6:
                row = {k:d[v-128+32*i+j] for i,k in enumerate(DRUMS)}
            else:
                o = v-896+j*28
                notes = [dict(zip(SLOTS,d[i:i+4])) for i in range(o+4,o+28,4)]
                row = dict(mask=d[o], probability=d[o+1], slots=notes)
            rows.append(row)
        return dict(track=LABELS[t], pattern=p, offset=v, steps=rows,
                    **dict(zip(SETTINGS,d[v:v+4])))

    def gap(self, t, p):
        """Raw post-settings region up to the next step region or tail."""
        start = settings(t,p) + 40
        i = 8*t+p+1
        end = 0x26cfc if i == 64 else settings(*divmod(i,8)) - (144 if 16 <= i < 48 else 896)
        return start, self.original[start:end]

    def preview(self, **changes):
        if self.issues and changes:
            raise ValueError('read only: '+self.issues[0])
        diff = []
        touched = set()
        for key,new in changes.items():
            off,lo,hi = field(key)
            old = self.original[off]
            if type(new) is not int or not lo <= new <= hi or not lo <= old <= hi:
                raise ValueError(f'{key}: expected old and new in {lo}..{hi}')
            if key.endswith('.gate') and max(old & 127,new & 127)>96:
                raise ValueError('unknown gate length')
            if key.endswith('.sample') and any(x>63 and x!=255 for x in (old,new)):
                raise ValueError('unknown sample index')
            if old != new:
                diff.append(dict(field=key,offset=off,length=1,old=old,new=new))
            if key not in TIMING:
                touched.add(tuple(map(int,key.split('.')[:2])))
        out = bytearray(self.original)
        for item in diff:
            out[item['offset']] = item['new']
        for t,p in touched:
            v = settings(t,p)
            if out[v+1] > out[v]:
                raise ValueError('start after end')
        return bytes(out), sorted(diff,key=lambda x:x['offset'])

    def edit(self, **changes):
        return self.preview(**changes)[0]


def main():
    ap = argparse.ArgumentParser(description='Inspect a Tracks pattern and preview raw field changes')
    ap.add_argument('source',type=Path)
    ap.add_argument('--pattern',type=int,nargs=2,default=(0,0))
    ap.add_argument('--set',action='append',default=[],metavar='FIELD=INTEGER')
    ap.add_argument('--write',type=Path,help='exclusive new destination')
    ap.add_argument('--approve',help='expected preview output SHA256')
    args = ap.parse_args()
    with args.source.open('rb') as f:
        s = Session(f.read(SIZE+1))
    changes = {}
    for pair in args.set:
        key, val = pair.split('=')
        if key in changes:
            ap.error('duplicate field')
        changes[key] = int(val)
    out,diff = s.preview(**changes)
    pat = Session(out).pattern(*args.pattern)
    rows = pat.pop('steps')
    grid = ''.join('#' if r.get('mask',r.get('hits')) else '.' for r in rows)
    print(json.dumps(dict(name=s.name,timing=s.timing,issues=s.issues,preview=pat,grid=grid,
                          input=digest(s.original),output=digest(out),diff=diff),indent=2))
    if args.write:
        if args.approve != digest(out):
            ap.error('review the preview and repeat with --approve OUTPUT_SHA256')
        with args.write.open('xb') as f:
            f.write(out)


if __name__ == '__main__':
    main()
