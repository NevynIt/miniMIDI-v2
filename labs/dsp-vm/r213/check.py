from pack import *
import tempfile

obj=OUT/'cortex-m0plus-voice.o'
b=obj.read_bytes()
header=struct.unpack_from('<16sHHIIIIIHHHHHH',b)
rel=struct.unpack_from('<10I',b,header[6]+80)
assert rel[1]==9
def change(off,value):
    return b[:off]+bytes([value])+b[off+1:]
with tempfile.TemporaryDirectory() as d:
    path=Path(d)/'invalid.o'
    for label,invalid in [('truncated',b[:-1]),('machine',change(18,3)),
                          ('unsupported REL',change(rel[4]+4,255)),
                          ('out of bounds',change(rel[4]+3,127)),
                          ('modified text',change(52,b[52]^1)),
                          ('wrong CPU',(OUT/'cortex-m33-voice.o').read_bytes())]:
        path.write_bytes(invalid)
        try:
            read(path,'cortex-m0plus')
        except ValueError as err:
            print(label,'rejected',err)
        else:
            raise AssertionError(label)
pkg=package()
assert pkg==json.loads((OUT/'pulse.json').read_text())
wave=[0,3000,6000,3000,0,-3000,-6000,-3000]
env=0
for i,x in enumerate(map(int,(OUT/'pcm.txt').read_text().split())):
    env=env+32 if i<64 else env-1
    assert x==wave[i//16]*env>>11
assert i==127
for cpu,v in pkg['variants'].items():
    print(cpu,[(k,s['bytes']) for m in ['voice','envelope'] for k,s in v[m]['sections'].items()])
print('package',sha((OUT/'pulse.json').read_bytes()))
