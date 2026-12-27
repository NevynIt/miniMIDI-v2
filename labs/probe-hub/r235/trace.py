from pathlib import Path
import json,csv,sys,struct
d=Path(sys.argv[1])
events=[r for r in csv.DictReader((d/'events').open()) if r['kind']=='2' or (r['fixture']=='0' and r['step'] in ('1','2'))]
assert [int(r['x']) for r in events]==[1,0,1,-1]
frames=[]
for i,name in enumerate(['stop','panic','unlock']):
 b=bytes.fromhex(Path(name+'.hex').read_text())
 n,f,t,w,phase,last,start=struct.unpack_from('<7I',b)
 assert (n,f,t,w,phase)==(81+i,0,0,1723+82*i,8)
 frames.append(dict(name=name,n=n,us=last-start,w=w,data=(d/name).read_text().strip()))
 print(name,n,last-start,w)
print(json.dumps(dict(frames=frames,events=events),separators=(',',':')))
