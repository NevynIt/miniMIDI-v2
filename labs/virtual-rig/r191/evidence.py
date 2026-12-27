import json, tempfile, time, resource
from pathlib import Path
from rig import preview, save, compare, require, sha

manifest={}
start=time.perf_counter()
for kind,count in [('Tracks',4),('Rhythm',1)]:
    path=Path('/tmp/minimidi-circuit')/(kind+'.zip')
    for i in range(count):
        plan=preview(path,i)
        r=plan[0]
        with tempfile.TemporaryDirectory() as td:
            out=Path(td)/'copy'
            for token in ['invalid', r['approval']]:
                try:
                    save(plan,token,out)
                except ValueError:
                    if token!='invalid' or out.exists():
                        raise
            try:
                save(plan,r['approval'],out)
                raise AssertionError('overwrote tree')
            except FileExistsError:
                pass
            changes=list(compare(path,out))
            assert len(changes)==2 and changes[0]['path']==r['path']
            assert changes[1]==dict(offset=r['offset'],length=1,before='%02x'%r['before'],after='%02x'%r['after'])
        info={k:v for k,v in r.items() if k not in ('paths','approval','original','edited')}
        manifest[r['source']]=info
        print(json.dumps(info))
Path('proof.json').write_text(json.dumps(manifest,indent=2))
print('seconds',round(time.perf_counter()-start,3),'peak KiB',resource.getrusage(resource.RUSAGE_SELF).ru_maxrss)
