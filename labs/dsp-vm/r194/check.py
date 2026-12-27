import ctypes as c, csv, hashlib, zipfile, time, array
from pathlib import Path
lib=c.CDLL('/tmp/r194.so')
lib.input.restype=lib.play.restype=c.c_void_p
def run(r,level=4,m=0,x=0):
    assert len(r)==340
    c.memmove(lib.input(),bytes(r),340)
    ptr=lib.play(level,m,x)
    assert ptr
    return c.string_at(ptr,192000)
def sha(b): return hashlib.sha256(b).hexdigest()
r=bytearray(340)
r[:16]=b'Copper Ladder   '
r[32]=2
for b in (36,45):
    r[b:b+9]=bytes([2 if b==36 else 0,127,64,0,0,0,64,64,76])
r[35]=64
r[54:56]=bytes([90,45])
r[63:69]=bytes([1,38,0,12,64,88])
for i in [69,74,79]:r[i:i+5]=bytes([64,16,60,54,67])
r[89]=64
r[124:128]=bytes([7,0,86,12])
r[204:209]=bytes([61,18,0,127,98])
Path('example.cpb').write_bytes(r)
stages=[run(r,i) for i in range(5)]
assert len(set(stages))==5 and lib.voices()==3
assert run(r,4,1,127)!=run(r,4,1,0)
for i in [32,36,54,64,70,75,89,126,204]:
    s=r.copy();s[i]=0
    assert run(s)!=stages[-1],i
assert run(r)==stages[-1] and not any(stages[-1][-1024:])
print('example',sha(stages[-1]),'state',lib.footprint())
z=zipfile.ZipFile('/tmp/minimidi-circuit/Tracks.zip')
start=time.perf_counter()
with open('renders.csv','w') as f:
    print('path,offset,mode,osc1,osc2,peak,voices,sha256',file=f)
    for row in csv.DictReader(open('banks.csv' if Path('banks.csv').exists() else '../r190/banks.csv')):
        b=z.read(row['path'])
        assert sha(b)==row['sha256']
        for j in range(0,len(b),512):
            r=b[j:j+340]
            pcm=run(r)
            peak=max(map(abs,array.array('h',pcm)))
            print(row['path'],j,r[32],r[36],r[45],peak,lib.voices(),sha(pcm),sep=',',file=f)
rows=list(csv.DictReader(open('renders.csv')))
print(len(rows),time.perf_counter()-start,'silent',sum(int(i['peak'])==0 for i in rows),'peak',max(int(i['peak']) for i in rows))
