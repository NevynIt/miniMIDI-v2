import hashlib, json, pathlib, re, subprocess, sys
j=pathlib.Path(sys.argv[1])
elf=j/'native/pcm1d_probe.elf'
sha=hashlib.sha256(elf.read_bytes()).hexdigest()
assert sha=="b7aa538c24ba710db7b692c814048a6a1d6bbf2a1692a15ae26750d893e81aa4"
nm_text=subprocess.check_output(['arm-none-eabi-nm','-S',str(elf)],text=True)
syms={line.split()[-1]:tuple(int(x,16) for x in line.split()[:2])
      for line in nm_text.splitlines() if len(line.split())==4}
# Reuse T081's parser on fresh DWARF from the pinned ELF; no writes to the inputs.
dwarf=subprocess.check_output(['arm-none-eabi-readelf','--debug-dump=info',str(elf)],text=True)
t=(j/'evidence/read-elf.py').read_text()
a=t.index("dies={}; stack={}; current=None")
b=t.index("def var(name):",a)
h=lambda n:f'0x{n:08x}'
exec(t[a:b])

def obj(name):
    vv,n=syms[name]
    [d]=[d for d in dies.values() if d['tag']=='DW_TAG_variable' and nm(d)==name
         and f'DW_OP_addr: {vv:08x}' in d['attr'].get('location','')]
    g=base(target(d))
    assert extent(g)==n
    return vv,n,g,d

def en(name):
    v=[{nm(c):number(c,'const_value') for c in d['children']}
       for d in dies.values() if d['tag']=='DW_TAG_enumeration_type' and nm(d)==name]
    assert v and all(x==v[0] for x in v)
    return v[0]

a,n,st,d=obj('device')
by_name={nm(c):c for c in st['children']}
fs=fields(st,a)
w=fs['words']
assert w['offset']==0 and w['element_count']==64 and w['bytes']==256 and w['element_type']=='uint32_t'
es=en('p1_word')
assert es['P1_W_MAGIC']==0 and es['P1_W_RESERVED_1']==63
for k in ('live','irq','dispatch'):
    node=by_name[k]
    inner=fields(target(node),a+fs[k]['offset'])
    fs[k]['fields']=inner
uv,un,ut,ud=obj('_usbd_dev')
cv,cn,ct,cd=obj('_audiod_fct')
altv,altn,altt,altd=obj('alt_setting_1')
assert (a,n,uv,cv,altv,altn)==(0x20001478,1152,0x20001bb4,0x20001b20,0x20001d10,1)
af=fields(target(ct),cv)
boot,bs,bt,bd=obj('p1d2_boot_cookie')
bss0,bsslim=0x200012f8,0x20002470
assert bs==8 and boot%8==0 and bss0<=boot<boot+8<=bsslim and (boot>=a+n or boot+8<=a)
assert dies[int(bd["attr"]["type"].strip("<>"),16)]["tag"] == "DW_TAG_volatile_type"
udcfg=next(c for c in ut['children'] if nm(c)=='cfg_num')
udcfg_off=number(udcfg,'data_member_location')
udcfg_fmt=dict(offset=udcfg_off,address=h(uv+udcfg_off),bytes=extent(target(udcfg)))
data={
    'elf_sha256':sha,
    'scope':'Offline DWARF / ELF only, not a read grant or frozen firmware ABI',
    'boot_cookie':{'address':h(boot),'bytes':bs,'alignment':8,'dwarf_die':hex(bd['offset']),
                   'type':'volatile uint64_t','endianness':'little','initialization':'BSS zero then low/high stores once before owner/USB'},
    'bss':{'start':h(bss0),'end_exclusive':h(bsslim)},
    'device':{'address':h(a), 'size':n, 'dwarf_die':hex(d['offset']), 'fields':fs},
    'p1_words':{name:{'word_index':i,'address':h(a+i*4),'bytes':4} for name,i in es.items()},
    'p1_fault_bits':en('p1_fault'),
    'class_current':{'alt_setting_1[0]':{'address':h(altv),'bytes':altn,'dwarf_die':hex(altd['offset'])},
                     '_audiod_fct[0]':{'address':h(cv),'bytes':cn,'dwarf_die':hex(cd['offset']),
                     'selected_fields':{k:af[k] for k in ('ep_in','ep_in_sz','ep_in_as_intf_num','mounted')}},
                     '_usbd_dev.cfg_num':udcfg_fmt},
    'owner_slot':{'address':h(syms['owner'][0]),'bytes':syms['owner'][1],'note':'pointer value only, do not follow'},
    'pdw1_layout_ref':'builder/T088-f908893a/withdrawal-layout.json'
}
def window(start,n,role):
    assert start%4==0 and n%4==0 and bss0<=start<start+n<=bsslim
    return {'start':h(start),'bytes':n,'end_exclusive':h(start+n),'contents':role}
wd=json.loads((j/'evidence/withdrawal-layout.json').read_text())['withdrawal']
data['offline_window_candidates']=[
    window(boot,8,'sole 64-bit cookie; low then high u32; equal nonzero stable repeat only'),
    window(int(wd['address'],16),wd['size'],'full PDW1 including retained bank bytes; use field-level minima if accepted by PM, and only if needed'),
    window(a+4*es['P1_W_RESET'],48,'reset/mount/producer alt/epoch/fault/stop/order/stop epoch/arm/hw/sw/cancel'),
    window(a+4*es['P1_W_START_ORD'],60,'start, first p0 arm/ticket/epoch/data/IRQ/SW, stop owner/refs, preload and config'),
    window(int(fs['setup_seq']['address'],16),32,'setup/stop setup/next ticket and current live owner'),
    window(int(fs['ready']['address'],16)&~3,8,'ready, pending alt, requested alt and nearby flags'),
    window(altv&~3,4,'actual AS alt_setting_1[0], byte 0; adjacent bytes not interpreted'),
    window(int(af['ep_in']['address'],16)&~3,8,'actual Audio IN address, MPS, AS interface and mounted flag'),
    window((uv+udcfg_off)&~3,4,'actual USBD cfg_num, byte 1'),
    window(syms['owner'][0],4,'owner slot if required; compare value only, never follow'),
]
for i,r in enumerate(data['offline_window_candidates']):
    for t in data['offline_window_candidates'][:i]:
        assert int(r['end_exclusive'],16)<=int(t['start'],16) or int(t['end_exclusive'],16)<=int(r['start'],16)
print(json.dumps(data,indent=2))
