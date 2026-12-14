"""Compare emitted alloc sections/link relocations, not absolute DWARF paths."""
from pathlib import Path
import json,re,struct,shlex,sys
def getobj(path):
    b=path.read_bytes()
    sig,et,arch,ver,entry,po,so,flags,ehsz,phsz,phn,shsz,shn,shstrndx=struct.unpack_from('<16sHHIIIIIHHHHHH',b)
    assert sig[:7]==b"\x7fELF\x01\x01\x01" and (et,arch,shsz)==(1,40,40)
    secs=[struct.unpack_from('<10I',b,so+i*shsz) for i in range(shn)]
    def raw(i):
        _,type,_,_,off,n,*_=secs[i]
        return b[off:off+n] if type!=8 else bytes(n)
    def cstr(tab,off):
        return tab[off:tab.index(0,off)].decode()
    names=[cstr(raw(shstrndx),s[0]) for s in secs]
    symsec=names.index('.symtab')
    strtab=raw(secs[symsec][6])
    symbols=[(cstr(strtab,name),names[sec] if sec<len(secs) else sec,value,size,info) for
             name,value,size,info,other,sec in struct.iter_unpack('<IIIBBH',raw(symsec))]
    out={}
    for i,(_,type,flags,_,_,n,_,_,align,_) in enumerate(secs):
        if not flags&2 or not n: continue
        rels=[j for j,s in enumerate(secs) if s[1] in (4,9) and s[7]==i]
        assert len(rels)<=1 and (not rels or secs[rels[0]][1]==9)
        rows=[(offset,kind&255,symbols[kind>>8]) for offset,kind in struct.iter_unpack('<II',raw(rels[0]))] if rels else []
        out[names[i]]=(type,flags,n,align,raw(i),rows)
    return out

names={'core.c','withdraw.c','main.c','native_clock.c','wire.c','backend_tinyusb.c','usbd.c','usbd_control.c','dcd_rp2040.c','rp2040_usb.c','audio_device.c','tusb.c'}
def read_db(root):
    db=json.loads((root/'native/compile_commands.json').read_text())
    out={}
    for r in db:
        k=Path(r['file']).name
        if k not in names: continue
        assert k not in out
        argv=shlex.split(r['command'])
        out[k]=Path(r['directory'])/argv[argv.index('-o')+1]
    assert set(out)==names
    return out

old,new=map(read_db,map(Path,sys.argv[1:]))
adapter_changes={}
for k in sorted(old):
    a,b=getobj(old[k]),getobj(new[k])
    changed={s for s in set(a)|set(b) if a.get(s)!=b.get(s)}
    print(k,'changed alloc sections + relocations:',', '.join(sorted(changed)) or 'none')
    if k=='backend_tinyusb.c':
        assert changed == {'.text.p1_platform_init','.rodata.tud_descriptor_string_cb.str1.4','.bss.p1d2_boot_cookie'}
        s='.rodata.tud_descriptor_string_cb.str1.4'
        assert a[s][:4]==b[s][:4] and a[s][5]==b[s][5] and a[s][4].replace(b'YD p1d1\0',b'YD p1d2\0')==b[s][4] and a[s][4]!=b[s][4]
        for sec, desc in b.items():
            for offset,typ,sym in desc[5]:
                if 'p1d2_boot_cookie' in str(sym):
                    adapter_changes.setdefault(sec,[]).append((offset,typ,sym))
        assert set(adapter_changes)=={'.text.p1_platform_init'} and len(adapter_changes['.text.p1_platform_init'])==1
    elif k=='wire.c':
        [s]=changed
        assert s=='.rodata.p1_device_descriptor' and a[s][:4]==b[s][:4] and a[s][5]==b[s][5]
        assert a[s][4][12]==3 and b[s][4][12]==4 and a[s][4][:12]+a[s][4][13:]==b[s][4][:12]+b[s][4][13:]
    else:
        assert not changed, k
print('Cookie relocation (all adapter alloc sections):',adapter_changes)
