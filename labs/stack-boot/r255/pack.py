import os,json,struct
from pathlib import Path
from encode import encode
root=Path(os.environ['BASE'])/'R234/out'
print('static const plan236 plans[]={')
for name in ['m33-context','m33-direct','m0plus-context']:
 raw=encode(json.loads((root/f'cortex-{name}-20001000.json').read_text()))
 w=struct.unpack('<29I',raw[:116])
 print('{'+','.join(map(str,w[:9]))+',{')
 for i in range(9,29,2):print('{%d,%d},'%w[i:i+2])
 print('},{'+','.join(map(str,raw[116:]))+'}},')
print('};')
