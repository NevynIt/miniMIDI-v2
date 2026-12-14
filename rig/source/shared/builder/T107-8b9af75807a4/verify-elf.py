"""Read ELF PT_LOAD bytes, linked symbols and USB descriptor data; no conversion."""
import hashlib,json,re,struct,subprocess,sys
from pathlib import Path
elf,prior=map(Path,sys.argv[1:])
raw=elf.read_bytes()
sha=lambda bs:hashlib.sha256(bs).hexdigest()
assert raw[:7]==b'\x7fELF\x01\x01\x01'
_,etype,mach,ver,entry,po,so,flags,ehsz,phsz,phn,shsz,shn,shix=struct.unpack_from('<16sHHIIIIIHHHHHH',raw)
assert (etype,mach,ver,phsz,shsz)==(2,40,1,32,40)
sects=[struct.unpack_from('<10I',raw,so+i*shsz) for i in range(shn)]
def body(i):
    _,ty,_,_,off,n,*_=sects[i]
    assert ty!=8
    return raw[off:off+n]
strings=body(shix)
def cstr(bs,k): return bs[k:bs.index(0,k)]
secs={cstr(strings,k[0]).decode():i for i,k in enumerate(sects)}
sy=secs['.symtab']; tab=body(sects[sy][6]); syms={}
for n,v,nb,info,_other,idx in struct.iter_unpack('<IIIBBH',body(sy)):
    name=cstr(tab,n).decode()
    if name: syms.setdefault(name,[]).append((v,nb,info,idx))
def sym(name):
    [x]=syms[name]; return x
def obj(name):
    v,n,info,idx=sym(name)
    assert info&15==1 and idx<len(sects)
    offset=v-sects[idx][3]
    assert 0<=offset<=offset+n<=sects[idx][5]
    return v,body(idx)[offset:offset+n]
def size(sec): return sects[secs[sec]][5]
def read(va,n):
    [(i,k)]=[(i,k) for i,k in enumerate(sects) if k[2]&2 and k[3]<=va<va+n<=k[3]+k[5]]
    b=va-k[3]
    return body(i)[b:b+n]
addr=lambda m:f'0x{m:08x}'
L=[struct.unpack_from('<8I',raw,po+i*phsz) for i in range(phn)]
begin=0x10000000; lim=begin+0x400000; cursor=begin; payload=[]; flash=[]
for p,o,l in sorted((p,o,n) for typ,o,v,p,n,m,f,a in L if typ==1 and n):
    assert p==cursor and o+l<=len(raw)
    d=raw[o:o+l]; payload.append(d)
    flash.append({'physical':addr(p),'bytes':l,'sha256':sha(d)})
    cursor+=l
assert sym('__flash_binary_end')[0]==cursor<=lim
assert (elf.parent/'pico_flash_region.ld').read_text().strip()=='FLASH(rx) : ORIGIN = 0x10000000, LENGTH = (4 * 1024 * 1024)'
bts=body(secs['.boot2']); assert len(bts)==256 and sha(bts)=='7299078ca15ddbe106b0efe5df43e3eede6e4fcbca0264c0792b9267bb5bca15'
msp,vec=struct.unpack_from('<2I',body(secs['.text']))
assert msp==sym('__StackTop')[0]==0x20042000 and vec&1 and begin+256<=vec<cursor
def assert_func(name):
    v,n,inf,idx=sym(name)
    assert n and (inf&15)==2 and idx<len(sects),name
for n in ('main','mm1_start','mm_boot_start_base_usb','mm1_router_define','mm1_session_edit','mm1_session_read',
          'start_usb','gate','mm1_device_init','mm1_backend_init','tusb_rhport_init','tud_rhport_init','dcd_init',
          'mm1_tick','mm1_device_service','mm1_router_retry','tud_task_ext','dcd_edpt_open','midid_open','cdcd_open',
          'tud_midi_n_packet_write','tud_cdc_n_write','pico_get_unique_board_id_string'):
    assert_func(n)
bad=r'^(mm1_fake|.*backend_fake|mm1_contract_golden|tuh_|hcd_|audiod_|hidd_|vendord_|mscd_|dfu|stdio_usb|stdio_uart|multicore_launch_core1)'
assert not [n for n in syms if re.match(bad,n)], [n for n in syms if re.match(bad,n)]
da,dev=obj('device_descriptor'); ca,cfg=obj('configuration')
assert dev==bytes.fromhex('12010002ef020140feca0940010501020301')
assert len(cfg)==167
def ptr(a):
    assert read(a,4)
    return struct.unpack('<I',read(a,4))[0]
# This ELF's callback disassembly (receipt) maps index 2 to the load at ef1c,
# uses these literal words for product, Diagnostics, Music, config and device.
assert ptr(0x10000ea0)==da and ptr(0x10000eb0)==ca
def ls(a):
    p=ptr(a); return read(p,64).split(b'\0',1)[0].decode()
prod,diag,music=map(ls,(0x10000f58,0x10000f5c,0x10000f60))
assert (prod,diag,music)==('MiniMIDI V2 Boot1 YD b1v1','Diagnostics','Music')
ref=bytearray()
for line in prior.read_text().splitlines():
    got=re.fullmatch(r'\s*(\d+) ((?:[0-9a-f]{2} ?)+)',line)
    if got:
        assert len(ref)==int(got[1]); ref.extend(bytes.fromhex(got[2]))
assert cfg==ref
off=0; ifaces=[]; eps=[]; jacks={}
while off<len(cfg):
    ln,kind=cfg[off:off+2]
    assert 2<=ln<=len(cfg)-off
    b=cfg[off:off+ln]
    if kind==4:
        ifaces.append(list(b[2:8]))
    if kind==5:
        ep=b[2]
        eps.append((ep,b[3],struct.unpack_from('<H',b,4)[0],b[6]))
    if kind==0x25:
        assert b[1:4]==bytes([0x25,1,1]); jacks[addr(ep)]=b[4]
    off+=ln
assert ifaces==[[0,0,1,2,2,0],[1,0,2,10,0,0],[2,0,0,1,1,0],[3,0,2,1,3,0]]
assert eps==[(0x81,3,8,16),(2,2,64,0),(0x82,2,64,0),(3,2,64,0),(0x83,2,64,0)]
assert jacks=={'0x00000003':1,'0x00000083':3}
# SDK usb_dpram.h's checked +0x180 epx_data start; DCD's 64 B rounding and 2x bulk reserve.
pbuf=sum(((n+63)//64)*64*(2 if a==2 else 1) for e,a,n,it in eps)
assert pbuf==576<4096-0x180
_,qd=obj('_usbd_qdef'); qv,qs,qi=struct.unpack_from('<IHH',qd)
assert qv==sym('_usbd_qdef_buf')[0] and qs*qi==sym('_usbd_qdef_buf')[1]==192 and (qs,qi)==(16,12)
appv,appn,*_=sym('app.0')
print(json.dumps({
    'elf_sha256':sha(raw),'level':'Offline ARM link only; not run; no application conversion',
    'flash':{'model_bytes':lim-begin,'start':addr(begin),'end_exclusive':addr(cursor),'bytes':cursor-begin,
             'file_backed_load_segments':flash,'file_backed_sha256':sha(b''.join(payload)),
             'boot2':'boot2_generic_03h SPI clkdiv 4','boot2_sha256':sha(bts),'entry':addr(entry),'msp':addr(msp),'reset_vector':addr(vec)},
    'linked_usb':{'device_address':addr(da),'config_address':addr(ca),'vid_pid_bcdDevice':'cafe:4009/0501',
                  'product_index':dev[15],'product':prod,'board_iSerial_index':dev[16],'config_matches_T012':True,
                  'device_config_bytes':len(dev+cfg),'device_config_sha256':sha(dev+cfg),'config_sha256':sha(cfg),
                  'device_hex':dev.hex(),'config_hex':cfg.hex(),'cdc_name':diag,'midi_name':music,
                  'interfaces':ifaces,'endpoints':[{'ep':f'0x{e:02x}','attributes':f'0x{a:02x}','mps':n,'interval':it} for e,a,n,it in eps],
                  'midi_embedded_jacks_per_ep':1},
    'static_budget':{'app_instance_addr':addr(appv),'app_instance_bytes':appn,'vectors':size('.ram_vector_table'),
                     'init_sram':size('.data'),'bss':size('.bss'),
                     'main_static_sram':sum(size(k) for k in ('.ram_vector_table','.data','.bss')),
                     'sdk_heap_reserve':size('.heap'),'core0_stack_reserve':size('.stack_dummy'),
                     'usbd_queue_slots':qs,'usbd_item_bytes':qi,'usbd_backing_bytes':qs*qi,
                     'usb_dpram_total':4096,'usb_dpram_epx_data_offset':0x180,'usb_dpram_noncontrol_avail':3712,
                     'usb_dpram_noncontrol_reserved':pbuf,'usb_dpram_ep0':'fixed separate area; no measured watermark'}
},indent=2))
