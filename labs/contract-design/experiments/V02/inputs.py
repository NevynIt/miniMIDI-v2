import csv,json,subprocess,re,io
from pathlib import Path
out=Path('out')
def git(c,path):
 return subprocess.check_output(['git','show',c+':'+path])
def read(c,d,f):
 return git(c,'labs/contract-design/contracts/'+d+'/'+f)
pins=json.loads(Path('handoff.json').read_text())['inputs']
dirs={'planner':'reviews/planner-','runtime':'reviews/runtime-','consumer':'consumers/'}
def follow(task,c):
 if task in seen:
  assert seen[task]==c
  return
 seen[task]=c
 d,k=task.split('-',1)
 key=k.split('-')[0]
 folder=dirs[key]+k[-1] if key in dirs else {'draft':'v1','refine':'v2'}.get(k,k)
 h=json.loads(read(c,d+'/'+folder,'handoff.json'))
 assert h['stage']==task
 if k=='final':assert h['outcome']=='approved'
 for t,p in h['inputs'].items():follow(t,p)
seen={}
for t,c in pins.items():follow(t,c)
print('provenance',len(seen))
for d in ('D01','D02','D03R','D04R','D10','D12'):
 p=out/d/'final'
 p.mkdir(parents=True,exist_ok=True)
 for f in ['contract.hpp']+(['support.hpp','examples.cpp','coverage.csv'] if d=='D03R' else []):
  (p/f).write_bytes(read(seen[d+'-final'],d+'/final',f))
print(seen['D03-audit'])
audit=seen['D03-audit']
assert read(audit,'D03/audit','coverage.csv')==(out/'D03R/final/coverage.csv').read_bytes()
for d in ['D03','D04']:
 p=out/d/'final';p.mkdir(parents=True,exist_ok=True)
 (p/'contract.hpp').write_bytes(read(seen[d+'-final'],d+'/final','contract.hpp'))
probe=read(audit,'D03/audit','probe.cpp').decode()
(out/'original.cpp').write_text(probe.replace('../final/', 'D03/final/'))
# Port the original diagnostic, leaving the published header and probe alone.
s=probe.replace('../final/','D03R/final/').replace(',false};',',Entries::pb};')
s=s.replace(',true};',',Entries::rr};',1).replace(',true};',',Entries::both};')
s=s.replace('extension,Extension)','extension,Extension,pb)').replace('service_only,Job<Background>)','service_only,Job<Background>,rr)')
s=s.replace('.hasRR','.entries').replace('static_assert(equalWork(Background','static_assert(!equalWork(Background')
s=s.replace('static_assert(equalWork(Gain<>::work,History::work));','')
s=s.replace('Fixed16::scale(p.in->sample[i],16384)','Sample(p.in->sample[i]/2)')
s=s.replace(' synth %zu/%zu','').replace('sizeof service,\n        sizeof(Job<Synth<1>>),sizeof(Job<Synth<3>>)','sizeof service')
(out/'revised.cpp').write_text(s)
inventory=git('5b073889c71df9e470f48587f86c26f248c94918','firmware/inventory/07-binary-module-plan.md').decode()
units={};reverse={}
for line in inventory.splitlines():
 fields=[x.strip() for x in line.split('|')]
 if line.startswith('| <a'):
  u=re.search(r'\*\*(\w+) ·',line)[1]
  assert u not in units
  units[u]=re.findall(r'M\d\d',fields[2])
 if re.match(r'^\| M\d\d ',line):
  assert fields[1] not in reverse
  reverse[fields[1]]=fields[3][1:4]
assert len(units)==57 and len(reverse)==90
assert sum(len(v) for v in units.values())==90
assert {m:u for u,ms in units.items() for m in ms}==reverse
assert set(reverse)=={f'M{i:02}' for i in range(1,91)}
assert sum(u.startswith('P') for u in units)==24 and sum(u.startswith('P') for u in reverse.values())==46
rows=list(csv.DictReader((out/'D03R/final/coverage.csv').open()))
assert len(rows)==57 and {r['unit']:r['capabilities'].split(', ') for r in rows}==units
assert all(all(r.values()) for r in rows)
tests={
'P01':'D03R Soften and Capture full event window',
'P02':'Tick autonomous clock output',
'P03':'D03R Blend two planes',
'P04':'Mixed level to CC',
'P05':'Tick clock and Continuity only',
'P06':'Tick scheduled edge only',
'P07':'Capture history and RR drain',
'P08':'V02 FM Owner and dispatch',
'P09':'V02 shared FM table',
'P10':'V02 shape only, no additive synthesis',
'P11':'D03R Player resident bank only',
'P12':'D03R Player lane cuts and stale release',
'P13':'V02 ownership only, no layer loader',
'P14':'History and D03R Echo',
'P15':'Blend and History separately, no reverb',
'P16':'Mixed gain',
'P17':'Recorder byte packing only',
'P18':'Source and Sink',
'P19':'R266 actual 4 vs 5 refusal, no MSP or Lua runtime',
'P20':'Mixed native refusal and recovery',
'P21':'Recorder external destination only',
'P22':'Mixed port shape only, no voltage adapter',
'P23':'Background RR export and idle, no network',
'P24':'Background RR export only, no service deadline',
'E07':'Continuity fault and restart only',
'I11':'Background mailbox only, no Lua execution',
'E08':'R208 numeric helper via R229'}
with open('coverage.csv','w') as f:
 w=csv.DictWriter(f,fieldnames=[*rows[0],'V02_result','V02_evidence'],lineterminator='\n')
 w.writeheader()
 for r in rows:
  k=r['unit']
  status='composition' if k in ('P23','P24') else r['verdict']
  w.writerow(dict(r,V02_result=status,V02_evidence=tests.get(k,'inspection only, see original scope')))
print('57 units / 90 unique capabilities, 24 processing / 46, reverse index agrees')
