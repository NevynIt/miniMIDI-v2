from pathlib import Path
import sys,json,hashlib
root=Path(sys.argv[1])/'R252/out'
r=json.loads((root/'report.json').read_text())
assert r['format']=='miniMIDI.audit/1'
assert r["provider"]==hashlib.sha256((root.parent.parent/"R234/SHA256SUMS").read_bytes()).hexdigest()
for name,i in r['images'].items():
 assert hashlib.sha256((root.parent.parent/'R234/out'/(name+'.json')).read_bytes()).hexdigest()==i['image_sha256']
with open('out/cases.inc','w') as f:
 for events,level,gate in r['cases']:
  assert len(events)<=4
  msgs=','.join('{%d,%d,%d}'%tuple(bytes.fromhex(m)) for m in events)
  print('{%d,%d,%d,{%s}},'%(len(events),level,gate,msgs or '{0,0,0}'),file=f)
print(len(r['cases']),'R252 cases')
