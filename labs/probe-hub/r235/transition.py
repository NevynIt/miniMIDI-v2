from inspect235 import guard,r
import serial,json,time,struct
from PIL import Image,ImageChops
from pathlib import Path
cam=Path('/reference/.webcam/latest.jpg')
def read():
 assert time.time()-cam.stat().st_mtime<2
 return Image.open(cam).convert('L')
def snapshot(name):
 guard()
 with r.route(2) as p:
  assert p.mem(0x2001a9f4)==0
  b=b''.join(r.word(p.mem(0x2001a888+i)) for i in range(0,364,4))
  print(name,struct.unpack_from('<7I',b),b[28],b[356:].hex())
  Path(name+'.hex').write_text(b.hex()+'\n')
  return b[28]
def command(s):
 guard()
 with serial.Serial('/dev/lab-serial/'+next(r.SYS.glob('5-1:*/tty/ttyACM*')).name,115200,timeout=.35,exclusive=True) as f:
  time.sleep(.15)
  f.reset_input_buffer()
  f.write(b'id\nband\niso\n')
  out=f.read(4096)
  assert all(t in out for t in (b'A1257247063E2178',b'audio_oe=0 sd_oe=0',b'playing=0',b'mute=1'))
  f.write(s+b'\n')
  print(f.read(256))
 time.sleep(1.3)
assert snapshot('stop')==0
base=read()
command(b'panic')
assert snapshot('panic')==3
mid=read()
command(b'play')
assert snapshot('unlock')==0
end=read()
for x,y in [(base,mid),(mid,end),(base,end)]:
 d=ImageChops.difference(x,y).point(lambda v:255 if v>45 else 0)
 print(d.size,d.getbbox(),d.histogram()[255])
