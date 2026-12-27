import csv,json,math,subprocess
from pathlib import Path
pins=json.loads(Path('handoff.json').read_text())['inputs']
def read(pin,path):
    return subprocess.check_output(['git','show',pin+':'+path])
for name,rev in pins.items():
    folder='contracts/'+name.split('-')[0]+'/final' if name.startswith('D') else 'experiments/'+name
    path='labs/contract-design/'+folder+'/'
    h=json.loads(read(rev,path+'handoff.json'))
    assert h['stage']==name and h['outcome'] in ('approved','pass')
    for key,value in h['inputs'].items():
        if key in pins: assert value==pins[key]
    if name.startswith('D'):
        dest=Path('out')/folder.split('/',1)[1]
        dest.mkdir(exist_ok=True,parents=True)
        (dest/'contract.hpp').write_bytes(read(rev,path+'contract.hpp'))
assert read('7f36d6c67f238d5bdb0a2c413a4a8496eab6c991','labs/sequencer/r92/fixtures/replay.csv')==Path('golden.csv').read_bytes()
take=json.loads(read('7f36d6c67f238d5bdb0a2c413a4a8496eab6c991','labs/sequencer/r92/fixtures/memory-1.json'))
rows=[[f,i,p,s,a,b] for i,f,t,p,s,a,b in take['rows']]
Path('out/events.inc').write_text(''.join('{{%d,%d,%d},%d,%d},\n'%(s,a,b,p,f%32) for f,_,p,s,a,b in rows))
Path('out/times.inc').write_text(','.join(str(r[0]) for r in rows))
Path('out/pitch.inc').write_text(','.join(str(round(440*2**((i-69)/12)*2**32/48000)) for i in range(128)))
