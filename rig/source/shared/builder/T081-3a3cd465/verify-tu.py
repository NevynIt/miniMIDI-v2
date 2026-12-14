import hashlib, json, pathlib, re, shlex, sys
j=pathlib.Path(sys.argv[1])
m=j/'src/firmware/modules/usb_device/pcm1d'
expected={
    m/'tusb_config.h':'7e4c100532c3811be9c713cbcae0da4fb78e9fe3b297b1e92eb5fb5ff6632dbc',
    j/'overlay/src/device/dcd.h':'d6b833bba32df3655d113b3ba50be1f4fce7793f60dd08e7d441806a1aacaf5d',
    m/'pcm1d_native_hooks.h':'aa78bfff49d8d93b55121190d129d7595f27a68e8e05df5fd984a23bd7eb41a7'
}
def sha(p):
    return hashlib.sha256(pathlib.Path(p).read_bytes()).hexdigest()
for p,h in expected.items():
    assert sha(p)==h
    print('Header',p.relative_to(j),h)
names=('CFG_TUSB_CONFIG_FILE','CFG_TUSB_OS','OPT_OS_PICO','CFG_TUSB_MCU','CFG_TUSB_RHPORT0_MODE','TUD_RHPORT_MODE','TUH_RHPORT_MODE','OPT_MODE_NONE','CFG_TUD_ENDPOINT0_SIZE','CFG_TUD_AUDIO','CFG_TUD_AUDIO_ENABLE_EP_IN','CFG_TUD_AUDIO_ENABLE_EP_OUT','CFG_TUD_AUDIO_ENABLE_ENCODING','CFG_TUD_AUDIO_ENABLE_FEEDBACK_EP','CFG_TUD_AUDIO_EP_IN_FLOW_CONTROL','CFG_TUD_AUDIO_FUNC_1_DESC_LEN','CFG_TUD_AUDIO_FUNC_1_N_AS_INT','CFG_TUD_AUDIO_FUNC_1_CTRL_BUF_SZ','CFG_TUD_AUDIO_FUNC_1_EP_IN_SZ_MAX','CFG_TUD_AUDIO_FUNC_1_EP_IN_SW_BUF_SZ','CFG_TUD_HID','CFG_TUD_CDC','CFG_TUD_MIDI','CFG_TUD_VENDOR','TUP_DCD_EDPT_ISO_ALLOC')
want=[f'"{m}/tusb_config.h"','OPT_OS_PICO','5','OPT_MCU_RP2040','(OPT_MODE_DEVICE | OPT_MODE_FULL_SPEED)','(CFG_TUSB_RHPORT0_MODE)','OPT_MODE_NONE','0x0000','64','1','1','0','0','0','0','118','1','64','96','192','0','0','0','0','']
subset=dict(zip(names,want))
db=json.loads((j/'native/compile_commands.json').read_text())
for rec in sorted((j/'evidence/tu').glob('*.json')):
    stem=rec.name.removesuffix('.json')
    r=json.loads(rec.read_text()); p=pathlib.Path(r['source']); assert sha(p)==r['sha256']
    matches=[d for d in db if pathlib.Path(d['file']).resolve()==p]
    assert matches==[r['compile']]
    args=shlex.split(matches[0]['command'])
    o=pathlib.Path(matches[0]['directory'])/args[args.index('-o')+1]
    trace=(rec.parent/(stem+'.i.stderr')).read_text()
    actual=set(map(pathlib.Path,re.findall(r'^\.+ (/[^\n]+)$',trace,re.M)))
    expect=set(expected)
    if p.name=='usbd_control.c': expect.remove(m/'pcm1d_native_hooks.h')
    if p.name=='native_clock.c': expect.clear()
    assert {q for q in actual if q.name in {p.name for p in expected}}==expect
    macros={k:v.strip() for k,v in re.findall(r'^#define ([A-Z_0-9]+)(?: ([^\n]*))?$',(rec.parent/(stem+'.macros')).read_text(),re.M)}
    if p.name!='native_clock.c':
        assert {k:macros[k] for k in subset}==subset
    for pn,k in [('dcd_rp2040.c','FORCE_VBUS_DETECT'),('audio_device.c','USE_LINEAR_BUFFER_TX')]:
        if p.name==pn:
            assert macros[k]=='1'
            print('  TU extra:',k,macros[k])
    print(p.relative_to(j),'source',r['sha256'],'object',sha(o),'headers',','.join(sorted(q.name for q in expect)) or 'none')
print('Actual effective USB macros in USB TUs:')
for k,v in subset.items(): print(k,v)
