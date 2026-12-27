import csv,json,re,sys
from pathlib import Path
out=Path(sys.argv[1])
pins=Path('pins')
runs=list(csv.DictReader((pins/'runs.csv').open()))
takes=json.loads((pins/'timings.json').read_text())
bar=[list(map(lambda x:int(x,0),s.split(','))) for s in re.findall(r'\{\d+,\s*\{([^}]+)',(pins/'phrase.hpp').read_text().split('constexpr unsigned beats')[0])]
assert len(bar)==24 and len(takes)==6 and len(runs)==38
v=2166136261
for pkt in bar*8:
    for x in pkt:v=(v^x)*16777619&0xffffffff
with (out/'events.inc').open('w') as f:
    for i,t in enumerate(takes):
        assert t['eventHash']==f'{v:08x}' and len(t['events'])==192
        for e,p in zip(t['events'],bar*8):
            print('{%d,%d,{%s}},'%(i,e[1],','.join(map(str,p))),file=f)
cuts=[]
for cut in (pins/'faults.txt').read_text().split('CASE cut')[1:]:
    cuts.append(next(a-b for a,b in (map(int,x) for x in re.findall(r'arrival=(\d+) depart=(\d+)',cut)) if a>b>0))
assert len(cuts)==3
nodes=re.findall(r'^NODE .*?port=(\d).*?vid=(\w+) pid=(\w+).*?mount=(\d+)',(pins/'discovery.txt').read_text(),re.M)[:4]
assert [int(a) for a,*_ in nodes]==list(range(4))
usb=[x for x in csv.DictReader(open(sys.argv[2]+'/R279/latency.csv')) if x['device']=='usb' and '2048' in x['op']]
assert len(usb)==6
mhz=json.load(open(sys.argv[2]+'/R271/profile.json'))['targets']['cortex-m33']['mhz']
assert mhz==144
reads=[int(x['rd_max']) for x in runs if x['rd_size']=='2048']+[int(x['max_us']) for x in usb]
with (out/'rack.inc').open('w') as f:
    print('static const rack277 fixture={'+','.join('0x'+v+p for _,v,p,_ in nodes)+',2,2,true,true,true,true};',file=f)
    for k,data in [('cuts',cuts),('reads',reads)]:
        print('static const unsigned '+k+'[]={'+','.join(map(str,data))+'};',file=f)
for x in runs:
    assert x['rd_matched']==x['rd_bytes'] and int(x['usb_misses'] or 0)==int(x['core0_missed'])==0
print('R112',[(k,sum(int(x[k] or 0) for x in runs)) for k in ('events','lamps','rd_bytes','usb_tx','usb_rx')])
print('R102 reconnect us',cuts,'R279 stalls >=10ms',sum(int(x['stalls10ms']) for x in usb))
print('R271 nominal cycles per block',mhz*1000000*32//48000)
replay=Path('golden.txt').read_text().splitlines()[:3]
assert all(x.startswith('C replay') for x in replay)
data=dict(replay=replay,runs=runs,cuts=cuts,takes=takes,usb=usb,nodes=nodes)
(out/'trace.html').write_text(Path('page.in').read_text().replace('DATA_JSON',json.dumps(data,separators=(',',':'))))
