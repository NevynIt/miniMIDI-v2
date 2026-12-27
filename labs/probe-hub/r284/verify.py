import sys,json,hashlib,struct
from pathlib import Path
ref=json.loads(Path('report.json').read_text())['trace']
for name in sys.argv[1:]:
    d=json.loads(Path(name+'.json').read_text())
    stress=name=='mixed'
    blob=bytearray(Path('corrected.bin').read_bytes())
    struct.pack_into('<IIII',blob,3328,0x2007fd60,0,0x2007fd94,stress)
    assert hashlib.sha256(blob).hexdigest()==d['sha256']
    assert len(d['rows'])==len(ref)==32 and d['depth']<=448
    assert d['info'][4:6]==[32*stress,0] and bool(d['info'][7])==(name!='idle')
    assert d['last']==ref[-1]['pcm']
    for i,(r,t) in enumerate(zip(d['rows'],ref)):
        late,pb,rr,end,irq,h,peak,fault=r
        assert h==t['hash'] and fault==(i==16)==(pb>57600)
        assert peak==(0 if fault else max(map(abs,t['pcm'])))
        assert bool(rr)!=bool(fault) and bool(irq)==stress and late+pb+rr<=end<96000
    print(name,'normal maxima late PB RR span IRQ',*[max(x) for x in list(zip(*(r for r in d['rows'] if not r[7])))[:5]],'forced',d['rows'][16],'peer',d['info'][7])
