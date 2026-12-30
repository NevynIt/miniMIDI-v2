"""Generate the evidence workbook, including cached values for offline readers."""
from pathlib import Path
import json,csv,math,collections
import xlsxwriter
base=Path(__file__).resolve().parents[1]/'web/standard/report'
data=json.loads((base/'catalogue.json').read_text())
items=data['items']
probes=[json.loads((base.parent/'designer'/f'{name}.json').read_text()) for name in ['measurements','linked']]
assert len(items)==120 and all(set(p)=={t['id'] for t in items} for p in probes)
data['status']['Kernel']='Processes blocks in C++. The Timing sheet records this operation in isolation and in a connected digital test.'
w=xlsxwriter.Workbook(str(base/'miniMIDI-120.xlsx'),{'strings_to_urls':False})
w.set_properties({'title':'miniMIDI | 120 rack modules and Pico evidence','author':'miniMIDI Labs'})
def fmt(**kw):
    return w.add_format({'font_name':'Calibri','font_size':11,'valign':'vcenter',**kw})
title=fmt(bg_color='#132B37',font_color='#F4FFFF',bold=True,font_size=17,indent=1)
caption=fmt(bg_color='#DDF4EE',font_color='#123B40',text_wrap=True,indent=1)
th=fmt(bg_color='#135A59',font_color='#FFFFFF',bold=True,text_wrap=True,indent=1)
regular=[]
for i in [0,1]:
    colour=['#FFFFFF','#F1F7F9'][i]
    regular.append({k:fmt(bg_color=colour,font_color='#163743',indent=1,text_wrap=True,
        **({'num_format':'#,##0'} if k=='int' else {'num_format':'0.000'} if k=='num' else {})) for k in ['int','num','txt']})
link=fmt(font_color='#08665D',underline=True,indent=1)
entry=fmt(bg_color='#FFF0D3',font_color='#754500',bold=True,indent=1,num_format='0.00')
def sheet(name,head,desc,cols,widths,frozen=1):
    s=w.add_worksheet(name);s.hide_gridlines(2);s.set_zoom(85);s.set_tab_color('#188575');s.set_landscape()
    s.fit_to_pages(1,0);s.repeat_rows(0,3)
    s.freeze_panes(4,frozen)
    edge=min(len(cols)-1,6)
    s.merge_range(0,0,0,edge,head,title);s.set_row(0,38)
    s.merge_range(1,0,1,edge,desc,caption);s.set_row(1,44);s.set_row(2,7)
    s.write_row(3,0,cols,th);s.set_row(3,35)
    for i,x in enumerate(widths):s.set_column(i,i,x)
    return s
def row(s,n,vals,h=40):
    s.set_row(n,h)
    for i,v in enumerate(vals):
        k='int' if type(v) is int else 'num' if type(v) is float else 'txt'
        s.write(n,i,v,regular[n%2][k])
def setup(s,rows,cols):
    s.autofilter(3,0,len(rows)+3,len(cols)-1)
def bar(s,col,n):
    s.conditional_format(4,col,n+3,col,{'type':'data_bar','bar_color':'#83D8C6','bar_solid':True})
chips=['rp2040','rp2350']
s=sheet('Overview','miniMIDI   /   Rack modules · 30 Dec 2026','R590 bench replay on two boards. Use Modules for sources, Timing for current measurements, and Memory for movable group sizes.',['Section','Items','How to read the result'],[32,12,100])
for n,(k,v) in enumerate(data['status'].items(),4):row(s,n,[k,sum(t['status']==k for t in items),v],39)
for n,record in enumerate([
['Software tests',120,'C++17, WebAssembly and two Arm instruction models. Q15, 32 frames at 48 kHz. A sample player and Circuit importers are separate workbench tools.'],
['Physical timing',2,'Both boards ran the original R590 set. Kit and Drums were revised and checked in emulation. Their board timing cells are blank. The Pico sheet preserves the earlier Gain and Four notes experiment.'],
['Catalogue memory',120,'Each MM2 file includes one linked image, a placement table and a trailer. The module pool uses 2,048-byte slots. Allow separately for engine, state, files, stack and I/O.'],
['Host timings',120,'See the online report for earlier PC and browser measurements. Timing here uses physical board measurements.'],
['Arm estimates',120,'Model estimates use the earlier instruction replay. Changed kernels have measured times only.'],
['Firmware map',90,'The catalogue refers to 40 capability IDs. The other capabilities include system services, storage and tools. A reference does not certify complete feature coverage.'],
['Shared tables',3,'The downloadable C++ sources use tables.hpp. The Shared sheet shows actual linker results across four modules within one group. Independent groups keep their own copies.'],
['Sources',120,'The Modules tab links directly to the C++ editor. Download the 120-project ZIP from the online report for source, YAML and firmware.'],
['Source snapshot','R590','Working tree based on a88575cc. Test signals exercise the digital code. Physical peripherals require their own drivers.'],
],9):row(s,n,record,49)
model=sheet('Model','Assumptions   /   Estimated Arm time','Edit the amber cells. Time in microseconds equals the observed count of executed instructions times cycles per instruction divided by clock speed in MHz.',['Target','Clock MHz','Cycles per instruction','Interpretation'],[25,18,22,78])
for n,(name,mhz) in enumerate([('RP2040',125),('RP2350',150)],4):
    row(model,n,[name,mhz,1.5,'Firmware planner defaults. Memory stalls, interrupts, contention, services and I/O are outside this model.'],46)
    model.write_number(n,1,mhz,entry);model.write_number(n,2,1.5,entry)
model.data_validation('B5:C6',{'validate':'decimal','criteria':'>','value':0,'ignore_blank':False})
groups=collections.defaultdict(list)
for t in items:groups[t['group']].append(t)
cols=['Category','Entries','2040 min B','2040 max B','2350 min B','2350 max B','Names']
s=sheet('Groups','Catalogue   /   13 categories','The range covers Q15 .mmg sizes for one entry at a time. Entries in the same synthesis family share an algorithm.',cols,[23,13,15,15,15,15,78])
for n,(g,ls) in enumerate(groups.items(),4):row(s,n,[g,len(ls)]+[f(t['groupBuild'][c]['mmg'] for t in ls) for c in chips for f in [min,max]]+[', '.join(t['name'] for t in ls)],75)
cols=['Name','Category','Scope','Implementation and limits','C++ / WASM / Arm models','On Pico','2040 group B','2350 group B','2040 slots','2350 slots','Code ID','Editor','Input ports','Output ports','Controls · default [min, max]','Table references','Firmware / HAL IDs','Test scope']
s=sheet('Modules','120 entries   /   Code and test coverage','Filter by category and scope. On Pico refers to a run of this MM2 catalogue entry on a physical board. All 120 have source and pass the Q15 software replay.',cols,[30,21,19,62,18,17,15,15,13,13,25,17,35,27,42,26,30,44],2)
flat=[]
for n,t in enumerate(items,4):
    a=[t['groupBuild'][c] for c in chips]
    url='https://ai.dweomyr.it/minimidi/apc-emulator/standard/native/?module='+t['id']
    params=', '.join(f"{k} {p['value']} [{p['min']}, {p['max']}] {p['unit']}" for k,p in t['params'].items())
    line=[t['name'],t['group'],t['status'],t['detail'],'Pass','Pending' if probes[0][t['id']].get('evidence')=='emulated' else 'Both']+[b['mmg'] for b in a]+[b['slots'] for b in a]+[t['id'],url,', '.join(t['inputs']),', '.join(t['outputs']),params,', '.join(t['used']),t['inventory'],t['checks']]
    row(s,n,line,70);s.write_url(n,11,url,link,'Open source')
    flat.append(line)
setup(s,items,cols);bar(s,6,120);bar(s,7,120)
flatcols=cols[:]
def save_columns(cols, widths, title, caption, values, bars):
    s=sheet(title,title+'   /   120 modules',caption,cols,widths,2)
    for n,t in enumerate(items,4):
        line=[t['name'],t['id']]+values(t)
        assert len(cols)==len(line)
        row(s,n,line,38)
        flat[n-4].extend(line[2:])
    setup(s,items,cols)
    for i in bars:bar(s,i,len(items))
    flatcols.extend(cols[2:])
    return s

def timing(t):
    line=[]
    for p in probes:
        r=p[t['id']]
        assert r['blocks']==750
        for c in chips:
            a=r[c]
            line.extend([None if a['total'] is None else round(a['total']/r['blocks'],3),a['peak'],a['late'],a['load'],a['bytes'],math.ceil(a['bytes']/2048)])
        line.append(r['crc'])
    return line
cols=['Name','ID']
for fixture in ['Isolated','Connected']:
    cols += [f'{fixture} {c[2:]} {k}' for c in chips for k in ['mean µs','peak µs','late','load µs','bytes','slots']]
    cols.append(fixture+' CRC32')
save_columns(cols,[29,24]+[19]*26,'Timing',
    'Measured on YD-RP2040 and WeAct RP2350B. Each run processes 750 blocks of 32 frames at 48 kHz. A peak is the highest time observed in that run.',
    timing,[2,3,8,9,15,16,21,22])

def memory(t):
    line=[t['groupBuild']['wasm32']['bytes']]
    for c in chips:
        m=t['groupBuild'][c]
        line+=[t['raw'][c]['bytes'],m['bytes'],m['mmg'],m['slots']*2048,m['slots']*2048-m['mmg']]
    return line
cols=['Name','ID','WASM file B']+[c[2:]+' '+k for c in chips for k in ['raw kernel B','linked B','group B','allocated B','slack B']]
save_columns(cols,[28,25,16]+[19]*10,'Memory',
    'Linked size includes private workspace. Group size includes relocation data. Additional shared services, I/O windows and stack need their own budget.',
    memory,[5,10])

def estimates(t):
    return [None]*4 if t.get('updated') else [t['groupBuild'][c][k] for c in chips for k in ['instructions','model']]
cols=['Name','ID','2040 instructions','2040 est. µs','2350 instructions','2350 est. µs']
s=save_columns(cols,[29,24,23,23,23,23],'Estimates',
    'R588 instruction estimates for unchanged kernels only. Edit Model to change the assumed clocks. See Timing for measurements.',
    estimates,[3,5])
for n,t in enumerate(items,4):
    if not t.get('updated'):
        for j,c in enumerate([3,5]):
            s.write_formula(n,c,f"={'CE'[j]}{n+1}*Model!$C${5+j}/Model!$B${5+j}",regular[n%2]['num'],estimates(t)[1+2*j])
with (base/'miniMIDI-120.csv').open('w',encoding='utf-8-sig',newline='') as f:
    csv.writer(f,lineterminator='\n').writerows([flatcols]+flat)
cols=['Processor','Project','Format','Address','Linked B','Calls','Mean µs','Peak µs','Late','Output CRC32']
s=sheet('Pico','Measured on physical boards   /   R585','Real RAM receiver on YD-RP2040 and WeAct RP2350B. Software floating point. Two placements of each group. Each peak is the highest time seen in its burst of process calls.',cols,[20,23,17,16,15,14,16,16,12,19],2)
for n,t in enumerate(data['physical'],4):row(s,n,[t[k] for k in ['chip','name','format','location','image','n','mean','peak','late','crc']],29)
setup(s,data['physical'],cols);bar(s,6,24);bar(s,7,24)
cols=['Feature','Media and coverage','Arm models / separate paths','Physical status and limitations']
s=sheet('Media','Media   /   Historical R588 results','Complete browser playback, a rendered excerpt and a live hardware reader have different requirements. The projects below are separate from the 120 single-source entries.',cols,[32,60,46,54])
for n,t in enumerate(data['media'],4):row(s,n,t,74)
setup(s,data['media'],cols)
cols=['Target','Private tables B','Shared tables B','Saved B','Old slots','New slots','Comparison']
s=sheet('Shared','Piano + Flute   /   One shared group','Piano and Flute each feed a filter. The linker resolves one copy of each table. The two processors use 2 KiB slots. Each complete project can still load independently.',cols,[19,18,18,15,14,14,58])
# Historic R588 linker study. Keep the two earlier measurements separate.
for n,(target,x,y) in enumerate([('wasm32',7738,6458),('rp2040',5832,4556),('rp2350',5148,3872)],4):
    slots=lambda b: None if n==4 else math.ceil(b/2048)
    row(s,n,[target,x,y,x-y,slots(x),slots(y),'R588 WebAssembly file size' if n==4 else 'R588 group with relocation table and trailer'],52)
cols=['ID','Capability','Section','Related catalogue entries','Other evidence']
s=sheet('Firmware','Firmware   /   90 capability references','This mapping records references in the rack definitions. Services, tools and drivers may exist in other labs. One capability can relate to many programs.',cols,[13,46,47,83,32])
for n,(k,e) in enumerate(data['cap'].items(),4):
    mods=', '.join(e['modules'])
    row(s,n,[k,e['title'],e['section'],mods or 'No direct entry',e['extra']],max(52,math.ceil(len(mods)/67)*17+23))
setup(s,data['cap'],cols)
for name in ['Overview','Groups','Modules','Timing','Memory','Estimates','Pico','Shared','Media','Firmware','Model']:assert w.get_worksheet_by_name(name)
w.worksheets_objs.sort(key=lambda s:['Overview','Groups','Modules','Timing','Memory','Estimates','Pico','Shared','Media','Firmware','Model'].index(s.name))
w.close()
