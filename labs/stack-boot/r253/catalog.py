"""Extract immutable R234 image references, never relocate on the target."""
from pathlib import Path
import os,json,hashlib,subprocess
root=Path(os.environ.get('BASE','/mnt/data/Firmware'))
for i,pin in [(212,'76a8d8e7eef4b11d75c3bd6ae171d354c7119cee'),(234,'0f82d7eb67d49d072576e352d1dfa8eb40f2cae1')]:
 d=root/f'R{i}'
 assert (d/'REVISION').read_text().strip()==pin
 subprocess.run(['sha256sum','--quiet','-c','SHA256SUMS'],cwd=d,check=True)
images=[]
for path in sorted((d/'out').glob('*-context-*.json')):
 raw=path.read_bytes()
 im=json.loads(raw)
 assert im['format']=='miniMIDI.LINK/1' and im['mode']=='context'
 assert im['source']=='7bcdd2db84f3343bfcd218162df9d0d105132d91420e2827fa5997e402883846'
 assert all(r['symbol'] in im['symbols'] for r in im['relocations'])
 spans=[]
 for op in ('copy','zero'):
  for name,r in im[op].items():
   a,n=r['address'],r['bytes']
   assert n>0 and im['base']<=a<a+n<=im['base']+im['bytes']
   assert all(a+n<=b or b+m<=a for b,m in spans)
   spans.append((a,n))
 images.append(dict(path='R234/out/'+path.name,sha256=hashlib.sha256(raw).hexdigest(),
   **{k:im[k] for k in ('cpu','source','base','bytes','symbols','bind','lifecycle','pb','stop')}))
assert len(images)==4
print('export const images = '+json.dumps(images,indent=2))
