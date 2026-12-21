"""Reconcile R41 observations against the R40 indexed bytes without hardware."""
import hashlib
import json
from pathlib import Path
import re
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'r40'))
from protocol import DIGEST, IMAGE

log=Path('results/bench.txt').read_text()
a,b,c=[Path(f'build/{x}.bin').read_bytes() for x in 'ABC']
assert a[:45056]==b[:45056] and b==c
assert a[45056:]==IMAGE and b[36864:]==bytes([255])*12288
tags=[0x40,255,255,255]*3+[0x40,0x22,0x44,255,0x40,0x11,0x44,0x88]
expected=b[:36864]+IMAGE+b''.join(bytes([t])*256 for t in tags).ljust(8192,b'\xff')
for i,data in enumerate((a,expected,c),1):
    assert f'exact flash {i} {hashlib.sha256(data).hexdigest()}' in log
assert log.count("REJECT PEER")==3 and log.count("DENIED")==3
assert "SESSION b'USED" in log and "SESSION b'FRESH" in log
assert "EXHAUSTED 3" in log and "BL2 b'2 DUP" in log and "BLf b'2 VERIFIED DUP" in log
assert log.count('49152 flash bytes match, GP18-20 and PIO idle. Heartbeat moved: True')==6
assert log.count('MOVING True APC flagged True Counts 2 1 1 1 1')==2
assert 'released silent' in log
times={}
for case,n in zip(log.split('CASE ')[1:],[5,6,16,16,16],strict=True):
    name=case.splitlines()[0]
    assert 'CSTATUS' in case
    pages=re.findall(r'^\S+ B[PLX]([0-9a-f]) ',case.split('TRANSFER ')[0],re.M)
    assert [int(i,16) for i in pages]==list(range(n))
    times[name]=float(re.search(f'TRANSFER {name} {n} ([.0-9]+) ms',case)[1])
reports=re.findall(r'^BOOT (\w+) (\w+) ([.0-9]+) ms',log,re.M)
assert [(a,b) for a,b,_ in reports]==[('BRESET','INTERRUPTED'),('BSTALL','ROLLBACK_WDT'),
                                      ('BARM','CONFIRMED'),('BRESET','CONFIRMED')]
print(json.dumps(dict(digest=DIGEST,transfer=times,boot=[float(v) for _,_,v in reports],
                      witness=log.count('CSTATUS b\'1 C 5044187858B16B0C WITNESS')),indent=2))
