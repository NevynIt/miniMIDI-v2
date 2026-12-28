import subprocess as sp,json,pathlib
def git(*a):return sp.check_output(['git',*a])
pins={}
for key,sha in zip('D12 D01 D02 D03R D04R D05 D06 D07 D08 D10 D11 V01 V02 V03 V04'.split(),'432bf4afa75a 1849d20afadf 29dfd601b3bf cdcf44caa919 921ae0ce9ee5 1bc8258189cd bdf2f69e0ccd e24f4cba9bb4 a951ba5977f2 9f8c4f2eeaf9 4bfcdd93af7b dbc008d517f3 dad0ca1c02fd f623ec28e91e 70d54f8ac281'.split()):
 full=git('rev-parse',sha).decode().strip()
 stage=key+'-final' if key.startswith('D') else key
 pins[stage]=full
 path='labs/contract-design/'+('contracts/'+key+'/final' if key.startswith('D') else 'experiments/'+key)
 def read(name):return git('show',full+':'+path+'/'+name)
 h=json.loads(read('handoff.json'))
 assert h['stage']==stage and h['outcome'] in ('approved','pass')
 for dep,s in h['inputs'].items():
  if dep in pins:assert pins[dep]==s
 target=pathlib.Path('build')/path
 target.mkdir(parents=True,exist_ok=True)
 for name in git('ls-tree','--full-tree','--name-only',full+':'+path).decode().splitlines():
  if name.endswith(('.hpp','.cpp','.md')):(target/name).write_bytes(read(name))
print(json.dumps(dict(stage="V08",inputs=pins,outcome="pass"),indent=2))
import hashlib
pathlib.Path('build/profile.inc').write_text(','.join(map(str,hashlib.sha256(open('slice.cpp','rb').read()).digest())))
