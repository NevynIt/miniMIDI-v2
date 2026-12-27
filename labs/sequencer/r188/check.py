"""Run without arguments for synthetic checks, or pass Tracks.zip and optional tools root."""
import csv
import importlib.util
import sys
import time
import zipfile
from pathlib import Path
from tracks import Session, SIZE, digest, settings, field

ZIP = '2b58c7c4e4b1190a2c30ad9205143390ed671bae8fadd1ad0f6907b6d545e898'
ORACLE = '832c90aeb0ec7778c48c5e5931e83645226a56a007018883dd243fcfc027d92a'


def synthetic():
    b = bytearray(SIZE)
    b[:12] = b'USER'+SIZE.to_bytes(4,'little')+bytes([1,0,0,0])
    b[16:48] = b'R188 paper moon'.ljust(32)
    b[52:55] = bytes([120,50,3])
    for t in range(8):
        for p in range(8):
            v = settings(t,p)
            b[v:v+4] = bytes([15,0,3,0])
            b[v+25] = 217
    b[740:748] = bytes([1,7,0,0,60,6,0,99])
    b[-1] = 172
    return bytes(b)


def reject(call):
    try:
        call()
    except ValueError:
        return
    raise AssertionError('unsafe acceptance')


def tests():
    b = synthetic()
    for x in (b'',b[:-1],b+b'!',b'OTHER'+b[5:],b[:4]+bytes(4)+b[8:]):
        reject(lambda: Session(x))
    for pos in (8,52,0x664,740,0xcdf4-1):
        x = b[:pos]+b'\xff'+b[pos+1:]
        s = Session(x)
        assert s.issues and s.edit()==x
        reject(lambda: s.edit(tempo=128))
    s = Session(b)
    for k,v in [('tempo',True),('tempo',241),('0.0.start',16),('0.0.0.6.pitch',3),
                ('8.0.rate',3),('2.0.32.hits',1),('0.0.0.0.gate',97),('0.0.0.0.delay',6),
                ('2.0.1.sample',200),('0.0.0.hits',2),('0.-1.end',0),('unknown',1)]:
        reject(lambda: s.edit(**{k:v}))
    x = s.edit(**{'0.0.0.0.gate':134,'7.7.31.5.pitch':70,'2.0.0.hits':9})
    assert x[745]==134 and x[0x263d4-4]==70 and x[0xcdf4-32]==9
    assert x[-1]==172 and x[0x664+25]==217 and s.original==b
    assert Session(x).edit(**{'0.0.0.0.gate':6,'7.7.31.5.pitch':0,'2.0.0.hits':0})==b
    print('Synthetic, rejection and undo checks passed',digest(b))


def compare(s, oracle):
    obj = oracle.parse_ncs_from_bytes(s.original)
    assert oracle.serialize_ncs(obj)==s.original
    for i,pat in enumerate(obj.synth_patterns+obj.drum_patterns+obj.midi_patterns):
        p = s.pattern(*divmod(i,8))
        st = pat.settings
        assert (p['end'],p['start'],p['rate'],p['direction']) == (
            st.playback_end,st.playback_start,st.sync_rate,st.playback_direction)
        for a,b in zip(p['steps'],pat.steps,strict=True):
            assert a['probability']==b.probability
            if 'slots' in a:
                assert a['mask']==b.assigned_note_mask
                assert [bytes(x.values()) for x in a['slots']]==[x.to_bytes() for x in b.notes]
            else:
                assert a['hits']==(b.micro_hits if b.active else 0)
                assert a['sample']==b.drum_choice and a['velocity']==b.velocity


def verify(path, oracle):
    assert digest(path.read_bytes())==ZIP
    start = time.perf_counter()
    w = csv.writer(sys.stdout,lineterminator='\n')
    w.writerow(['path','size','sha256','tail_nonzero','tail_sha256','settings_nonzero_blocks',
                'tempo','swing','replay_equal','tempo_edit_sha256'])
    with zipfile.ZipFile(path) as z:
        names = sorted(n for n in z.namelist() if n.startswith('Tracks/') and n.endswith('.ncs'))
        assert len(set(names))==len(names)==31
        for n in names:
            assert z.getinfo(n).file_size==SIZE
            x = z.read(n)
            s = Session(x)
            assert not s.issues and s.edit()==x
            if oracle:
                compare(s,oracle)
            reserved = sum(any(x[o+4:o+40]) for o in (settings(*divmod(i,8)) for i in range(64)))
            tail = x[0x27024:]
            y = s.edit(tempo=x[52]+1)
            assert y==x[:52]+bytes([x[52]+1])+x[53:] and Session(y).edit(tempo=x[52])==x
            w.writerow([n,len(x),digest(x),sum(map(bool,tail)),digest(tail),reserved,x[52],x[53],1,digest(y)])
            if n.endswith('/00_SESSION.ncs'):
                first = s
            if n.endswith('/11_SESSION.ncs'):
                assert x[14072]==128
                reject(lambda:s.edit(**{'0.4.13.1.pitch':60}))
    w.writerow([])
    w.writerow(['00_SESSION field','offset','length','old','new','output_sha256'])
    for k,o,val in [('tempo',52,124),('swing',53,58),('0.0.1.0.pitch',772,57),
                    ('0.0.1.0.gate',773,12),('0.0.1.0.delay',774,2),
                    ('0.0.1.0.velocity',775,96),('0.0.1.probability',769,4),
                    ('2.0.0.hits',0xcdd4,9),('2.0.0.sample',0xcdb4,1),
                    ('2.0.0.velocity',0xcd74,110),('0.0.direction',0x667,1)]:
        y,diff = first.preview(**{k:val})
        x = first.original
        assert len(diff)==1 and field(k)[0]==o and y==x[:o]+bytes([val])+x[o+1:]
        assert Session(y).edit(**{k:x[o]})==x
        if oracle:
            compare(Session(y),oracle)
        w.writerow([k,o,1,x[o],val,digest(y)])
    print('31 replays, 42 isolated edits, oracle',bool(oracle),
          'seconds',round(time.perf_counter()-start,3),file=sys.stderr)


if __name__=='__main__':
    if not __debug__:
        raise SystemExit('enable assertions')
    if len(sys.argv)==1:
        tests()
    else:
        mod = None
        if len(sys.argv)>2:
            parser = Path(sys.argv[2])/'src/circuit_tracks/ncs_parser.py'
            assert digest(parser.read_bytes())==ORACLE
            spec = importlib.util.spec_from_file_location('reference_ncs',parser)
            mod = importlib.util.module_from_spec(spec)
            sys.modules[spec.name] = mod
            spec.loader.exec_module(mod)
        verify(Path(sys.argv[1]),mod)
