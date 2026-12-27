"""Reconstruct R162 start.rgb from its lossless preview and verify producer hash."""
from pathlib import Path
import zlib, hashlib
png=Path('fixture/start.png').read_bytes()
assert png[37:41]==b'IDAT'
data=zlib.decompress(png[41:41+int.from_bytes(png[33:37],'big')])
out=bytearray()
for y in range(240):
    line=data[y*721:(y+1)*721]
    assert line[0]==0
    for i in range(1,721,3):
        r,g,b=line[i:i+3]
        out.extend((((r>>3)<<11)|((g>>2)<<5)|(b>>3)).to_bytes(2,'big'))
assert hashlib.sha256(out).hexdigest()=='315e23f7701c1475f63883113c9528bdb7d5183b77759ebd7c6e27a3cf65c82a'
Path('build/start.rgb').write_bytes(out)
