from pathlib import Path
import hashlib,json,re,struct,subprocess,sys
j=Path(sys.argv[1]).resolve(); e=j/"evidence"
elf=j/"native/pcm1d_probe.elf"; er=elf.read_bytes()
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
beg=0x10000000; lim=beg+4*1024*1024; p=beg
assert (j/"native/pico_flash_region.ld").read_text().strip()=="FLASH(rx) : ORIGIN = 0x10000000, LENGTH = (4 * 1024 * 1024)"
for pa,n in sorted((pa,n) for typ,off,va,pa,n,memsize,flg,align in ph if typ==1 and n):
    assert pa==p
    p += n
assert p==sym("__flash_binary_end")[0] and p<=lim
boot2=sect(k[".boot2"])
boots=sha(boot2)
assert len(boot2)==256 and boots=="7299078ca15ddbe106b0efe5df43e3eede6e4fcbca0264c0792b9267bb5bca15"
msp,vec=struct.unpack_from("<II",sect(k[".text"]))
assert msp==sym("__StackTop")[0]==0x20042000
assert vec&1 and beg+0x100<=vec<p and entry&1 and beg+0x100<=entry<p
devv,dev=obj("p1_device_descriptor"); cfgv,cfg=obj("p1_config_descriptor")
assert tuple(dev)==tuple(bytes.fromhex("12010002ef020140feca0940030301020301"))
t034=json.loads((Path(__import__("os").environ["TINYRIG_SHARED"])/"architect/T034-pcm1.json").read_bytes())
assert len(cfg)==127 and sha(cfg)=="e78b715cfbc9cdc7341ce345a17379abcc5f7aedd9b6aeceb872eb30cfc22982"
[product_raw]=re.findall(rb"MiniMIDI V2 PCM IN YD p1[a-z0-9]{2}\x00",sect(k[".rodata"]))
product=product_raw[:-1].decode()
v,nb,info,q=sym("tud_vendor_control_xfer_cb")
assert info>>4==2 and info&0xf==2 and nb==4 # weak func, Thumb value has low bit
assert ((v&~1)-sh[q][3])>=0
off=(v&~1)-sh[q][3]
assert sect(q)[off:off+nb]==b"\x00\x20\x70\x47" # movs r0,#0; bx lr
assert not any(re.match(r"^(p1_snapshot|pdw.*reply|p1_platform_fake|cdcd_|midid_|hidd_|tuh_|hcd_|stdio_usb|stdio_uart|frequency_count_khz)",s) for s in syms)
qv,qd=obj("_usbd_qdef")
qbuf,slots,item=struct.unpack_from("<IHH",qd)
assert qbuf==sym("_usbd_qdef_buf")[0] and slots==16 and item==16 and sym("_usbd_qdef_buf")[1]==slots*item
assert sym("lin_buf_in")[1]==96 and sym("ep_in_sw_buf")[1]==192 and sym("ctrl_buf_1")[1]==64
bss=size(".bss"); vectors=size(".ram_vector_table"); data=size(".data")
assert sh[k[".bss"]][1]==8
h=lambda n:f"0x{n:08x}"
info={
"elf_sha256":sha(er),
"offline_only":"Unstripped ELF inspection; no application BIN/UF2 generated",
"flash":{"capacity_model_bytes":4*1024*1024,"start":h(beg),"linked_end_exclusive":h(p),"load_bytes":p-beg,
    "boot2":"boot2_generic_03h SPI clkdiv 4","boot2_sha256":boots,"initial_msp":h(msp),"reset_vector":h(vec)},
"linked_descriptors":{"bytes":len(dev+cfg),"sha256":sha(dev+cfg),"device_hex":dev.hex(),"device_address":h(devv),"configuration_address":h(cfgv),"configuration_hex":cfg.hex(),"product_actual":product,"product_expected":"MiniMIDI V2 PCM IN YD p1d1","matches_expected_product":product=="MiniMIDI V2 PCM IN YD p1d1","serial_note":"SDK unique board ID string; not physical readback"},
"static_memory":{"sram_main_bytes":vectors+data+bss,"vectors_bytes":vectors,"initialized_sram_bytes":data,"bss_bytes":bss,"sdk_heap_reserve_bytes":size(".heap"),"core0_stack_reserve_bytes":size(".stack_dummy"),"one_owner_bytes":sym("device")[1],"audio_fifo_bytes":192,"audio_control_buffer_bytes":64,"audio_linear_in_bytes":96,"usbd_queue_slots":slots,"usbd_item_bytes":item,"usbd_queue_buffer_bytes":slots*item,"usb_dpram": {"noncontrol_region_bytes":3712,"iso_in_rounded_alloc_bytes":128,"ep0_fixed_separate":True,"note":"source/target budget not live use"}}
}
(e/"elf-identity.json").write_text(json.dumps(info,indent=2)+"\n")
print(json.dumps(info,indent=2))
# Decode DWARF from exact linked ELF; select the compilation unit that owns device.
dwarf=subprocess.check_output(["arm-none-eabi-readelf","--debug-dump=info",str(elf)],text=True)
dies={}; stack={}; current=None
for line in dwarf.splitlines():
    d=re.match(r"\s*<(\d+)><([0-9a-f]+)>: Abbrev Number: \d+ \((DW_TAG_[a-z_]+)\)",line)
    if d:
        lev,off,tag=int(d[1]),int(d[2],16),d[3]
        current={"offset":off,"tag":tag,"attr":{},"children":[]}; dies[off]=current
        if lev: stack[lev-1]["children"].append(current)
        stack[lev]=current
    elif "Abbrev Number: 0" in line: current=None
    elif current:
        a=re.match(r"\s*<[0-9a-f]+>\s+DW_AT_([a-z_]+)\s*:\s+(.*)",line)
        if a: current["attr"][a[1]]=a[2]
def nm(d): return d["attr"].get("name","").rsplit("): ",1)[-1]
def number(d,k): return int(d["attr"][k].split()[0],0)
def target(d): return dies[int(d["attr"]["type"].strip("<>"),16)]
def base(d):
    while d["tag"] in {"DW_TAG_typedef","DW_TAG_volatile_type","DW_TAG_const_type"}: d=target(d)
    return d
def extent(d):
    b=base(d)
    if b["tag"]=="DW_TAG_array_type":
        sub=b["children"]; assert len(sub)==1 and sub[0]["tag"]=="DW_TAG_subrange_type"
        return extent(target(b))*(number(sub[0],"upper_bound")+1)
    return number(b,"byte_size")
def fields(t,absbase):
    t=base(t); assert t["tag"]=="DW_TAG_structure_type"
    r={}
    for d in t["children"]:
        assert d["tag"]=="DW_TAG_member"; y=target(d); b=base(y)
        name=nm(d); off=number(d,"data_member_location")
        r[name]={"offset":off,"address":h(absbase+off),"bytes":extent(y),"type":nm(y) or b["tag"]}
        if b["tag"]=="DW_TAG_array_type":
            r[name]["element_count"]=number(b["children"][0],"upper_bound")+1
            r[name]["element_type"]=nm(target(b))
    return r
def var(name):
    v,nb,info,sec=sym(name)
    [d]=[d for d in dies.values() if d["tag"]=="DW_TAG_variable" and nm(d)==name and f"DW_OP_addr: {v:08x}" in d["attr"].get("location","")]
    b=base(target(d))
    assert sec==k[".bss"] and extent(b)==nb
    assert 0x20000000<=sym("__bss_start__")[0]<=v<v+nb<=sym("__bss_end__")[0]<0x20040000
    return v,nb,b,d
av,an,at,ad=var("device")
assert nm(at)=="mm_pcm1" and an==1152
m={nm(d):d for d in at["children"]}
rd=m["withdrawal"]; rt=base(target(rd)); ro=number(rd,"data_member_location"); rv=av+ro; rn=extent(rt)
assert nm(rt)=="wd_record" and ro==256 and rn==720 and rv%8==0
r=fields(rt,rv)
owner=base(target(next(d for d in rt["children"] if nm(d)=="old")))
samp=base(target(next(d for d in rt["children"] if nm(d)=="before")))
ov,on,ot,od=var("owner")
assert on==4 and ot["tag"]=="DW_TAG_pointer_type"
layout={"elf_sha256":sha(er),"scope":"Offline DWARF decode only; not a readable-address authorization, not a wire ABI", "endian":"little",
 "device":{"address":h(av),"size":an,"section":".bss","type":nm(at),"dwarf_die":hex(ad["offset"])},
 "owner_slot":{"address":h(ov),"size":on,"section":".bss","expected_active_value":h(av),"note":"Do not follow pointer"},
 "withdrawal":{"address":h(rv),"end_exclusive":h(rv+rn),"size":rn,"device_offset":ro,"marker_expected":"PDW1","version_expected":1,"dwarf_die":hex(rt["offset"]),"fields":r},
 "nested":{nm(owner):fields(owner,rv+r["old"]["offset"]),nm(samp):{"member_offsets_relative_to_sample":{k:{"offset":v["offset"],"bytes":v["bytes"],"type":v["type"]} for k,v in fields(samp,0).items()},"sample_bytes":extent(samp)}},
 "enums":{},
 "clock_signature_order":["REF ctrl","REF div","REF selected","SYS ctrl","SYS div","SYS selected","USB ctrl","USB div","USB selected (hardwired)","PLL_SYS cs","PLL_SYS pwr","PLL_SYS fbdiv_int","PLL_SYS prim","PLL_USB cs","PLL_USB pwr","PLL_USB fbdiv_int","PLL_USB prim","XOSC ctrl","XOSC status","SYSINFO chipid"],
 "fc0_arrays_order":["source","terminal status","raw result"],
 "limits":"Timestamps in microseconds. State only if reached; read accumulation would not be atomic. Failure may leave partially changed controller/class state."
}
for name in ("wd_stage","wd_fault"):
    vals={}
    for d in dies.values():
        if nm(d)==name and d["tag"]=="DW_TAG_enumeration_type":
            ed={nm(c):number(c,"const_value") for c in d["children"]}
            if vals: assert vals==ed
            vals=ed
    assert vals
    layout["enums"][name]=vals
(e/"withdrawal-layout.json").write_text(json.dumps(layout,indent=2)+"\n")
print("ELF DWARF",h(av),an,"withdrawal",h(rv),rn,"end",h(rv+rn),"owner",h(ov))
