"""Run without arguments for synthetic tests. Supply the directory of both ZIPs for evidence."""
from pathlib import Path
from tempfile import TemporaryDirectory
from collections import Counter
import json
import resource
import subprocess
import sys
import time
import zipfile
import struct
import wave
import io
import pack187 as p


def hit(n):
    # Original 1 kHz triangle, 50 ms decay followed by digital silence.
    pcm = bytearray(n*2)
    for i in range(min(n,2400)):
        struct.pack_into('<h', pcm, i*2, (12-abs(i%48-24))*(2400-i))
    return b'RIFF'+struct.pack('<I',36+len(pcm))+p.FMT+struct.pack('<I',len(pcm))+pcm


def refused(fn, *args):
    try:
        fn(*args)
    except (ValueError, FileExistsError, zipfile.BadZipFile):
        return
    raise AssertionError(args[0])


def synthetic(root):
    z = root/'demo.zip'
    path = 'Rhythm/00_Test/PCM/127_Hit.wav'
    with zipfile.ZipFile(z,'w') as f:
        f.writestr(path, hit(4096))
        f.writestr('Rhythm/00_Test/unknown', b'\x00opaque')
        f.writestr('empty/', b'')
    t = p.read(z)
    new = hit(4096)[:-2]+b'\x01\0'
    for b in (new[:-1], new[:30], hit(1), new[:24]+b'xxxx'+new[28:]):
        refused(p.replace,t,path,b)
    refused(p.replace,{**t,path.replace('Hit','other'):new},path,new)
    refused(p.replace,{**t,path.replace('127','128'):new},path,new)
    refused(p.replace,{**t,'Rhythm/00_Second':None},path,new)
    refused(p.patch,t,path,'invalid',[(0,b'A')])
    for spans in ([(-1,b'x')],[(1,b'ab'),(2,b'c')],[(len(new),b'x')]):
        refused(p.patch,t,path,p.sha(t[path]),spans)
    assert p.patch(t,path,p.sha(t[path]),[(len(new)-2,b'\x01')])[path] == new
    for name in ('../escape','/abs','a//b','a\\b','nul','a:b','a.','x/./y'):
        refused(p.write,{name:b''},root/'unsafe')
    refused(p.write,{'A':b'', 'a':b''},root/'unsafe')
    refused(p.write,{'a':b'', 'a/b':b''},root/'unsafe')
    assert not (root/'unsafe').exists()
    bad = root/'bad.zip'
    bad.write_bytes(z.read_bytes()[:-30])
    refused(p.read,bad)
    with zipfile.ZipFile(bad,'w') as f:
        link = zipfile.ZipInfo('link')
        link.external_attr = 0o120777 << 16
        f.writestr(link,'../x')
    refused(p.read,bad)
    (root/'new.wav').write_bytes(new)
    cmd = [sys.executable,'pack187.py',z,'--replace',path,root/'new.wav']
    token = subprocess.check_output(cmd).split()[-1].decode()
    dest = root/'export'
    save = cmd+['--save',dest,'--approve']
    assert subprocess.run(save+['bad'],stderr=subprocess.DEVNULL).returncode and not dest.exists()
    subprocess.check_call(save+[token])
    assert p.read(dest) == {**t,path:new}
    refused(p.write,t,dest)
    print('Synthetic preview, consent, unknown, empty folder, bad WAV, slots, spans, paths, links, truncation and overwrite passed')


def vendor(src, root, digest):
    start = time.perf_counter()
    assert p.sha(src.read_bytes()) == digest
    tree = p.read(src)
    rows = list(p.inventory(tree))
    print(src.name,digest,len(tree)-len(rows),'directories',len(rows),'files',Counter(r['kind'] for r in rows))
    with zipfile.ZipFile(src) as z:
        assert set(z.namelist()) <=  {k+('/' if v is None else '') for k,v in tree.items()}
        assert sum(not i.is_dir() for i in z.infolist()) == len(rows)
        for k,v in tree.items():
            if v is not None:
                assert z.read(k) == v
    p.write(tree,root/src.stem)
    assert p.read(root/src.stem) == tree
    assert not any(r['kind']=='unknown' for r in rows)
    for folder in sorted({r['path'].rsplit('/',2)[0] for r in rows if r['kind']=='wav'}):
        group = [r for r in rows if r['path'].startswith(folder+'/') and r['kind']!='mac']
        print(folder)
        for k in ('ncs','cpb','wav','ncm','ncg'):
            rr = [r for r in group if r['kind']==k]
            if not rr:
                continue
            assert sorted(r['slot'] for r in rr)==list(range(len(rr)))
            b = tree[rr[0]['path']]
            print(k,len(rr),Counter(r['size'] for r in rr) if k!='wav' else sum(r['frames'] for r in rr),
                  'first',b[:8].hex())
            if k=='wav':
                for r in rr:
                    with wave.open(io.BytesIO(tree[r['path']])) as w:
                        assert (w.getframerate(), w.getnchannels(), w.getsampwidth(), w.getnframes()) == (48000,1,2,r['frames'])
                target = max(rr,key=lambda r:r['slot'])
        path = target['path']
        wav = hit(target['frames'])
        edit = p.replace(tree,path,wav)
        dest = root/f"{src.stem}-{target['sha256'][:12]}"
        p.write(edit,dest)
        reread = p.read(dest)
        assert reread == {**tree,path:wav} and tree[path][:44]==wav[:44] and tree[path]!=wav
        print('only',path,'[44,%d)'%len(wav),target['sha256'],'->',p.sha(wav))
        del reread, edit
    assert p.sha(src.read_bytes()) == digest
    print('verified seconds %.3f, process peak KiB %d'%(time.perf_counter()-start,resource.getrusage(resource.RUSAGE_SELF).ru_maxrss))
    return rows


if __name__ == '__main__':
    if not __debug__:
        raise RuntimeError('tests require assertions')
    with TemporaryDirectory() as d:
        synthetic(Path(d))
        if len(sys.argv)>1:
            for line in Path('inputs.sha256').read_text().splitlines():
                digest,name = line.split()
                rows = vendor(Path(sys.argv[1])/name,Path(d),digest)
                data = json.dumps(rows,indent=2)+'\n'
                ref = Path(name+'.json')
                if ref.exists():
                    assert ref.read_text()==data
                else:
                    with ref.open('x') as out:
                        out.write(data)
