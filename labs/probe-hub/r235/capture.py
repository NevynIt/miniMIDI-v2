from inspect235 import guard,r
import struct,json,time
with r.route(2) as p:
 assert p.mem(0x2001a9f4)==0
 print([hex(p.mem(0x40090000+i)) for i in [4,0x30,0x88]])
 records=[]
 for _ in range(10):
  guard()
  a=0x2001a888
  b=b''.join(r.word(p.mem(a+i)) for i in range(0,364,4))
  print(struct.unpack_from('<7I',b),b[28:49].hex(),b[356:].hex())
  records.append(b.hex())
  time.sleep(.15)
open('capture.json','w').write(json.dumps(records,indent=1)+'\n')
