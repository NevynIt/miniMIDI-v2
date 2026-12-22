"""Offline cross-checks for delivered images, trace units and the digital takes."""
import hashlib
import json
from pathlib import Path
import sys

results = Path(__file__).parent / 'results'
audit = Path(sys.argv[1])
for line in (results / 'SHA256.txt').read_text().splitlines():
    digest, name = line.split()
    assert hashlib.sha256((audit / name).read_bytes()).hexdigest() == digest, name

for test, trace, count in [('curated','nightusb',192), ('sim','simstudio',384),
                           ('rearmed','repeat',384)]:
    rows = (results / (test+'.txt')).read_text().splitlines()
    def unique(prefix):
        line, = [line for line in rows if line.startswith(prefix)]
        return line
    assert unique('READ fault') == 'READ fault 03/11'
    assert unique('eject/load') == 'eject/load both OK'
    assert 'writes=0' in unique('check STAT ready=1')
    assert 'held=0 pedal=0 pad=0 misses=0' in unique('panic STAT')
    assert f'ack={count} wrong=0' in unique('B up=1')
    _, length, seconds, sha = unique('COPY ').split()
    image = 'NIGHTUSB.img' if test == 'curated' else 'SIMSTUDIO.img'
    received = (audit/image).read_bytes()
    assert int(length) == len(received) and hashlib.sha256(received).hexdigest() == sha
    times = sorted(map(int,(results/(trace+'-us.txt')).read_text().split()))
    assert len(times)==1024 and sum(times)<=float(seconds)*1e6 and times[0]>0
    print(test, seconds, 'seconds, p50 p95 p99 max (us)', *(times[i] for i in [511,972,1013,1023]))
    if test == 'curated':
        continue
    assert unique('WRITE refused') == 'WRITE refused 07/27'
    second = test == 'rearmed'
    if second:
        assert 'ack=384 wrong=0' in unique('BROWSER END')
        assert any(s.startswith('BROWSER ') and 'running=1' in s for s in rows)
    report = json.loads((results/('browser-midi.json' if second else 'browser.json')).read_text())
    assert report['postMutePeak']==0 and report['kickVelocities']==[32,64,96,127]
    left,right = report['renders'][-1 if second else 1]['crc32']
    assert unique('take ').endswith(f'ok=1 hits=6 drops=0 left={left} right={right}')
print('PASS read-only images, firmware hashes, MIDI, browser and digital Alpha')
