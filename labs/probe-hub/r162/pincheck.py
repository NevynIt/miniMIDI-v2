"""Audit the two stock device trees offline, plus the retained R147 pin table."""
import hashlib, pathlib, struct, sys, re
def walk(data):
    u=lambda i:struct.unpack_from('>I',data,i)[0]
    assert u(0)==0xd00dfeed
    off,strings=u(8),u(12)
    path=[]
    while True:
        t=u(off)
        off+=4
        if t==1:
            end=data.index(0,off)
            path.append(data[off:end].decode())
            off=(end+4)&~3
        elif t==2:path.pop()
        elif t==3:
            n,idx=u(off),strings+u(off+4)
            off+=8
            yield '/'.join(path),data[idx:data.index(0,idx)].decode(),data[off:off+n]
            off=(off+n+3)&~3
        elif t==9:return
        else:assert t==4
assert len(sys.argv)==4
for f in sys.argv[1:]:
    p=pathlib.Path(f)
    data=p.read_bytes()
    print(p.name,hashlib.sha256(data).hexdigest())
    if p.suffix=='.py':
        assert re.search(rb'keys=.*\(21,20,16,6,19,5,26,13\)',data)
        assert b'(25,27,24)' in data and b'spi.open(0,0)' in data
        assert b"(23,22,16,6,17,5,26,13)" in data
        continue

    props={(path.rsplit('/',1)[-1],name):val for path,name,val in walk(data)}
    pins=props['gpio@7e200000','gpio-line-names'].split(b'\0')
    assert all(pins[i]==f'GPIO{i}'.encode() for i in range(2,28))
    for node,expected in [('spi0_pins',(9,10,11)),('spi0_cs_pins',(8,7)),('i2s',(18,19,20,21)),('sdhost-gpio48',(48,49,50,51,52,53))]:
        assert props[node,'brcm,pins']==struct.pack('>'+str(len(expected))+'I',*expected)
        print(node,expected)
