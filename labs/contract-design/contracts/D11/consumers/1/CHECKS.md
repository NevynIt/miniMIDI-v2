# Replay on x86-64 Linux

Run from the consumer directory with assertions enabled.

```sh
set -eu
tmp=$(mktemp -d)
root=labs/contract-design/contracts
out="$tmp/D11/final"
mkdir -p "$out"
git show 4f05f1b1215c4e3c31000aebc07eca3379001ed7:$root/D11/v1/contract.hpp > "$out/contract.hpp"
stage_header(){
  mkdir -p "$tmp/$1/final"
  git show "$2:$root/$1/final/contract.hpp" > "$tmp/$1/final/contract.hpp"
}
stage_header D01 1849d20afadfa6b5a44754b4488567036c44d024
stage_header D02 29dfd601b3bfb0fe36403539b1da50f6165921b1
stage_header D03R cdcf44caa919773c02e4480f445d1b9b5e8014ed
stage_header D06 bdf2f69e0ccdee28ad1c06a2ad148d107bcb95e0
stage_header D10 9f8c4f2eeaf93f0e761728ff3ca1c42e88dbed42
flags="-std=c++17 -O2 -Wall -Wextra -Werror"
echo '#include "contract.hpp"' | g++ $flags -I"$out" -x c++ -fsyntax-only -
cp support.hpp examples.cpp kernel.cpp "$out/"
cd "$out"
g++ $flags -fPIC -shared kernel.cpp -o kernel.so
sha256sum kernel.so
python3 - <<'PY'
from pathlib import Path
import hashlib
expected=bytes.fromhex('362324e9256ebef5b4a0b30790b3bc19cd76b7511e8d57604fcaf069fd216e9f')
actual=hashlib.sha256(Path('kernel.so').read_bytes()).digest()
with open('identity.hpp','w') as f:
    print('#include "support.hpp"',file=f)
    for name,value in [('selected',actual),('trusted',expected)]:
        print('constexpr countin::Build '+name+'{{'+','.join(map(str,value))+'},1};',file=f)
assert actual==expected
PY
g++ $flags examples.cpp ./kernel.so -o check
./check
python3 - <<'PY'
from http.server import HTTPServer, SimpleHTTPRequestHandler
from pathlib import Path
from threading import Thread
from urllib.request import urlopen
with HTTPServer(('127.0.0.1', 0), SimpleHTTPRequestHandler) as server:
    thread = Thread(target=server.serve_forever)
    thread.start()
    try:
        for name in ('contract.hpp', 'support.hpp', 'examples.cpp', 'kernel.cpp'):
            with urlopen(f'http://127.0.0.1:{server.server_port}/{name}') as response:
                assert response.read() == Path(name).read_bytes()
        print('4 exact downloads')
    finally:
        server.shutdown()
        thread.join()
PY
```

Expected and observed with Debian GCC 12.2 on x86-64 Linux, exit 0 and four HTTP 200 responses.

```
362324e9256ebef5b4a0b30790b3bc19cd76b7511e8d57604fcaf069fd216e9f  kernel.so
replay only: voices=2 events=51 lead=104 build=36 report=20
4 exact downloads
```

The generated identity.hpp is local build output. Different compilers or linkers can change the binary. A digest mismatch stops this fixture. A different build needs its own review. Staging checks cover source downloads for pass one.
