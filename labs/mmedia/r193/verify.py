import json
from pathlib import Path
import tempfile
import subprocess
import sys
import resource
from kit import preview, save, pack, sequence

root=Path(sys.argv[1])
with tempfile.TemporaryDirectory() as work:
    tmp=Path(work)
    subprocess.run(['node',Path(__file__).with_name('check.mjs'),tmp],check=True)
    for model in ('Rhythm','Tracks'):
        tree=pack.read(root/(model+'.zip'))
        slots=[x for x in pack.inventory(tree) if x['kind']=='wav']
        print(model,len(slots),sum(pack.frames(tree[x['path']]) for x in slots))
        target=next(x['path'] for x in slots if x['slot']==0)
        (tmp/"native.wav").write_bytes(tree[target])
        subprocess.run(["node",Path(__file__).with_name("check.mjs"),tmp,tmp/"native.wav"],check=True)
        recipe=dict(target=target,events=[dict(slot=1,reverse=True)])
        if model=='Rhythm':
            session=next(k for k in tree if k.endswith('/00_DN 1.ncs'))
            recipe=dict(target=target,session=session,block=0,default=81)
            count=flips=0
            for key,data in tree.items():
                if key.endswith('.ncs') and not key.startswith('__'):
                    for index in range(64):
                        events=sequence(data,index,0,data[52])
                        count+=len(events)
                        flips+=sum(e['flip']!=255 for e in events)
            print('candidate micro-hits',count,'explicit flips',flips)
        for external in (False,True):
            rec=(tmp/'Light.sf2.wav').read_bytes() if external else None
            plan=dict(target=target,events=[dict(slot=0)]) if external else recipe
            after,info,token=preview(tree,plan,rec)
            print(json.dumps(info))
            dest=tmp/(model+str(external))
            try:
                save(after,info,'stale',dest)
                raise AssertionError
            except ValueError:
                assert not dest.exists()
            save(after,info,token,dest)
            assert pack.read(dest)==after
            assert [k for k in tree if tree[k]!=after[k]]==[target]
            assert tree[target][:44]==after[target][:44]
            try:
                save(after,info,token,dest)
                raise AssertionError
            except FileExistsError:
                pass
print('PASS, Python peak KiB Linux',resource.getrusage(resource.RUSAGE_SELF).ru_maxrss)
