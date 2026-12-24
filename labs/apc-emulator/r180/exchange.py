from crossing import Engine
from pathlib import Path
import struct
import sys

e = Engine(sys.argv[1:])
data = Path('Android.mmp').read_bytes()
assert e.call(f'load {len(data)}', data) == 'ok'
v = struct.unpack('<352i', e.binary('view 0'))
assert v[256]==57 and v[322]==85 and v[344:346]==(5,2304)
assert v[346]==8 and v[350]==16 and not v[6]
assert e.call('enable') == e.call('op 12 1 60 101') == 'ok'
assert any(any(e.block()[2]) for _ in range(25))
print('Android JNI Viola returned, mix 85, AAEEA 8/16 stopped and playable')
e.close()
