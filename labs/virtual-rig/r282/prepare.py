"""Generate two fixed trusted plans outside the runtime."""
import os,sys,json,base64,hashlib,struct
from pathlib import Path
root=Path(os.environ['FIRMWARE'])
sys.path.insert(0,str(root/'R236'))
from encode import encode
plan=json.loads((root/'R274/build/01.json').read_text())
assert plan['operation']=={'frame':64,'route236':1}
assert plan['decision']['accepted'] and not plan['decision']['strict']
print('static const plan236 plans[]={')
for mode in ['context','direct']:
 path=root/f'R234/out/cortex-m0plus-{mode}-20001000.json'
 raw=encode(json.loads(path.read_text()))
 if mode=='context':
  assert raw==base64.b64decode(plan['image236']['data'])
  assert hashlib.sha256(raw).hexdigest()==plan['image236']['sha256']
 words=struct.unpack('<29I',raw[:116])
 print('{'+','.join(map(str,words[:9]))+',{')
 for i in range(9,29,2):print('{%d,%d},'%words[i:i+2])
 print('},{'+','.join(map(str,raw[116:]))+'}},')
print('};')
print('static const int oracle[]={'+','.join(str(v) for row in plan['rows'] for v in row['pcm'])+'};')
