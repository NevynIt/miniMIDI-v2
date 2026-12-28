import json,subprocess
from pathlib import Path
out=Path('build')
out.mkdir(exist_ok=True)
def show(pin,path):
    return subprocess.check_output(['git','show',pin+':'+path])
def copy(pin,src,dst):
    p=out/dst
    p.parent.mkdir(parents=True,exist_ok=True)
    p.write_bytes(show(pin,src))
root='labs/contract-design/contracts/'
pins=json.loads(Path('handoff.json').read_text())['inputs']
pins.update({'D02-final':'29dfd601b3bfb0fe36403539b1da50f6165921b1','D03R-final':'cdcf44caa919773c02e4480f445d1b9b5e8014ed'})
for stage,pin in pins.items():
    folder=stage.split('-')[0]+'/final/'
    h=json.loads(show(pin,root+folder+'handoff.json'))
    assert h['stage']==stage and h['outcome']=='approved'
    for name,rev in h['inputs'].items():
        if name.endswith('-2'):
            role=name.split('-')[1]
            path=('consumers/2' if role=='consumer' else 'reviews/'+role+'-2')
            review=json.loads(show(rev,root+stage.split('-')[0]+'/'+path+'/handoff.json'))
            assert review['outcome']=='approve'
            v2=review['inputs'][stage.split('-')[0]+'-refine']
            assert show(v2,root+stage.split('-')[0]+'/v2/contract.hpp')==show(pin,root+folder+'contract.hpp')
    copy(pin,root+folder+'contract.hpp',folder+'contract.hpp')
for name in ['memory.c','memory.h','golden.csv']:
    copy('86442b88bbe4343264970956275af80274d29577','labs/audio-buffers/r207/'+name,name)
copy('1ce55d19b1374744b0a157f0f4a245b5cda60c47','labs/probe-hub/r204/include/fw.h','fw.h')
