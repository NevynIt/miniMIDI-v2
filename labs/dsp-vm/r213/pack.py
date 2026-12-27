"""Profile-free FW-T02 v1. Only trusted, reviewed GCC ET_REL inputs."""
from pathlib import Path
import struct
import subprocess
import hashlib
import json

CPUS = {'cortex-m0plus':'v6S-M', 'cortex-m33':'v8-M.mainline'}
OUT = Path('out')


def require(condition, message):
    if not condition:
        raise ValueError(message)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def read(path, cpu, provider=False):
    data = path.read_bytes()
    require(52 <= len(data) <= 65536, 'size')
    h = struct.unpack_from('<16sHHIIIIIHHHHHH', data)
    require(h[0][:7] == b'\x7fELF\1\1\1' and h[1:4] == (1,40,1)
            and h[4:6] == (0,0) and h[7] == 0x5000000 and h[10] == 0
            and h[11] == 40 and h[6]+40*h[12] == len(data), 'ELF32 ARM EABI5 REL')
    rows = [struct.unpack_from('<10I',data,h[6]+40*i) for i in range(h[12])]

    def blob(i):
        require(i<len(rows),'index')
        row=rows[i]
        off,size=row[4:6]
        require(off+size<=h[6],'section overflow')
        return data[off:off+size]

    def string(table, pos):
        end=table.find(b'\0',pos)
        require(end>=pos,'bad name')
        return table[pos:end].decode('ascii')

    names=[string(blob(h[13]),r[0]) for r in rows]
    require(len(names)==len(set(names)), 'duplicate section')
    sections={}
    for i,r in enumerate(rows):
        if not (r[2]&2) or not r[5]:
            continue
        name=names[i]
        flags={'.entry.amp':6} if provider else {'.text':6,'.rodata':2,'.data':3,'.bss':3}
        require(name in flags and r[2]==flags[name] and r[1]==(8 if name=='.bss' else 1)
                and r[8] in (1,2,4,8) and r[5]<=65536,'unsupported section')
        sections[name]=dict(bytes=r[5],align=r[8],flags=r[2],
                            hex=None if r[1]==8 else blob(i).hex())
    required={'envelope'} if provider else {'init213','stop213','pulse213','step213','blocks213','wave213'}
    si=names.index('.symtab')
    strings=blob(rows[si][6])
    symbols=[]
    exports={}
    imports=[]
    for n,val,size,info,vis,idx in struct.iter_unpack('<IIIBBH',blob(si)):
        name=string(strings,n)
        if info==3:
            require(idx<len(names),'section symbol')
            name=names[idx]
        symbols.append(name)
        if info<16:
            continue
        require(info in (16,17,18) and not vis,'symbol type')
        if not idx:
            imports.append(name)
            continue
        require(idx<len(names) and names[idx] in sections and name not in exports,'export')
        offset=val
        if info==18:
            require(val&1,'Thumb function')
            offset-=1
        require(size and offset+size<=rows[idx][5],'symbol overflow')
        exports[name]=dict(section=names[idx],offset=offset,bytes=size,thumb=info==18)
    require(set(exports)==required and imports==([] if provider else ['envelope']),'exports/imports')
    rel=[]
    for i,row in enumerate(rows):
        if row[1] not in (4,9):
            continue
        require(not provider and names[i]=='.rel.text' and row[1]==9 and row[6]==si
                and row[7]==names.index('.text') and row[9]==8,'relocation section')
        for off,info in struct.iter_unpack('<II',blob(i)):
            kind=info&255
            require(kind in (2,10) and info>>8<len(symbols),'relocation type')
            target=symbols[info>>8]
            require(off+4<=sections['.text']['bytes'] and off%(4 if kind==2 else 2)==0,'site')
            require(target in (sections if kind==2 else ['stop213','envelope']),'symbol')
            bits=blob(row[7])[off:off+4]
            require(bits==(bytes(4) if kind==2 else bytes.fromhex('fff7feff')),'REL addend')
            rel.append(dict(section='.text',offset=off,type='R_ARM_ABS32' if kind==2 else 'R_ARM_THM_CALL',
                            symbol=target,addend=0 if kind==2 else -4))
    require(provider or sorted(r['symbol'] for r in rel)==sorted(['.bss','.bss','.data','.rodata','stop213','envelope']),'closure')
    approved=json.loads(Path('approved.json').read_text())
    require(sha(data)==approved[cpu+'-'+('envelope' if provider else 'voice')],'unreviewed object or ISA')
    attr=subprocess.check_output(['arm-none-eabi-readelf','-A',path],text=True)
    require('Tag_CPU_arch: '+CPUS[cpu]+'\n' in attr,'ISA')
    return dict(object_sha256=sha(data),sections=sections,exports=exports,imports=imports,relocations=rel)


def package():
    variants={}
    for cpu,isa in CPUS.items():
        variants[cpu]=dict(isa=isa,voice=read(OUT/(cpu+'-voice.o'),cpu),
                           envelope=read(OUT/(cpu+'-envelope.o'),cpu,True))
    return dict(format='miniMIDI.T02/1',module='pulse213',abi='AAPCS32-soft-Thumb-LE',fw=1,
                binding='offline-REL',lifecycle=dict(init='init213',pb='pulse213',stop='stop213'),
                requires={'envelope':'R35/1'},state=dict(bytes=140,align=4),
                limits=dict(frames=32,voices=1,events=4,calls=1,heap=0,qualified=False),variants=variants)


if __name__=='__main__':
    (OUT/'pulse.json').write_text(json.dumps(package(),sort_keys=True,indent=2)+'\n')
