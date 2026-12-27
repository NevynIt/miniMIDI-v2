"""Install a reviewed browser export into a new desktop tree only."""
import argparse
import json
from pathlib import Path
import pack187 as pack


def plan(tree, path, b):
    a=tree[path]
    if pack.kind(path)=='wav':
        n=pack.frames(a)
        frames=pack.frames(b)
        print('Replace shared PCM slot. Target frames',n,'trim',max(0,frames-n),'zero pad',max(0,n-frames))
        return pack.replace(tree,path,a[:44]+b[44:].ljust(n*2,b'\0')[:n*2])
    tr=path.startswith('Tracks/')
    size=160780 if tr else 169092
    pack.require(pack.kind(path)=='ncs' and len(a)==len(b)==size and
                 a[:4]==(b'USER' if tr else b'RUSE') and int.from_bytes(a[4:8],'little')==size,'wrong template')
    allowed={52,1636 if tr else 996}
    for i in range(32):
        allowed.update(740+i*(28 if tr else 8)+j for j in ([0,*range(4,28)] if tr else range(4)))
    diff=[(i,x,y) for i,(x,y) in enumerate(zip(a,b)) if x!=y]
    pack.require(all(i in allowed for i,x,y in diff),'outside phrase spans')
    print('offset, old, new',diff)
    return pack.patch(tree,path,pack.sha(a),[(i,bytes([y])) for i,x,y in diff]) if diff else tree


if __name__=='__main__':
    parser=argparse.ArgumentParser()
    for arg in ['source','path','export','--approve','--save']:
        parser.add_argument(arg)
    args=parser.parse_args()
    tree=pack.read(args.source)
    f=Path(args.export)
    pack.require(f.is_file() and f.stat().st_size<=64<<20,'export size')
    edited=plan(tree,args.path,f.read_bytes())
    print(args.path,pack.sha(tree[args.path]),'->',pack.sha(edited[args.path]))
    token=pack.sha(json.dumps([args.path,sorted(tree),list(pack.inventory(tree)),list(pack.inventory(edited))]).encode())
    print('Preview SHA256',token)
    if args.save:
        pack.require(args.approve==token and Path(args.source).resolve() not in Path(args.save).resolve().parents,'review first')
        pack.write(edited,args.save)
        print('Verified')
