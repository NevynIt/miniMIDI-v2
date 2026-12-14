import hashlib,json,re,shlex,struct,subprocess,sys
from pathlib import Path
root,sdk=map(Path,sys.argv[1:]); yd=root/'yd'; src=root/'src/firmware'; overlay=root/'tinyusb-pcm1'; mod=src/'modules/usb_device/pcm1'; arm='arm-none-eabi-'
elf=yd/'mm_pcm1_capture.elf'; m=secmap=yd/'mm_pcm1_capture.elf.map'; base=0x10000000

def dig(p): return hashlib.sha256(p.read_bytes()).hexdigest()
def same(p, h):
    assert dig(p)==h,p
    print(h,p)
ov=json.loads((src/'contracts/T039-overlay-receipt.json').read_bytes())
sel={}
for path, v in ov['files'].items():
    same(sdk/'lib/tinyusb'/path,v['baseSHA256']); same(overlay/path,v['derivedSHA256']); sel[overlay/path]=v['derivedSHA256']
a=ov['unchangedAudio']; same(sdk/'lib/tinyusb'/a['path'],a['sha256']); same(overlay/a['path'],a['sha256']); sel[overlay/a['path']]=a['sha256']
owner=json.loads((src/'contracts/T037-source-map.json').read_bytes())
def ownerhash(name): return next(e['sha256'] for e in owner['filemap'] if e['scratch'].endswith('/'+name))
sel[mod/'backend_tinyusb.c']=ownerhash('backend_tinyusb.c')
for name in ('pcm1_native_hooks.h','tusb_config.h'): same(mod/name,ownerhash(name))

compiled=json.loads((yd/'compile_commands.json').read_bytes()); verbose=(root/'yd-build.log').read_text()
assert not re.search(r'warning:|error:',verbose,re.I)
macros={
 'CFG_TUSB_MCU':'OPT_MCU_RP2040','CFG_TUSB_OS':'OPT_OS_PICO','OPT_OS_PICO':'5','CFG_TUSB_RHPORT0_MODE':'(OPT_MODE_DEVICE | OPT_MODE_FULL_SPEED)',
 'TUP_DCD_EDPT_ISO_ALLOC':'','CFG_TUD_ENDPOINT0_SIZE':'64','CFG_TUD_AUDIO':'1','CFG_TUD_AUDIO_ENABLE_EP_IN':'1','CFG_TUD_AUDIO_ENABLE_EP_OUT':'0',
 'CFG_TUD_AUDIO_ENABLE_FEEDBACK_EP':'0','CFG_TUD_AUDIO_ENABLE_ENCODING':'0','CFG_TUD_AUDIO_ENABLE_DECODING':'0','CFG_TUD_AUDIO_ENABLE_INTERRUPT_EP':'0',
 'CFG_TUD_AUDIO_EP_IN_FLOW_CONTROL':'0','CFG_TUD_AUDIO_FUNC_1_DESC_LEN':'118','CFG_TUD_AUDIO_FUNC_1_N_AS_INT':'1','CFG_TUD_AUDIO_FUNC_1_CTRL_BUF_SZ':'64',
 'CFG_TUD_AUDIO_FUNC_1_EP_IN_SZ_MAX':'96','CFG_TUD_AUDIO_FUNC_1_EP_IN_SW_BUF_SZ':'192',
 **{k:'0' for k in ('CFG_TUD_CDC','CFG_TUD_MIDI','CFG_TUD_VENDOR','CFG_TUD_MSC','CFG_TUD_HID','CFG_TUD_DFU','CFG_TUD_DFU_RUNTIME','CFG_TUD_VIDEO','CFG_TUD_BTH','CFG_TUD_NCM','CFG_TUD_ECM_RNDIS','CFG_TUD_USBTMC')}}
for source,h in sel.items():
    found=[e for e in compiled if Path(e['file']).name==source.name]
    assert len(found)==1 and Path(found[0]['file']).resolve(strict=True)==source,(source,found)
    a=found[0]; args=shlex.split(a['command']); assert '-mcpu=cortex-m0plus' in args and '-mthumb' in args
    assert len(re.findall(r' -c '+re.escape(str(source))+r'\s*$',verbose,re.M))==1,source
    matches=list((root/'cpp').glob('*-'+source.name+'.json')); assert len(matches)==1,source
    replay=json.loads(matches[0].read_bytes()); assert replay['compile']==a and replay['sha256']==h==dig(source)
    raw=Path(str(matches[0]).removesuffix('.json')+'.macros').read_text()
    defs={k:v.strip() for k,v in re.findall(r'^#define ([A-Z0-9_]+)([^\n]*)',raw,re.M)}
    for k,w in macros.items():
        if source.name in ('dcd_rp2040.c','rp2040_usb.c') and k in ('CFG_TUD_AUDIO_ENABLE_DECODING','CFG_TUD_AUDIO_ENABLE_INTERRUPT_EP') and k not in defs:
            continue  # These defaults are supplied by audio_device.h, not consumed by low-level RP2040 TUs.
        assert defs.get(k)==w,(source,k,w,defs.get(k))
    trace=Path(str(matches[0]).removesuffix('.json')+'.i.stderr').read_text()
    assert str(mod/'tusb_config.h') in trace
    if source.name!='rp2040_usb.c': assert str(overlay/'src/osal/osal_pico.h') in trace
    if source.name!='audio_device.c': assert str(mod/'pcm1_native_hooks.h') in trace,source
    assert str(sdk/'lib/tinyusb') not in trace and not re.search(r'warning:|error:',trace,re.I)
    dst=(yd/args[args.index('-o')+1]).resolve(strict=True); assert dst.is_file()
    (root/(source.name+'.object')).write_text(str(dst)+'\n')
    print(source.name, 'exact verbose compile + object',dig(dst),'Pico OSAL/audio-only/config PASS')
assert not any(Path(e['file']).name in ('backend_fake.c','test.c','stdio_usb.c','stdio_uart.c','slice1_golden.c') for e in compiled)
print('Effective macros:',json.dumps(macros,sort_keys=True))

line_rules=re.compile(r'\b(?:p1_fake\w*|pcm1_fake\w*|cdcd_\w*|midid_\w*|vendord_\w*|hidd_\w*|mscd_\w*|usbh_\w*|tudh_\w*|stdio_(?:usb|uart)\w*|multicore_launch_core1|mm[12]_(?:device|router|session)_\w*)$')
symbols={}; symraw=subprocess.check_output([arm+'nm','-S',str(elf)],text=True)
for ln in symraw.splitlines():
    fields=ln.split(); assert not line_rules.search(ln),ln
    if len(fields)==4: symbols[fields[-1]]=(int(fields[0],16),int(fields[1],16),fields[2])
for hook in ('set_prepare','set_finished','submit','guard_begin','guard_end','publish_ok','bank_published','irq_begin','irq_incomplete','queue','consume_begin','consume_end','bus_reset'):
    assert len(re.findall(r' T p1_native_'+hook+r'$',symraw,re.M))==1,hook
assert not re.search(r'backend_fake.c\.o|stdio_(?:usb|uart)\.c\.o|pcm1_test\.c\.o',m.read_text()),m
# Explicit ELF extraction and comparison, not live descriptors.
rd=root/'linked-rodata.bin'
subprocess.run([arm+'objcopy','--dump-section',f'.rodata={rd}',str(elf),str(root/'descriptor-extraction.elf')],check=True)
sh=subprocess.check_output([arm+'objdump','-h',str(elf)],text=True)
sections=[p for ln in sh.splitlines() if len(p:=ln.split())>=6 and p[1]=='.rodata']; assert len(sections)==1
_,_,size,vma,lma,*_=sections[0]; ro=rd.read_bytes(); assert vma==lma and len(ro)==int(size,16)
binary=(yd/'mm_pcm1_capture.bin').read_bytes(); assert binary==(root/'objcopy.bin').read_bytes()
r=json.loads((src/'contracts/T034-release.json').read_bytes()); oracle=json.loads((src/'contracts/pcm1.json').read_bytes())
raw=[]; manifest={}
for key,n,want,h in (('p1_device_descriptor',18,bytes.fromhex(oracle['deviceHex']),r['deviceDescriptorSHA256']),('p1_config_descriptor',127,b''.join(bytes.fromhex(x) for k,x in oracle['configBlocks']),r['configDescriptorSHA256'])):
    addr,size,typ=symbols[key]; off=addr-int(vma,16); assert size==n and typ=='R' and 0<=off<off+size<=len(ro)
    b=ro[off:off+size]; assert b==binary[addr-base:addr-base+size]==want and hashlib.sha256(b).hexdigest()==h,key
    print(key,f'0x{addr:08x}',n,h,b.hex(' ')); raw.append(b); manifest[key]={'address':f'0x{addr:08x}','bytes':n,'sha256':h}
combo=b''.join(raw); (root/'linked-usb-descriptors.bin').write_bytes(combo)
print('Linked device+config',len(combo),hashlib.sha256(combo).hexdigest())
assert len(combo)==145
for key in ('1','2','4','5'): assert oracle['strings'][key].encode()+b'\x00' in binary
uf2=(yd/'mm_pcm1_capture.uf2').read_bytes(); blocks=(len(binary)+255)//256
assert len(uf2)==blocks*512 and len(binary)<=4*1024*1024
for i in range(blocks):
    b=uf2[i*512:(i+1)*512]
    assert struct.unpack_from('<8I',b)==(0x0A324655,0x9E5D5157,0x2000,base+256*i,256,i,blocks,0xE48BFF56)
    assert struct.unpack_from('<I',b,508)==(0x0AB16F30,)
    assert b[32:288]==binary[i*256:(i+1)*256].ljust(256,b'\0')
print(f'ELF-derived BIN == SDK BIN == UF2 payload; {len(binary)} bytes [0x{base:08x},0x{base+len(binary):08x}); {blocks} blocks, {blocks*256-len(binary)} zero pad bytes to 0x{base+blocks*256:08x}; UF2 container {len(uf2)} bytes')
