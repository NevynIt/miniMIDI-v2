from ctypes import *
from pathlib import Path
p=CDLL('./player.so')
for name in ['buffer','input','audio','trace','output','render','projectData']:
    getattr(p,name).restype=c_void_p
def push(path):
    data=Path(path).read_bytes()
    memmove(p.buffer(len(data)),data,len(data))
data=Path('pack/Crossing.mmp').read_bytes()
memmove(p.input(),data,len(data))
assert p.start(len(data),480)==0
for name,addr,n in [('take.pcm',p.audio(),1600000),('events.bin',p.trace(),p.rows()*12),('After.mmp',p.output(),p.sizeOut())]:
    assert string_at(addr,n)==Path('gold',name).read_bytes()
    print('Native / Android exact',name,n)
for i,path in enumerate(['pack/Pocket.pcm','pack/GM/TimGM6mb.sf2']):
    push(path)
    assert p.install(i)
push('Android.mmp')
assert p.loadProject()
v=(c_int*352)()
p.view(v,(c_ubyte*293)(),0)
assert v[344]==5 and v[345]==2304 and v[256]==57 and not v[1]
assert p.cmd(0,1,0,0) and p.cmd(12,1,60,101)
assert any(any(string_at(p.render(),1920)) for _ in range(25))
print('Native recovered Android Viola, AAEEA stopped then sounded, Player bytes',p.footprint())
