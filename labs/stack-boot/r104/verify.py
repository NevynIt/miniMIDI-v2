"""Offline assertions and projection for the public page."""
import json
from pathlib import Path

def project():
    raw=json.loads(Path(__file__).with_name('results').joinpath('take.json').read_text())
    assert raw.pop('p3')==['app','loader','app']
    def parse(line):
        kind,*fields=line.split()
        return dict(status=kind,notes=[list(map(int,f.split(','))) for f in fields if ',' in f],
                    **{k:int(v,16 if k=='boot' else 10) for k,v in
                       (f.split('=') for f in fields if '=' in f)})
    d={k:parse(v) for k,v in raw.items()}
    for key,status in zip('sync soft strong duplicate late lost crc scene stop panic timeout badreq retry_soft retry_sync retry_strong'.split(),
                          'BOUND PLAY PLAY PLAY LATE LOST INVALID CANCEL CANCEL CANCEL TIMEOUT INVALID STALE BOUND PLAY'.split(),strict=True):
        assert d[key]['status']==status and len(d[key]['notes'])==d[key]['count']
        if status!='PLAY':
            assert not d[key]['count']
    assert d['duplicate']['dup']==1 and d['soft']['notes']==d['duplicate']['notes']
    assert d['strong']['notes']==d['retry_strong']['notes']
    assert d['soft']['notes']==[[74,74,3,4],[81,56,11,4]]
    assert d['strong']['notes']==[[74,102,1,2],[84,75,6,2],[81,102,9,2],[74,75,14,2]]
    assert not d['alpha']['oe'] and not d['delta']['oe']
    assert d['before']['boot']!=d['fresh']['boot']==d['alpha']['boot']==d['delta']['boot']
    bars=[]
    for i,status in enumerate('BASE PLAY TIMEOUT TIMEOUT STALE PLAY PLAY PLAY'.split(),1):
        row=d[f'row{i}']
        assert row['status']==status and row['local']==4 and row['off']==4+row['count']
        notes=[]
        if status=='PLAY':
            assert row['bar']==i and row['boot']==d['before' if i==2 else 'fresh']['boot']
            notes=d['soft' if i%2==0 else 'strong']['notes']
        assert row['count']==len(notes)
        bars.append(dict(status=status,notes=notes,us=row['us'],peak=row['max']))
    return bars

if __name__=='__main__':
    print(json.dumps(project()))
