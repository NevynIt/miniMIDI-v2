"""Private temporary renders and full Pack returns. No audio devices."""
from pathlib import Path
import json
import struct
import subprocess as sp
import tempfile
import pack187 as pack
import assemble, resource, time
start=time.perf_counter()

sources=Path('/tmp/minimidi-circuit')
data=Path('/mnt/data')
with tempfile.TemporaryDirectory() as tmp:
    root=Path(tmp)
    sp.run(['c++','-std=c++17','-Os','verify.cpp','-o',root/'verify'],check=True)
    for model,leaf,other,src in [('Rhythm','00_DN 1.ncs','Tracks','00_Bristol.ncs'),
                                ('Tracks','00_Bristol.ncs','Rhythm','00_DN 1.ncs')]:
        tree=pack.read(sources/(model+'.zip'))
        name=next(k for k in tree if k.endswith('/'+leaf) and pack.kind(k)=='ncs')
        sample=max((k for k in tree if pack.kind(k)=='wav' and k.startswith(name.split('/Sessions/')[0]+'/')),key=lambda k:len(tree[k]))
        original=tree[name]
        for title,archive,audio in [
          (other, sources/(other+'.zip'),None),
          ('Night Train',data/'Night-Train.zip',data/'Night-Train.mp3'),
          ('Glass Tide',data/'dsp-vm/glass-tide.zip',data/'dsp-vm/glass-tide.wav'),
          ('Night Ferry',data/'Night-Ferry.zip',data/'night-ferry.wav'),
          ('NIGHT 8',data/'mMedia-R46-NIGHT-8.zip',data/'R47-Night-8.wav')]:
            d=root/(model+title)
            d.mkdir()
            print(title,pack.sha(archive.read_bytes()),'via MMP1 to',name,flush=True)
            args=['node','convert.cjs',d,archive,d/'base.ncs']
            (d/'base.ncs').write_bytes(original)
            if audio:
                raw=sp.check_output(['ffmpeg','-nostdin','-v','error','-i',audio,'-ac','1','-ar','48000','-f','s16le','-'])
                wav=b'RIFF'+struct.pack('<I',36+len(raw))+pack.FMT+struct.pack('<I',len(raw))+raw
                (d/'render.wav').write_bytes(wav)
                args.append(d/'render.wav')
                print(audio.name,pack.sha(audio.read_bytes()),'mono frames',len(raw)//2,flush=True)
            else:
                source=pack.read(archive)
                path=next(k for k in source if k.endswith('/'+src) and pack.kind(k)=='ncs')
                (d/'source.ncs').write_bytes(source[path])
                (d/'path.txt').write_text(path)
            sp.run(args,check=True)
            sp.run([root/'verify',d/'exchange.mmp'],check=True)
            b=(d/'new.ncs').read_bytes()
            diff=json.loads((d/'diff.json').read_text())
            allowed={52,1636 if model=='Tracks' else 996}
            for i in range(32):
                if model=='Tracks':
                    allowed.update(740+28*i+j for j in [0,*range(4,28)])
                else:
                    allowed.update(740+8*i+j for j in range(4))
            assert all(o in allowed for o,x,y in diff)
            assert sorted(diff)==[[i,x,y] for i,(x,y) in enumerate(zip(original,b)) if x!=y]
            print(len(b),pack.sha(original),'->',pack.sha(b),diff)
            edit=pack.patch(tree,name,pack.sha(original),[(o,bytes([y])) for o,x,y in sorted(diff)])
            assert assemble.plan(tree,name,b)==edit
            pack.write(edit,d/'phrase')
            assert pack.read(d/'phrase')=={**tree,name:b}
            if audio:
                end=len(tree[sample])
                replacement=tree[sample][:44]+raw[:end-44].ljust(end-44,b'\0')
                print('alternate PCM',sample,'[44,%d)'%end,pack.sha(tree[sample]),'->',pack.sha(replacement))
                assert any(replacement[44:])
                pack.write(assemble.plan(tree,sample,wav),d/'bounce')
                assert pack.read(d/'bounce')=={**tree,sample:replacement}
print('seconds',round(time.perf_counter()-start,3),'peak host KiB',resource.getrusage(resource.RUSAGE_SELF).ru_maxrss,'peak child KiB',resource.getrusage(resource.RUSAGE_CHILDREN).ru_maxrss)
