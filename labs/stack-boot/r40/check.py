"""Reconcile the pinned binary, physical transcript and handback offline."""
import json
import re
import struct
from protocol import HERE, IMAGE, INDEX, PAGES

def verify():
    results = HERE/'results'
    log = (results/'trial.txt').read_text()
    rescue = (results/'rescue.txt').read_text()
    assert 'JEDEC 684018' in rescue and 'SWD rescue verified' in rescue
    assert (HERE/'build/voice2.bin').read_bytes() == IMAGE
    assert json.loads((HERE/'build/index.json').read_text()) == INDEX
    assert log.count('bootstrap.bin verified slot=2') == 1
    assert log.count('REJECT TARGET_OR_IMAGE') == 4
    assert log.count("b'DENIED'") == 2
    assert log.count('witness slot=3 role=C id=1 uid=5044187858B16B0C') == 12
    assert log.count('boot 185 beat') == 6
    assert 'journal verified 40ffffff40ffffff40ffffff402244ff40114488' in log
    assert log.count('49152 flash bytes match, GP18-20 and PIO idle. Heartbeat moved: True') == 6
    assert 'restoration verified' in log and 'idle slot 0 bridges off epoch 3899' in log
    assert log.count('reset NUL bytes 1') == 7
    assert all(f"b'{s}'" in log for s in ('ORDER','DUP','CONFLICT','LOCKED'))
    cases = []
    sections = re.split(r'\S+Z case ',log)[1:]
    assert len(sections)==5
    for part, name, outcome in zip(sections, ('lost','corrupt','unapproved','failed','accepted'),
                                   ['INTERRUPTED']*3+['ROLLBACK_WDT','CONFIRMED']):
        assert part.startswith(name+'\n')
        rows = re.findall(r"^\S+ P([0-9a-f])([0-9a-f]+) b'(ACK|VERIFIED|BAD HASH)'",part,re.M)
        assert len(rows)==(5 if name=='lost' else 16)
        for i,(index,prefix,ack) in enumerate(rows):
            assert int(index,16)==i
            page = PAGES[i]
            if name=='corrupt' and i==5:
                page=bytes([page[0]^1])+page[1:]
            assert page.hex().startswith(prefix)
            assert ack == ('ACK' if i<15 else 'BAD HASH' if name=='corrupt' else 'VERIFIED')
        v = 2 if name=='accepted' else 1
        replies = re.findall(r"first reply b'B 50447350C057631C v(\d) (\w+)' latency_ms ([.\d]+)",part)
        assert len(replies)==(2 if v==2 else 1)
        assert all((version,state)==(str(v),outcome) for version,state,_ in replies)
        notes = re.findall(r"b'NOTE (\w+) (\w+)'",part)
        assert len(notes)==3*len(replies)
        for k,f in notes:
            expected=round(4400*2**((int(k,16)-69)/12-v))
            assert int(f,16)==expected
            if v==2:
                table=INDEX['slots'][1]['bytes']-128*14*2
                assert struct.unpack_from('<H',IMAGE,table+2*(14*int(k,16)+7))[0]==expected
        elapsed=float(re.search(r'transfer_ms ([.\d]+)',part)[1])
        cases.append(dict(name=name, pages=len(rows), transfer=elapsed,
                          response=float(replies[0][2]), state=outcome, version=v,
                          reset=float(replies[1][2]) if v==2 else None))
    return cases

if __name__=='__main__':
    print(json.dumps(verify(),indent=2))
