"""Independent byte comparisons. Run after rerun.sh in the same scratch tree."""
import base64
import csv
import hashlib
import json
from pathlib import Path
import re
import struct
import subprocess as sp
import sys
import wave
import zlib

source, work = map(Path, sys.argv[1:])
common = source/'R164'
ref = common/'reference'
def sha(data):
    return hashlib.sha256(data).hexdigest()

def same(a,b):
    assert a.read_bytes()==b.read_bytes(), (a,b)

for p in (work/'R165/work/inputs/R164', work/'R166/inputs/common',
          work/'R168/build/r168/r164', work/'R169/inputs/R164', work/'R170/deps'):
    for path in (common/'runtime').rglob('*'):
        if path.is_file():
            same(path,p/path.relative_to(common))
    for name in ('actions.inc','Crossing.mmp','Dusk.wav','Wood.wav','replay.cpp'):
        same(ref/name,p/'reference'/name)
print('Runtime, actions, replay and input media match in all five source bundles.')
for arch in ('armhf','arm64'):
    name='crossing-'+arch+'.tar.gz'
    same(source/'R169'/name,work/'R169/build'/name)
same(source/'R168/artifacts/miniMIDI-Studio.html', work/'R168/artifacts/miniMIDI-Studio.html')
same(source/'R165/Crossing-RP2040-PiZero.uf2', work/'R165/work/arm/crossing.uf2')
for path in (source/'R166/artifacts').glob('*/*.uf2'):
    same(path,work/'R166/build/release'/path.parent.name/path.name)
print('Matched rebuilt 4 UF2, 2 Linux packages and Studio HTML to delivery bytes.')

with wave.open(str(ref/'Crossing.wav')) as w:
    assert (w.getnchannels(),w.getframerate(),w.getsampwidth(),w.getnframes())==(2,48000,2,400000)
    pcm=w.readframes(400000)
trace=b''.join(struct.pack('<QBBBB',*map(int,row)) for row in list(csv.reader(
    (common/'results/events.csv').read_text().splitlines()))[1:])
assert len(trace)==59*12 and trace==(common/'results/events.bin').read_bytes()
gold={'events.bin':trace,'take.pcm':pcm,'After.mmp':(ref/'After.mmp').read_bytes(),
      'Return.mmp':(ref/'Return.mmp').read_bytes()}
for row in (common/'results/baseline.sha256').read_text().splitlines():
    digest,name=row.split()
    assert digest==sha(gold[Path(name).name] if name.startswith('build/') else (common/name).read_bytes())
for name,data in gold.items():
    print(name,len(data),sha(data))
for at,expected in [(96000,0x6faba003),(144000,0x6faba003),(192000,0x9e9292f9),
                    (240000,0x9e9292f9),(304000,0x9e9292f9),(352000,0x6faba003)]:
    lap=pcm[4*at:4*(at+48000)]
    assert zlib.crc32(lap)==expected and lap[:4]==lap[-4:]==bytes(4)
assert not any(pcm[:48*4]) and any(pcm[48*4:3103*4])
assert not any(pcm[295017*4:296003*4]) and any(pcm[296033*4:298321*4])
print('All six lap boundaries zero, CRC32 6faba003 / 9e9292f9. Quiet start and Panic, then signal.')

# Extract both actual browser replay engines. Use a new block size and compare bytes in memory.
web=work/'room/MIDI-Room/web'
same(web/'player.wasm',common/'bin/player.wasm')
html=(source/'R168/artifacts/miniMIDI-Studio.html').read_text()
assets=json.loads(re.search('id="x1-assets" type="application/json">(.*?)</script>',html)[1])
assert base64.b64decode(assets['live'])==(work/'R168/build/r168/r164/build/studio.wasm').read_bytes()
for name,wasm,fixture in [('Room',(web/'check.wasm').read_bytes(),(web/'Crossing.mmp').read_bytes()),
                          ('Studio',base64.b64decode(assets['check']),base64.b64decode(assets['project']))]:
    assert wasm==(common/'bin/check.wasm').read_bytes() and fixture==(ref/'Crossing.mmp').read_bytes()
    d=work/name
    d.mkdir(exist_ok=True)
    (d/'check.wasm').write_bytes(wasm)
    (d/'Crossing.mmp').write_bytes(fixture)
    sp.run(['node','-e',"""
const fs=require('fs'),p=new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync('check.wasm'))).exports
p._initialize()
const m=Buffer.from(p.memory.buffer), fixture=fs.readFileSync('Crossing.mmp')
fixture.copy(m,p.input())
if(p.start(fixture.length,73))throw Error('replay failed')
const save=(name,pos,len)=>fs.writeFileSync(name,m.subarray(pos,pos+len))
save('events.bin',p.trace(),12*p.rows())
save('take.pcm',p.audio(),1600000)
save('After.mmp',p.output(),p.sizeOut())
fs.readFileSync('After.mmp').copy(m,p.input())
const n=p.change(fs.statSync('After.mmp').size)
save('Return.mmp',p.result(),n)
"""],cwd=d,check=True)
rows={'PiZero native':'R165/work/inputs/R164/build','WeAct native':'R166/build/test1',
      'Zero native':'R166/build/test2','YD native':'R166/build/test3',
      'Room WASM':'Room','Studio WASM':'Studio','Linux ARMv6':'R169/build/armhf/build',
      'Linux ARM64':'R169/build/arm64/build','Android JNI':'R170/out/host',
      'Android AVD (supplied)':'R170/out/android'}
for label,path in rows.items():
    for name,data in gold.items():
        key=name
        if name=='Return.mmp' and path.startswith('R166'):
            key='build/'+name
        if name.endswith('.mmp') and path.startswith('R169'):
            key='Linux'+name
        assert (work/path/key).read_bytes()==data, (label,key)
    print(label,'exact events, stereo, generation 3 and 4')
for i,page in enumerate((70,10,10),1):
    log=(work/'R166/build/release'/['WeAct-RP2350B','RP2040-Zero','YD-RP2040'][i-1]/'results.txt').read_text()
    assert f'RAM take + overdub {page*480} frames each, oversized refused' in log
    assert 'Short export reopened stopped' in log and '48000-frame Undo from flash' in log
print('Shipped R166 RAM pairs fit 33600 / 4800 / 4800 frames. Longer write refused. Full flash replay is separate.')
