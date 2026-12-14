import hashlib, json, pathlib, re, subprocess, sys
j=pathlib.Path(sys.argv[1])
elf=j/'native/pcm1d_probe.elf'
sha=hashlib.sha256(elf.read_bytes()).hexdigest()
assert sha=="fae194465691ff41d63dd81d059d18547302bf7577c806361e91d17f96c08c68"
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
assert (a,n,uv,cv,altv,altn)==(0x20001478,1152,0x20001bac,0x20001b18,0x20001d08,1)
af=fields(target(ct),cv)
udcfg=next(c for c in ut['children'] if nm(c)=='cfg_num')
udcfg_off=number(udcfg,'data_member_location')
udcfg_fmt=dict(offset=udcfg_off,address=h(uv+udcfg_off),bytes=extent(target(udcfg)))
data={
    'elf_sha256':sha,
    'scope':'Offline DWARF / ELF only, not a read grant or frozen firmware ABI',
    'device':{'address':h(a), 'size':n, 'dwarf_die':hex(d['offset']), 'fields':fs},
    'p1_words':{name:{'word_index':i,'address':h(a+i*4),'bytes':4} for name,i in es.items()},
    'p1_fault_bits':en('p1_fault'),
    'class_current':{'alt_setting_1[0]':{'address':h(altv),'bytes':altn,'dwarf_die':hex(altd['offset'])},
                     '_audiod_fct[0]':{'address':h(cv),'bytes':cn,'dwarf_die':hex(cd['offset']),
                     'selected_fields':{k:af[k] for k in ('ep_in','ep_in_sz','ep_in_as_intf_num','mounted')}},
                     '_usbd_dev.cfg_num':udcfg_fmt},
    'owner_slot':{'address':h(syms['owner'][0]),'bytes':syms['owner'][1],'note':'pointer value only, do not follow'},
    'pdw1_layout_ref':'builder/T081-3a3cd465/withdrawal-layout.json'
}
print(json.dumps(data,indent=2))
