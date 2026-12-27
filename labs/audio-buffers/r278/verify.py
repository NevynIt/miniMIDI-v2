import json,subprocess
from pathlib import Path
ref=list(map(int,subprocess.check_output(['build/replay']).split()))
assert len(ref)==1024
for lead in (1,2):
    run=json.loads(Path(f'lead{lead}.json').read_text())
    for board,mhz in [('A',144),('C',125)]:
        row=run[board]
        d=row['diag']
        assert d[:5]==[4660,32768,0,0,0] and d[10]==lead
        assert d[8]==(1<<24 if board=='A' else 0) and d[11]==int(board=='A')
        assert abs(d[5]-682667)<25 and row['stack']<384
        assert len(row['cycles'])==128 and 0<min(row['cycles'])<=max(row['cycles'])<=d[7]
        assert d[6]*48000<mhz*1000000 and d[7]<=32*d[6]
        print(lead,board,'elapsed us',d[5],'frame peak',d[6],'block max',d[7],'mean',d[9]/1024)
    raw=run['A']['pcm']
    assert raw==ref[512*(lead-1):512*lead]
    assert raw!=[raw[i^1] for i in range(512)]
    assert next(i for i in range(256) if raw[2*i+1])==32*lead
    print('PASS R219 prefix and physical diagnostics')
