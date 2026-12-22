"""Materialize only immutable Git inputs, never a sibling checkout or device."""
from pathlib import Path
import csv
import hashlib
import re
import subprocess

out = Path('build/r141')
out.mkdir(parents=True, exist_ok=True)

def get(rev, path):
    return subprocess.check_output(['git', 'show', rev+':labs/'+path])

for pin, base, paths in [
    ('696b6bee73f32ddaf408cfb3be98be2e3265b26e', 'audio-buffers', ['r15/tape.hpp','src/music.hpp']),
    ('a651c54991da2cf1c18c10dcb07f8627369f1658', 'audio-buffers', ['r120/wire.hpp']),
    ('64061fdd9210dfe88fb06931cbe32bf4b68a3c8a', 'apc-emulator', ['r68/drums.hpp']),
    ('243c31b1ff9729f795ba56a1ae7f0bb5c9e3b97b', 'sequencer', ['r25/sound.hpp','r24/rack.hpp'])]:
    for path in paths:
        (out/path).parent.mkdir(exist_ok=True)
        (out/path).write_bytes(get(pin,base+'/'+path))

def trace(name, sha):
    raw = get('ca8c20fbe0be80f7b230e8809584acc1543615ea','object-store/r138/results/'+name+'.csv')
    assert hashlib.sha256(raw).hexdigest() == sha
    return list(csv.DictReader(raw.decode().splitlines()))

sd = trace('sd','9e6c07991affcf8ad27058bff1a0e82a6fb2ddfc28e993faed120dd2edcd95bc')
save = trace('save','5257a10c16693348e557e8cee8924c83af614dbef2e97e40f3ecfbfe5a8038af')
reads = [int(x['us']) for x in sd if x['load']=='1' and x['op']=='cold' and x['bytes']=='2048']
writes = [int(x['us']) for x in save if x['op']=='save' and x['bytes']=='8192']
sync = sum(int(x['us']) for x in save if x['op'] in ('sync','saveClose'))
assert (len(reads),len(writes),sync)==(256,192,8769)
with (out/'times.hpp').open('w') as f:
    for label,series in [('readUs',reads),('writeUs',writes)]:
        print('constexpr unsigned '+label+'[] = {'+','.join(map(str,series))+'};',file=f)
    print(f'constexpr unsigned syncUs = {sync};', file=f)
print('R138 API microseconds per read / four-page write / sync+close',
      round(sum(reads)/len(reads),1),round(sum(writes)/len(writes),1),sync)

# Compare the two R15 stall lengths at the same queue depth, transplant
# R25's actual chord time and borrow the R120 long drift test's endpoints.
def rows(rev, path):
    return csv.DictReader(get(rev,path).decode().splitlines())

sweep = rows('696b6bee73f32ddaf408cfb3be98be2e3265b26e','audio-buffers/r15/results/sweep.csv')
stalls = {int(row['stall_us']): int(row['dropped']) for row in sweep
          if row['case']=='pause' and row['depth']=='16' and row['read_extra_us']=='0'}
assert stalls[50000]==0 and stalls[250000]>0
wire = get('a651c54991da2cf1c18c10dcb07f8627369f1658','audio-buffers/r120/results/offline.txt')
limits = [int(x) for x in re.findall(rb'ppm=([+-]\d+) ms=120000',wire)]
assert (min(limits),max(limits))==(-600,600) and b'run=102' in wire and b'C-late=1' in wire
events = rows('243c31b1ff9729f795ba56a1ae7f0bb5c9e3b97b','sequencer/r25/evidence/events.csv')
chord = [int(x['frame']) for x in events if 8<=int(x['id'])<=11]
assert chord == [168000]*4
(out/'cues.hpp').write_text(
    f'constexpr int driftPpm={max(limits)}, resolveAt={chord[0]};\n'
    f'constexpr unsigned briefUs={min(k for k in stalls if k>=50000)}, '
    f'longUs={min(k for k in stalls if k>=250000)};\n')
