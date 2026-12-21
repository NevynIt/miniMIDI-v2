"""Offline R41 image, digital render, transfer and handback reconciliation."""
import hashlib
import json
from pathlib import Path
import re
import struct
import sys

root=Path(__file__).parent
results=root/'results'
index=json.loads((results/'index.json').read_text())
image=(results/'candidate.bin').read_bytes()

def digest(data):
    return hashlib.sha256(data).hexdigest()

def validate():
    assert image==(root/'build/candidate.bin').read_bytes()
    assert index==json.loads((root/'build/index.json').read_text())
    assert len(image)==index['bytes']==356*4096
    assert digest(image)==index['hash']
    assert [digest(image[i:i+4096]) for i in range(0,len(image),4096)]==index['sectors']
    sp,pc=struct.unpack_from('<II',image,index['vector_offset'])
    assert sp==int(index['sp'],16)==0x20042000
    assert pc==int(index['entry'],16) and pc&1
    assert 0x10010000<pc<0x10010000+index['code_bytes']
    assert index['offset']+len(image)<=0x1f0000
    assert len(set(index['sectors'][4:]))==352
    # A only starts with the linked program in a 16 KiB data area.
    assert (root/'build/A.bin').read_bytes()[32768:]==image[:16384]
    b=(root/'build/B.bin').read_bytes()
    assert b==(root/'build/C.bin').read_bytes()
    assert b[36864:]==bytes([255])*12288
    assert b[:32768]==(root/'build/A.bin').read_bytes()[:32768]

def mix(root_note):
    # Independent PCM16 reader. C++ truncates negative division toward zero.
    samples=struct.unpack_from('<720896h',image,16384)
    value=2166136261
    for step in (0,5,7,0):
        voices=[(root_note+step+interval-21)*8192 for interval in (0,4,7,12)]
        for t in range(8192):
            sample=int(sum(samples[k+t] for k in voices)/4)
            value=((value^(sample&65535))*16777619)&0xffffffff
    return f'{value:08x}'

def check_run():
    log=(results/'large.txt').read_text()
    assert 'matched 1458176 bytes' in log
    assert f'B window 1458176 {index["hash"]}' in log
    assert log.count('verified base and markers')==3
    assert log.count('49152 flash bytes match, GP18-20 and PIO idle. Heartbeat moved: True')==6
    assert log.count('MOVING True APC flagged True Counts 2 1 1 1 1')==2
    assert 'handback verified, original staging bytes restored' in log
    assert 'released silent' in log
    readbacks=re.findall(r'restored and read back (\d+) (\d+)',log)
    assert [(int(i),int(n)) for i,n in readbacks]==[(i,min(len(image)-i,65536)) for i in range(0,len(image),65536)]
    sectors=re.findall(r'^([.\d]+) BD(\d+) ([.\d]+) (ACK|DUP)$',log,re.M)
    assert [int(r[1]) for r in sectors]==list(range(356))
    assert len(re.findall(r'^\S+ BD\d+ ',log,re.M))==357
    assert all(r[3]=='ACK' for r in sectors)
    assert log.count('REJECT PEER')==3
    assert 'RECONNECT after host termination' in log
    assert log.count('5044187858B16B0C WITNESS')==30
    assert re.search(r' BB [\d.]+ LOCKED',log)
    assert re.search(r'BD352 [\d.]+ DENIED',log)
    assert 'RESUMED 352' in log and log.count(' VERIFIED\n')==2
    boots=re.findall(r'^BOOT (\w+) (.+?) ([.\d]+) ms (\d+) misses$',log,re.M)
    assert [row[:2] for row in boots]==[('BR','ORIGINAL'),('BF','ROLLBACK_WDT'),
        ('BG','SAMPLER CONFIRMED'),('BR','SAMPLER CONFIRMED')]
    for key in [48,60]:
        assert log.count('MIX '+mix(key))==2
    phase=re.findall(r'^TRANSFER (\d+) (\d+) ([.\d]+) ms$',log,re.M)
    assert [t[:2] for t in phase]==[('0','352'),('352','356')]
    return dict(bytes=len(image),sha256=index['hash'],witness=log.count('5044187858B16B0C WITNESS'),
        sectorMs=[float(t[2]) for t in sectors],bootMs=[float(t[2]) for t in boots],
        sendMs=[float(t[2]) for t in phase],hashMs=[float(t) for t in
                 re.findall(r' BH ([.\d]+) VERIFIED',log)],
        resumeMs=float(re.search(r' BP ([.\d]+) RESUMED',log)[1]))

if __name__=='__main__':
    validate()
    assert [mix(k) for k in (48,60)]==['6b8e2237','604f4e8d']
    if '--image' not in sys.argv:
        print(json.dumps(check_run(),indent=2))
