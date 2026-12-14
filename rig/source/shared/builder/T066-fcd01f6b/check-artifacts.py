from pathlib import Path
import hashlib, json, re, struct, sys, subprocess
j=Path(sys.argv[1]).resolve(); ev=j/"evidence"
m=json.loads((ev/"source-map.json").read_bytes())
elf=j/"native/ep0yd_link.elf"; er=elf.read_bytes()
binbytes=(j/"ep0yd_link.bin").read_bytes(); uf2=(j/"ep0yd_link.uf2").read_bytes()
sha=lambda b:hashlib.sha256(b).hexdigest()
assert er[:7]==b"\x7fELF\x01\x01\x01"
e=struct.unpack_from("<16sHHIIIIIHHHHHH",er)
_,ty,arch,ver,entry,phoff,shoff,flags,ehsz,phsz,phn,shsz,shn,shstrndx=e
assert (ty,arch,ver,ehsz,phsz,shsz)==(2,40,1,52,32,40)
ph=[struct.unpack_from("<8I",er,phoff+i*phsz) for i in range(phn)]
sh=[struct.unpack_from("<10I",er,shoff+i*shsz) for i in range(shn)]
def section_data(k):
    _,stype,_,_,so,sn,*_=sh[k]
    assert stype!=8
    return er[so:so+sn]
def cstr(bs,k): return bs[k:bs.index(0,k)].decode()
shname={i:cstr(section_data(shstrndx),s[0]) for i,s in enumerate(sh)}
ki={v:k for k,v in shname.items()}
assert sh[ki[".bss"]][1]==8
symtab=ki[".symtab"]
assert sh[symtab][9]==16
strtab=section_data(sh[symtab][6]); syms={}
for n,v,nb,info,other,ks in struct.iter_unpack("<IIIBBH",section_data(symtab)):
    name=cstr(strtab,n)
    if name: syms.setdefault(name,[]).append((v,nb,info,ks))
def sym(name):
    [one]=syms[name]; return one
def obj(name):
    v,n,info,k=sym(name)
    assert info&0xf==1 and sh[k][3]<=v and v+n<=sh[k][3]+sh[k][5]
    off=v-sh[k][3]
    b=section_data(k)[off:off+n]
    assert len(b)==n
    return v,b
beg=0x10000000; lim=beg+4*1024*1024
assert (j/"native/pico_flash_region.ld").read_text().strip()=="FLASH(rx) : ORIGIN = 0x10000000, LENGTH = (4 * 1024 * 1024)"
assert "--script=" in (j/"native/build.ninja").read_text() and "rp2040/memmap_default.ld" in (j/"native/build.ninja").read_text()
chunks=sorted((pa,er[off:off+filesize]) for typ,off,va,pa,filesize,memsz,pflags,align in ph if typ==1 and filesize)
p=beg; combined=b""
for base,part in chunks:
    assert base==p; combined+=part; p+=len(part)
assert p<=lim and combined==binbytes
assert p==sym("__flash_binary_end")[0]
boot2=section_data(ki[".boot2"])
assert len(boot2)==256 and boot2==binbytes[:256] and sha(boot2)==m["board"]["boot2_reference_sha256"]
msp,vec=struct.unpack_from("<II",binbytes,0x100)
assert msp==sym("__StackTop")[0]==0x20042000
assert vec&1 and beg+0x100<=vec<p
assert entry&1 and beg+0x100<=entry<p
assert len(uf2)%512==0 and len(uf2)>=512
blocks=[]
for k in range(len(uf2)//512):
    raw=uf2[k*512:(k+1)*512]
    a,b,f,at,n,i,N,fam=struct.unpack_from("<8I",raw)
    assert (a,b,f,n,i,N,fam)==(0x0a324655,0x9e5d5157,0x2000,256,k,len(uf2)//512,0xe48bff56)
    assert at==beg+256*k
    assert raw[32+n:508]==bytes(508-32-n) and raw[508:]==struct.pack("<I",0x0ab16f30)
    blocks.append(raw[32:32+n])
uf=b"".join(blocks)
assert len(uf)-len(binbytes) in range(256)
assert uf==binbytes+bytes(len(uf)-len(binbytes))
end=beg+len(uf); erase=(end+4095)&~4095
assert erase<=lim
sector_image=uf+bytes(erase-end)
devv,dev=obj("device"); cfgv,cfg=obj("config"); prodv,prod=obj("product")
authv,exact=obj("exact.0")
for v,b in [(devv,dev),(cfgv,cfg),(prodv,prod),(authv,exact)]:
    assert b==binbytes[v-beg:v-beg+len(b)]==uf[v-beg:v-beg+len(b)]
assert dev.hex()==m["expected"]["device_hex"] and cfg.hex()==m["expected"]["configuration_hex"]
assert prod==m["expected"]["product"].encode()+b"\0" and exact.hex()==m["expected"]["stimulus_setup_hex"]
assert not any(re.match(r"^(audiod|tud_audio|tud_hid_(?:n_)?(?:ready|report$)|ep0obs_test|.*permit|.*grant)",name) for name in syms)
(ev/"linked-device-config.bin").write_bytes(dev+cfg)
def fmt(x): return f"0x{x:08x}"
payload={
    "elf_sha256":sha(er),"bin_sha256":sha(binbytes),"uf2_sha256":sha(uf2),
    "boot2":{"name":"boot2_generic_03h","clkdiv":4,"sha256":sha(boot2)},
    "flash":{"start":fmt(beg),"board_end_exclusive":fmt(lim),"bin_end_exclusive":fmt(p),"bin_bytes":len(binbytes),"initial_msp":fmt(msp),"reset_vector":fmt(vec)},
    "uf2":{"family":"0xe48bff56","addressed_end_exclusive":fmt(end),"addressed_bytes":len(uf),"addressed_sha256":sha(uf),"zero_pad_bytes":end-p,"blocks":len(blocks),"container_bytes":len(uf2)},
    "stock_writer":{"source":"environment/T022-stock-load-review.md","start":fmt(beg),"end_exclusive":fmt(erase),"sector_count":len(sector_image)//4096,"sector_bytes":4096,"program_bytes":len(sector_image),"extra_zero_bytes_outside_verify":erase-end,"whole_sector_predicted_sha256":sha(sector_image),"verify_bytes":len(uf)},
    "linked_descriptors":{"bytes":len(dev+cfg),"sha256":sha(dev+cfg),"device_hex":dev.hex(),"configuration_hex":cfg.hex(),"device_address":fmt(devv),"configuration_address":fmt(cfgv),"product_address":fmt(prodv),"product":prod[:-1].decode(),"manufacturer_index":dev[14],"product_index":dev[15],"serial_index":dev[16],"serial_source":"pico_get_unique_board_id_string (physical value not verified by build)","setup_hex":exact.hex(),"setup_address":fmt(authv)}
}
def dump(name,d):
    (ev/name).write_text(json.dumps(d,indent=2)+"\n")
    print(json.dumps(d,indent=2))
dump("payload.json",payload)

# Parse the candidate ELF's own DWARF; anchors must agree with local ELF symbols.
dwarf=subprocess.check_output(["arm-none-eabi-readelf","--debug-dump=info",str(elf)],text=True)
dies={}; stack={}; current=None
for line in dwarf.splitlines():
    d=re.match(r"\s*<(\d+)><([0-9a-f]+)>: Abbrev Number: \d+ \((DW_TAG_[a-z_]+)\)",line)
    if d:
        lev,off,tag=int(d[1]),int(d[2],16),d[3]
        current={"offset":off,"tag":tag,"attr":{},"children":[]}; dies[off]=current
        if lev: stack[lev-1]["children"].append(current)
        stack[lev]=current
    elif "Abbrev Number: 0" in line:
        current=None
    elif current:
        a=re.match(r"\s*<[0-9a-f]+>\s+DW_AT_([a-z_]+)\s*:\s+(.*)",line)
        if a: current["attr"][a[1]]=a[2]
def nm(d): return d["attr"].get("name","").rsplit("): ",1)[-1]
def number(d,k): return int(d["attr"][k].split()[0],0)
def target(d): return dies[int(d["attr"]["type"].strip("<>"),16)]
def base(d):
    while d["tag"] in {"DW_TAG_typedef","DW_TAG_volatile_type","DW_TAG_const_type"}: d=target(d)
    return d
def vd(name):
    [d]=[d for d in dies.values() if d["tag"]=="DW_TAG_variable" and nm(d)==name and "DW_OP_addr:" in d["attr"].get("location","")]
    v,n,info,k=sym(name)
    assert v==int(re.search(r"DW_OP_addr: ([0-9a-f]+)",d["attr"]["location"])[1],16)
    assert info==1 and shname[k]==".bss"
    assert v%8==0 and 0x20000000<=sym("__bss_start__")[0]<=v<v+n<=sym("__bss_end__")[0]<0x20040000
    t=target(d)
    assert int(base(t)["attr"]["byte_size"])==n
    return v,n,t,d["offset"]
cv,cn,ct,cd=vd("ep0obs_yd_boot_cookie")
assert ct["tag"]=="DW_TAG_volatile_type" and nm(target(ct))=="uint64_t" and cn==8
ov,on,ot,od=vd("observation")
assert ot["tag"]=="DW_TAG_structure_type" and nm(ot)=="ep0obs"
assert (ov+on<=cv or cv+cn<=ov) and on+cn<=64 and not (on%4 or cn%4)
f={}; field_info={}; enums={}
for d in ot["children"]:
    assert d["tag"]=="DW_TAG_member"
    name=nm(d); off=number(d,"data_member_location")
    t=target(d); b=base(t); n=number(b,"byte_size"); f[name]=[off,n]
    field_info[name]={"offset":off,"bytes":n,"type":nm(t),"encoding":b["attr"].get("encoding")}
    if b["tag"]=="DW_TAG_enumeration_type":
        enums[name]={nm(x):number(x,"const_value") for x in b["children"]}
assert f=={"phase":[0,1],"fault":[1,1],"setup_seq":[4,4],"tag":[8,4],"epoch":[12,4],"pending":[16,4],"configuration":[20,4],"started":[24,8],"last":[32,8],"unsafe_history":[40,1],"matched_context":[41,1]}
assert (enums["phase"]["E0_IDLE"],enums["phase"]["E0_OBSERVED"],enums["phase"]["E0_FAILED"],enums["fault"]["E0_NONE"])==(0,10,11,0)
layout={
    "candidate":"T065-fcd01f6b",
    "filemap_sha256":sha((ev/"source-map.json").read_bytes()),
    "elf_sha256":sha(er),
    "endian":"little",
    "windows":{
        "cookie":{"address":cv,"base_hex":fmt(cv),"end_exclusive":fmt(cv+cn),"bytes":cn,"words":cn//4,"section":".bss","symbol":"ep0obs_yd_boot_cookie","type":"volatile uint64_t","alignment_observed":8,"dwarf_die":hex(cd)},
        "observer":{"address":ov,"base_hex":fmt(ov),"end_exclusive":fmt(ov+on),"bytes":on,"words":on//4,"section":".bss","symbol":"observation","type":"struct ep0obs","alignment_observed":8,"dwarf_die":hex(od)}
    },
    "read_bytes_per_set":cn+on,
    "maximum_sets":4,"max_bytes_per_set":64,"bytes_if_four_sets":4*(cn+on),
    "fields":f,"field_details":field_info,"enums":enums,
    "padding":[[2,2],[42,6]],
    "phase_idle":enums["phase"]["E0_IDLE"],"phase_observed":enums["phase"]["E0_OBSERVED"],"fault_none":enums["fault"]["E0_NONE"],
    "timestamps":"uint64 microseconds from device timer; compare sample ordering, not wall time",
    "cookie_invariant":"Zero BSS; non-security nonzero cookie written once before serial and USB init after read-only ROSC sample gates. No RAM readout via USB. Each SRAM capture is non-atomic; compare independent equal samples per anchor."
}
dump("sram-layout.json",layout)
