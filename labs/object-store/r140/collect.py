"""Whitelist the numeric R139 fields from local R140 sessions. No serial access."""
from pathlib import Path
import sys
from report import results,write,scores
columns=(results/'sd-scores.csv').read_text().splitlines()[0].split(',')[:-2]
vectors=(results/'vectors.txt').read_text().splitlines()[1:]
rows=[]
hub=[]
for file in sys.argv[1:]:
    lines=Path(file).read_text().splitlines()
    assert any(line.startswith('READY protected=1 writes=0') for line in lines)
    assert any(line.startswith('END pass=1 lost=0 abort=0 audio_oe=0 sd_oe=0') for line in lines)
    for line in lines:
        if line.startswith('B up=1 ') and ' tx=192 ' in line:
            d=dict(item.split('=') for item in line.split()[1:])
            score=rows[-1]
            assert score['mixed']==1 and d['ack']=='192'
            assert not any(int(d[k]) for k in ('wrong','partial','bad','badmark','running','audio_oe'))
            hub.append(dict(take=len(hub)+1,patch=score['patch'],mode=score['mode'],n=score['n'],
                            events=int(d['tx']),ack=int(d['ack']),wrong=int(d['wrong']),
                            lamps=int(d['lamps']),panels=int(d['pictures']),partial=int(d['partial']),
                            bad=int(d['bad']),max_us=int(d['max'])))
        if not line.startswith('PLAY '):
            continue
        d=dict(item.split('=') for item in line.split()[1:])
        assert d['ok']=='1'
        p,m,n=(int(d[k]) for k in ('patch','mode','n'))
        v=vectors[p*25+(m*8+n-1 if m<3 else 24)].split()
        clean=(d['crc']==v[-1] and d['attacks']==v[3] and d['peak']==v[4] and
               int(d['level'])>0 and 4000000<=int(d['us'])<=4001500 and
               all(int(d[k])==0 for k in 'held active steals drop clip starve missing late zero'.split()))
        row={k:int(d[k]) if k!='crc' else '%08x'%int(d[k],16) for k in columns+['mixed','irq','high']}
        rows.append(dict(**row,expected=v[-1],clean=int(clean)))
assert sum(t['mixed'] for t in rows)==len(hub)
if hub:
    write('hub.csv',hub)
write('usb-scores.csv',rows)
scores()
print(len(rows),'complete trials recorded')
