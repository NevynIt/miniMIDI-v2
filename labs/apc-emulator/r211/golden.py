"""Independent storage oracle. No calls to the pixel provider."""
from pathlib import Path
import hashlib
oled=bytearray(130*8)
for page in range(8):
    for x in range(128):
        for bit in range(8):
            y=page*8+bit
            if x in (0,127) or y in (0,63) or (x%8<6 and 9+(x//8*19)%43<y<57):
                oled[page*130+x]|=1<<bit
def ramp(i):
    return bytes([255-i*3,i*33%256,i*9%256])
strip=b''.join(map(ramp,range(25)))
matrix=bytearray()
for y in range(8):
    for x in (reversed(range(8)) if y%2 else range(8)):
        r,g,b=ramp(y*8+x)
        matrix.extend([g,r,b])
    matrix.extend([0,0])
for i,expected in enumerate([oled,strip,matrix,Path('build/start.rgb').read_bytes()]):
    actual=Path(f'build/{i}.bin').read_bytes()
    if actual!=expected:
        offset=next((k for k,(a,b) in enumerate(zip(actual,expected)) if a!=b),min(len(expected),len(actual)))
        raise ValueError(f'frame {i} first difference at byte {offset}')
    print(i,len(expected),hashlib.sha256(expected).hexdigest())
