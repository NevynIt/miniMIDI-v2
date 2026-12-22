"""Sanitize timing counters. Replay the actual activation ticks through the fixed reference."""
from pathlib import Path
import csv, subprocess, sys
b=Path('build-r133')
out=Path('r133/results')
out.mkdir(exist_ok=True)
def fields(line):
    return dict(p.split('=',1) for p in line.split() if '=' in p)
def save(name,rows):
    with (out/name).open('w') as f:
        writer=csv.DictWriter(f,fieldnames=list(rows[0]),lineterminator='\n')
        writer.writeheader()
        writer.writerows(rows)
def read(name):
    with (out/name).open() as f:
        return list(csv.DictReader(f))
def export(names):
    shows=[]; traces=[]; hubs=[]
    for name in names:
        lines=(b/(name+'.log')).read_text().splitlines()
        assert lines[0].startswith('TOUR ')
        shows.append(dict(take=name,**fields(lines[0])))
        for line in lines[1:]:
            assert line.startswith('MARK ')
            traces.append(dict(take=name,**fields(line)))
        path=b/(name+'.hub')
        if not path.exists():continue
        row=dict(take=name)
        for line in path.read_text().splitlines():
            prefix=line.split()[0]
            row.update({prefix+'_'+k:v for k,v in fields(line).items() if k not in ('session','mounts','unmount')})
        hubs.append(row)
    save('shows.csv',shows);save('changes.csv',traces)
    if hubs:save('hub.csv',hubs)
if sys.argv[1:]:export(sys.argv[1:])
def verify():
    ideal=[fields(x) for x in (b/'host.txt').read_text().splitlines()]
    marks=read('changes.csv')
    for s in read('shows.csv'):
        key=s['take']
        n=s['n'];step=s['step'];fallback=int(s['src']=='0')
        expected=next(q for q in ideal if q['step']==step and q['n']==n and q['resident']==str(fallback))
        rows=[x for x in marks if x['take']==key]
        assert len(rows)==int(s['count'])
        events=[(x['tick'],x['id']) for x in rows if int(x['tick'])]
        assert len(events)==int(s['swaps'])
        data=f'{n} {step} {fallback}\n'+''.join(f'{k} {i}\n' for k,i in events)
        actual=fields(subprocess.check_output([b/'reference','replay'],text=True,input=data))
        for k in ('hash','peak','voices','first','notes','late','back'):
            assert actual[k]==s[k], (key,k,actual[k],s[k])
        assert all(int(s[k])==0 for k in ('wrong','drops','gap','clip','over','misses','panic','tail','err'))
        assert int(s['owners'])==int(n)+2
        if not fallback:
            assert s['fail']==s['cancel']=='1' and s['new']=='8'
        if step=='100' and not fallback:
            assert len(events)==131 and s['reload']=='1' and s['eject']=='67'
            assert s['hits']=='2' and s['links']=='258' and s['busy']=='0'
            assert sum(int(x['read']) for x in rows)==(395 if s['src']=='2' else 0)
            assert [int(r['id']) for r in rows if int(r['tick'])]==[0,127,0,127,*range(1,127),0]
            assert s['late']=='0' or key.startswith('wide')
        assert (s['hash']==expected['hash'])==(s['late']=='0')
        print(key,s['hash'],'stale timbre',s['late'],'refusals',s['busy'],'max us',s['max'])
    for row in read('hub.csv'):
        assert all(not int(row[k]) for k in ('ISO_alt','ISO_mode','ISO_misses','ISO_l','ISO_r','ISO_bad','ISO_dma','ISO_under','A_drops','B_wrong','KEY_held','KEY_pad','KEY_pedal','READ_bad','READ_errors','READ_lost'))
        assert row['ISO_tx']==row['ISO_rx']==row['ISO_frames']
        assert row['ISO_music']=='16000'
        assert row['A_ack']==row['B_ack']==row['A_rx']==row['B_tx']=='192'
        assert row['A_hash']==row['B_txhash']
        assert row['A_lamps']==row['B_hash']
        assert row['READ_bytes']==row['READ_matched']
verify()
