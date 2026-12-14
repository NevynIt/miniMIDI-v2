import hashlib,json,re,struct,subprocess,sys
from pathlib import Path
j=Path(sys.argv[1]).resolve(); d=j/"yd"; e=j/"evidence"
elf=d/"mm_pcm1g_capture.elf"; er=elf.read_bytes()
binbytes=(d/"mm_pcm1g_capture.bin").read_bytes()
uf2=(d/"mm_pcm1g_capture.uf2").read_bytes()
sha=lambda b:hashlib.sha256(b).hexdigest()
assert er[:7]==b"\x7fELF\x01\x01\x01"
_,ty,arch,ver,entry,phoff,shoff,flags,ehsz,phsz,phn,shsz,shn,shstrndx=struct.unpack_from("<16sHHIIIIIHHHHHH",er)
assert (ty,arch,ver,ehsz,phsz,shsz)==(2,40,1,52,32,40)
ph=[struct.unpack_from("<8I",er,phoff+i*phsz) for i in range(phn)]
sh=[struct.unpack_from("<10I",er,shoff+i*shsz) for i in range(shn)]
def sect(i):
    _,stype,_,_,so,sn,*_=sh[i]
    assert stype!=8
    return er[so:so+sn]
def cstr(bs,k): return bs[k:bs.index(0,k)].decode()
k={cstr(sect(shstrndx),s[0]):i for i,s in enumerate(sh)}
def size(name): return sh[k[name]][5]
bss=size(".bss"); vectors=size(".ram_vector_table"); data=size(".data")
assert sh[k[".bss"]][1]==8
s=k[".symtab"]; assert sh[s][9]==16
strtab=sect(sh[s][6]); syms={}
for n,v,nb,info,other,ks in struct.iter_unpack("<IIIBBH",sect(s)):
    name=cstr(strtab,n)
    if name: syms.setdefault(name,[]).append((v,nb,info,ks))
def sym(name):
    [one]=syms[name]; return one
def obj(name):
    v,n,i,q=sym(name)
    assert i&0xf==1 and sh[q][3]<=v and v+n<=sh[q][3]+sh[q][5]
    off=v-sh[q][3]; return v,sect(q)[off:off+n]
beg=0x10000000; lim=beg+4*1024*1024; p=beg; rebuilt=b""
maptxt=(d/"mm_pcm1g_capture.elf.map").read_text()
assert re.search(r"^FLASH\s+0x10000000\s+0x00400000\s+xr\b",maptxt,re.M)
for base,part in sorted((pa,er[off:off+n]) for typ,off,va,pa,n,memsize,flg,align in ph if typ==1 and n):
    assert base==p; rebuilt+=part; p+=len(part)
assert p<=lim and rebuilt==binbytes==(d/"mm_pcm1g_capture.objcopy.bin").read_bytes()
assert p==sym("__flash_binary_end")[0]
boot2=sect(k[".boot2"])
assert len(boot2)==256 and boot2==binbytes[:256] and sha(boot2)=="7299078ca15ddbe106b0efe5df43e3eede6e4fcbca0264c0792b9267bb5bca15"
msp,vec=struct.unpack_from("<II",binbytes,0x100)
assert msp==sym("__StackTop")[0]==0x20042000
assert vec&1 and beg+0x100<=vec<p and entry&1 and beg+0x100<=entry<p
assert len(uf2)%512==0 and len(uf2)>=512
blocks=[]
for i in range(len(uf2)//512):
    raw=uf2[i*512:(i+1)*512]
    a,b,f,at,n,q,N,fam=struct.unpack_from("<8I",raw)
    assert (a,b,f,n,q,N,fam)==(0x0a324655,0x9e5d5157,0x2000,256,i,len(uf2)//512,0xe48bff56)
    assert at==beg+256*i and raw[32+n:508]==bytes(508-32-n)
    assert raw[508:]==struct.pack("<I",0x0ab16f30)
    blocks.append(raw[32:32+n])
uf=b"".join(blocks)
assert len(uf)-len(binbytes) in range(256)
assert uf==binbytes+bytes(len(uf)-len(binbytes))
end=beg+len(uf); erase=(end+4095)&~4095
assert erase<=lim
sector_image=uf+bytes(erase-end)
devv,dev=obj("p1_device_descriptor"); cfgv,cfg=obj("p1_config_descriptor")
for v,b in [(devv,dev),(cfgv,cfg)]: assert b==binbytes[v-beg:v-beg+len(b)]==uf[v-beg:v-beg+len(b)]
m=json.loads((j/"src/firmware/contracts/T070-source-map.json").read_bytes())
assert dev.hex()==m["source_only_expected"]["deviceHex"] and cfg.hex()==m["source_only_expected"]["configHex"]
assert dev==(e/"raw-host/device.raw").read_bytes() and cfg==(e/"raw-host/config.raw").read_bytes()
idprod="MiniMIDI V2 PCM IN YD p1g1"
assert idprod.encode()+b"\x00" in sect(k[".rodata"])
assert sha((e/"raw-host/epoch1.raw").read_bytes())==m["source_only_expected"]["pcm_epoch1_sha256"]
assert not any(re.match(r"^(p1g.*fake|p1_platform_fake|cdcd_|midid_|hidd_|tuh_|hcd_|stdio_usb|stdio_uart)",s) for s in syms)
qv,qd=obj("_usbd_qdef")
qbuf,slots,item=struct.unpack_from("<IHH",qd)
assert qbuf==sym("_usbd_qdef_buf")[0] and slots==16 and item==16 and sym("_usbd_qdef_buf")[1]==slots*item
assert sym("lin_buf_in")[1]==96 and sym("ep_in_sw_buf")[1]==192 and sym("ctrl_buf_1")[1]==64
assert sym("owner.0")[1]==1000
(e/"linked-device-config.bin").write_bytes(dev+cfg)
h=lambda n:f"0x{n:08x}"
info={
"elf_sha256":sha(er),"bin_sha256":sha(binbytes),"uf2_sha256":sha(uf2),
"flash":{"capacity_model_bytes":4*1024*1024,"start":h(beg),"binary_end_exclusive":h(p),"binary_bytes":len(binbytes),
    "boot2":"boot2_generic_03h SPI clkdiv 4","boot2_sha256":sha(boot2),"initial_msp":h(msp),"reset_vector":h(vec)},
"uf2":{"family":"0xe48bff56","addressed_end_exclusive":h(end),"addressed_bytes":len(uf),"addressed_sha256":sha(uf),"zero_pad_bytes":end-p,"blocks":len(blocks),"container_bytes":len(uf2)},
"writer_planning":{"method_ref":"environment/T022-stock-load-review.md","start":h(beg),"end_exclusive":h(erase),"sector_count":len(sector_image)//4096,"erase_sector_bytes":4096,"program_bytes":len(sector_image),"extra_zero_bytes_outside_verify":erase-end,"whole_sector_predicted_sha256":sha(sector_image),"verify_bytes":len(uf)},
"linked_descriptors":{"bytes":len(dev+cfg),"sha256":sha(dev+cfg),"device_hex":dev.hex(),"device_address":h(devv),"configuration_address":h(cfgv),"configuration_hex":cfg.hex(),"product":idprod,"serial_note":"SDK unique board ID string; not physical readback"},
"static_memory":{"sram_main_bytes":vectors+data+bss,"vectors_bytes":vectors,"initialized_sram_bytes":data,"bss_bytes":bss,"sdk_heap_reserve_bytes":size(".heap"),"core0_stack_reserve_bytes":size(".stack_dummy"),"one_owner_bytes":sym("owner.0")[1],"audio_fifo_bytes":192,"audio_control_buffer_bytes":64,"audio_linear_in_bytes":96,"usbd_queue_slots":slots,"usbd_item_bytes":item,"usbd_queue_buffer_bytes":slots*item,"usb_dpram": {"noncontrol_available_bytes":3840,"iso_in_rounded_alloc_bytes":128,"ep0_fixed_separate":True,"note":"source/target budget not live use"}}
}
(e/"payload.json").write_text(json.dumps(info,indent=2)+"\n")
print(json.dumps(info,indent=2))
