from pathlib import Path
import hashlib
expected=bytes.fromhex('362324e9256ebef5b4a0b30790b3bc19cd76b7511e8d57604fcaf069fd216e9f')
actual=hashlib.sha256(Path('kernel.so').read_bytes()).digest()
with open('identity.hpp','w') as f:
    print('#include "support.hpp"',file=f)
    for name,value in [('selected',actual),('trusted',expected)]:
        print('constexpr countin::Build '+name+'{{'+','.join(map(str,value))+'},1};',file=f)
if actual != expected:
    raise SystemExit("D11 kernel differs from approved GCC build")
