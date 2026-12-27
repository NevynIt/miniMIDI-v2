"""Golden projection, independent of player.c. Run outside playback."""
from pathlib import Path
import hashlib, csv, sys

trace = Path('r04.csv')
if not trace.exists():
    trace = Path('../r04/fixtures/trace.csv')
assert hashlib.sha256(trace.read_bytes()).hexdigest() == 'bab00522757034eb85fc309e022dd75abb32cb0873a10277f34af85542ea7cd0'
writer=csv.writer(sys.stdout,lineterminator='\n')
writer.writerow(['case','frame','tick','kind','target','value'])
for mode in range(4):
    events=[]
    if mode<2:
        # The first R192 bass pattern then its reversed, transposed answer.
        notes={0:50,3:57,6:60,10:65,12:62}
        notes.update({31-i:n+5 for i,n in notes.items()})
        controls={0:[(0,1),(1,10)],8:[(1,11),(4,7000)],16:[(0,2)],31:[(4,0)]}
        for step in range(34):
            local=(step+(12 if mode and step>=4 else 0))%32
            f,t=step*6000,local*720000
            if local%4==0:
                events.append((f,t,6,0,6000 if local%16 else 12000))
            for kind,value in controls.get(local,[]):
                events.append((f,t,kind,1,value))
            if local in notes:
                events.append((f,t,5,0,0x900060+notes[local]*256))
    else:
        for i in range(34 if mode==2 else 6):
            f=i*24000 if i<12 else 288000+(i-12)*28800
            beat=i+(28 if mode==3 and i>=4 else 0)
            events.append((f,beat*2880000,6,0,6000 if beat%4 else 12000))
        kinds={'instrument':1,'effect':2,'routes':3,'parameter':4}
        for r in csv.DictReader(trace.open()):
            if r['run']!=('straight' if mode==2 else 'jump'):
                continue
            f,t,k=int(r['frame']),int(r['tick']),r['kind']
            if k in kinds:
                events.append((f,t,kinds[k],int(r['target']),int(r['value'])))
            elif r['status'] and (int(r['id']) in (1,2,3,4,10,11,17) or (r['id']=='12' and k=='on')):
                word=int(r['status'])*65536+int(r['a'])*256+int(r['b'])
                events.append((f,t,5,int(r['track']),word))
    for event in sorted(events,key=lambda e:e[0]):
        writer.writerow((mode,*event))
