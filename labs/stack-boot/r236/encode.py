"""Offline conversion of pinned R234 LINK/1 files only. No relocations."""
import struct
def word(*args):return struct.pack('<'+'I'*len(args),*args)

def encode(im):
    cpu=6 if im['cpu']=='cortex-m0plus' else 8
    ctx=int(im['mode']=='context')
    assert im['format']=='miniMIDI.LINK/1' and im['lifecycle']==['init213']
    assert im['pb']=='port234' and im['stop']=='stop213'
    sy=im['symbols']
    base=im['base']
    raw=bytearray(1024)
    head=word(1,cpu,base,im['bytes'],ctx,sy['init213'],sy['port234'],sy['stop213'],ctx*sy['A'])
    assert im['bind']==([dict(address=sy['table'],hex=word(sy['A']).hex())] if ctx else [])
    for name in ['.text','.entry.amp','.rodata','.data','.port','.bss','state','A','B','table']:
        r=im['copy'].get(name) or im['zero'].get(name)
        if not r:
            assert name=='table' and not ctx
            head+=word(0,0)
            continue
        off=r['address']-base
        assert r['address']==sy[name] and 0<=off<off+r['bytes']<=1024
        head+=word(r['address'],r['bytes'])
        if r['hex']:
            data=bytes.fromhex(r['hex'])
            assert len(data)==r['bytes']
            raw[off:off+len(data)]=data
    return head+raw


if __name__=="__main__":
    import json, sys
    from pathlib import Path
    Path(sys.argv[2]).write_bytes(encode(json.loads(Path(sys.argv[1]).read_text())))
