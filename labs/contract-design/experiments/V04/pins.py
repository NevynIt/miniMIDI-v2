import json,subprocess,pathlib,sys
def read(path):
    return subprocess.check_output(['git','show',sha+':labs/contract-design/'+folder+'/'+path])
for k,sha in json.load(open('handoff.json'))['inputs'].items():
    name=k.split('-')[0]
    folder='contracts/'+name+'/final' if k.startswith('D') else 'experiments/'+name
    meta=json.loads(read('handoff.json'))
    assert meta['stage']==k and meta['outcome'] in ('approved','pass')
    print(name,meta['inputs'])
    if name.startswith('D'):
        dest=pathlib.Path(sys.argv[1])/folder
        dest.mkdir(exist_ok=True,parents=True)
        (dest/'contract.hpp').write_bytes(read('contract.hpp'))

# Preserve earlier publication and stall counterexamples without importing old queues.
import csv
def trace(n,rev):
    raw=subprocess.check_output(['git','show',rev+':labs/object-store/r'+n+'/golden.csv'])
    return list(csv.DictReader(raw.decode().splitlines()))
a=trace('215','c8a64a4b3b1fbe6b90357ff602d23dd0dd3e546c')
b=trace('238','e39d61109160391fd1ee7387b5753740ed17749b')
c=trace('269','9f81443525b0f4b4fd8912f840d898edd1a1a558')
assert [int(r['ready_bytes']) for r in a[:5]]==[0,0,0,64,0]
assert a[4]['stale_finish']=='2'
assert b[8]['staged']=='512' and b[8]['ready']=='0'
assert any([int(r[k]) for k in ('mode','stall_blocks','deferred','capacity_blocks','misses')]==[0,60,0,96,0] for r in c)
