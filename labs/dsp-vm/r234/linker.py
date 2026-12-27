"""FW-T02-LINK v1. Offline, pinned R213 package only."""
import hashlib
import json
import struct
from graphlib import TopologicalSorter

PIN = '7bcdd2db84f3343bfcd218162df9d0d105132d91420e2827fa5997e402883846'
PORT = {'direct':'70b50446054dfff7feff202805d10c34202608cc08c5013efbd170bd00000000',
        'context':'70b504461568fff7feff202805d10c34202608cc08c5013efbd170bd'}


def require(ok, msg):
    if not ok:
        raise ValueError(msg)


def word(n):
    require(0 <= n < 2**32, 'word overflow')
    return struct.pack('<I', n)


def branch(d):
    require(-2**24 <= d < 2**24 and not d & 1, 'BL range or alignment')
    s = (d >> 24) & 1
    j1 = 1 ^ s ^ ((d >> 23) & 1)
    j2 = 1 ^ s ^ ((d >> 22) & 1)
    return struct.pack('<HH', 0xf000 | s << 10 | (d >> 12 & 1023),
                       0xd000 | j1 << 13 | j2 << 11 | (d >> 1 & 2047))


def resolve(pieces, imports):
    """Collect all symbols before checking imports. No init-order edges here."""
    symbols = {}
    for exports in pieces:
        for name, addr in exports.items():
            require(name not in symbols, 'duplicate export')
            symbols[name] = addr
    require(set(imports) <= symbols.keys(), 'missing export')
    return symbols


def startup(deps):
    require(all(set(v) <= deps.keys() for v in deps.values()), 'missing init')
    return list(TopologicalSorter(deps).static_order())


def fix(kind, site, symbol, addend):
    if kind == 'R_ARM_ABS32':
        require(site % 4 == 0, 'unaligned word')
        return word(symbol + addend)
    require(kind == 'R_ARM_THM_CALL' and symbol & 1, 'unsupported or not Thumb')
    return branch((symbol & ~1) + addend - site)


def bind(image, sink):
    require(image['mode']=='context' and sink in image['ports'], 'immutable or unknown port')
    return dict(address=image['symbols']['table'], hex=word(image['ports'][sink]).hex())


def link(package, cpu, mode, base, size=2048, sink='A'):
    require(hashlib.sha256(package).hexdigest()==PIN, 'unreviewed package')
    variants=json.loads(package)['variants']
    require(cpu in variants and mode in PORT and sink in ('A','B'), 'target/profile')
    require(base%8==0 and base>=0x20000000 and size>0 and
            base+size<=0x20000000+(264 if cpu=='cortex-m0plus' else 520)*1024, 'arena')
    modules=variants[cpu]
    sections={}
    cursor=base
    def allocate(name,n,align,data=None):
        nonlocal cursor
        addr=(cursor+align-1)&-align
        cursor=addr+n
        require(cursor<=base+size, 'capacity')
        sections[name]=dict(address=addr,bytes=n,hex=data)
        return addr
    for name in ['.text','.entry.amp','.rodata','.data','.bss']:
        item=modules['envelope' if name=='.entry.amp' else 'voice']['sections'][name]
        allocate(name,item['bytes'],item['align'],item['hex'])
    port=allocate('.port',len(PORT[mode])//2,4,PORT[mode])
    allocate('state',140,4)
    ports={k:allocate(k,128,4) for k in 'AB'}
    if mode=='context':
        allocate('table',4,4)
    exports=[{k:v['address'] for k,v in sections.items()},
             {'port234':port|1,**({'sink234':ports[sink]} if mode=='direct' else {})}]
    for m in (modules['voice'],modules['envelope']):
        exports.append({name:(sections[e['section']]['address']+e['offset']) | int(e['thumb'])
                        for name,e in m['exports'].items()})
    symbols=resolve(exports,modules['voice']['imports'])
    rel=modules['voice']['relocations']+[dict(section='.port',offset=6,
        type='R_ARM_THM_CALL',symbol='pulse213',addend=-4)]
    if mode=='direct':
        rel.append(dict(section='.port',offset=28,type='R_ARM_ABS32',symbol='sink234',addend=0))
    for r in rel:
        sec=sections[r['section']]
        data=bytearray.fromhex(sec['hex'])
        i=r['offset']
        r['site']=sec['address']+i
        encoded=fix(r['type'],r['site'],symbols[r['symbol']],r['addend'])
        data[i:i+4]=encoded
        sec['hex']=data.hex()
        r['patched']=encoded.hex()
    image=dict(format='miniMIDI.LINK/1',source=PIN,cpu=cpu,mode=mode,base=base,
               bytes=cursor-base,symbols=symbols,ports=ports,relocations=rel,
               copy={k:v for k,v in sections.items() if v['hex']},
               zero={k:v for k,v in sections.items() if not v['hex']},
               lifecycle=startup({'init213':[]}),pb='port234',stop='stop213',qualified=False)
    image['bind']=[bind(image,sink)] if mode=='context' else []
    return image
