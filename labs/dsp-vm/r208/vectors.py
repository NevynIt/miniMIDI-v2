import ctypes as c
import json
import math
import struct
from pathlib import Path

lib=c.CDLL('out/host.so')
lib.decode208.restype=lib.gain208.restype=c.c_float
lib.encode208.argtypes=[c.c_float]
lib.gain208.argtypes=[c.c_float,c.c_float]
lib.osc208.argtypes=[c.c_uint32]
def clip(x):
    return min(32767,max(-32768,x))

def table(phase):
    i=phase>>24
    a,b=points[i],points[(i+1)%256]
    return a+((b-a)*((phase>>9)&32767)+16384)//32768

points=[round(math.sin(i*math.tau/256)*29491.2) for i in range(256)]
cases=[]
def test(name,args,value):
    actual=getattr(lib,name+'208')(*args)
    assert actual==value,(name,args,actual,value)
    cases.append([name,args,value])

edges=[-32768,-32767,-16385,-16384,-3,-2,-1,0,1,2,3,16384,16385,32766,32767]
for x in edges+[-2**31,-32769,32768,2**31-1]:
    test('sat',[x],clip(x))
for x in edges:
    for y in edges:
        test('add',[x,y],clip(x+y))
        test('sub',[x,y],clip(x-y))
        test('mul',[x,y],clip((x*y+16384)//32768))
for i in range(256):
    for frac in [0,1,511,512,8388608,16777215]:
        p=(i<<24)+frac
        test('osc',[p],table(p))
for x in range(-32768,32768):
    assert lib.decode208(x)==x/32768 and lib.encode208(x/32768)==x
for x in edges:
    test('decode',[x],x/32768)
    for sign in (-1,1):
        for delta in [0,.5,1]:
            q=x+sign*delta
            test('encode',[q/32768],clip(int(q+math.copysign(.5,q))))
for x in [-2,-1,-.5,0,.5,1,2]:
    for y in [-2,-1,0,.5,1,2]:
        test('gain',[x,y],min(1,max(-1,x*y)))
assert lib.encode208(float('nan'))==0 and lib.encode208(math.inf)==32767 and lib.encode208(-math.inf)==-32768
phase=0xff000000
for line in Path('golden.txt').read_text().splitlines():
    h=0
    for _ in range(32):
        h=(h*33+(((1-table(phase))//2)&65535))&0xffffffff
        phase=(phase+0x201ffff)&0xffffffff
    assert line==f'{h:08x} {((h+32768)%65536-32768)&0xffffffff:08x} {phase:08x}'
Path('out/vectors.json').write_text(json.dumps(cases,separators=(',',':')))
print(len(cases),'reference vectors + 65536 Q15 round trips + special values + 4 reference hashes passed')
