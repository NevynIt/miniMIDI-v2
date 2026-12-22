"""Private handoff only. The board images contain the identity gate."""
from pathlib import Path
import hashlib, struct, zipfile

root=Path(__file__).resolve().parent
proof=(root/'results/arm.txt').read_text()
manifest=[]
with zipfile.ZipFile(root/'build/R144-private.zip','w',zipfile.ZIP_DEFLATED) as out:
    for role in 'ABCD':
        name=f'build/{"r9_weact" if role=="A" else "pico"}/q_{role}.uf2'
        data=(root/name).read_bytes()
        digest=hashlib.sha256(data).hexdigest()
        assert digest+'  '+name in proof
        manifest.append(digest+'  '+Path(name).name)
        frames=[struct.unpack_from('<8I',data,i) for i in range(0,len(data),512)]
        assert all(f[0]==0x0a324655 and f[1]==0x9e5d5157 and f[4]==256 for f in frames)
        if role=='A':
            assert {f[7] for f in frames}=={0xe48bff57,0xe48bff59}
        else:
            assert {f[7] for f in frames}=={0xe48bff56}
            assert frames[0][3]==(0x10010000 if role=='D' else 0x10000000)
        out.writestr(Path(name).name,data)
    out.writestr('SHA256SUMS','\n'.join(manifest)+'\n')
    for f in ['README.md','results/arm.txt','results/native.txt','results/closed.txt']:
        out.write(root/f,f)
