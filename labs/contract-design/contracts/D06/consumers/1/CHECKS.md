# Local replay

From this consumer folder run with assertions enabled.

```sh
set -eu
tmp=$(mktemp -d)
root=labs/contract-design/contracts
out="$tmp/D06/final"
mkdir -p "$out"
git show b574371077555f1b0df48c25df9560177d002b39:$root/D06/v1/contract.hpp > "$out/contract.hpp"
stage_header(){
  mkdir -p "$tmp/$1/final"
  git show "$2:$root/$1/final/contract.hpp" > "$tmp/$1/final/contract.hpp"
}
stage_header D01 1849d20afadfa6b5a44754b4488567036c44d024
stage_header D02 29dfd601b3bfb0fe36403539b1da50f6165921b1
stage_header D03R cdcf44caa919773c02e4480f445d1b9b5e8014ed
flags="-std=c++17 -O2 -Wall -Wextra -Werror"
echo '#include "contract.hpp"' | g++ $flags -I"$out" -x c++ -fsyntax-only -
stage_header D04R 921ae0ce9ee519f2e130042d43241aa90c8d2fc8
stage_header D05 1bc8258189cd4e65068630f8813f5276ddeab685
cp support.hpp examples.cpp "$out/"
cd "$out"
g++ $flags examples.cpp -o check
./check
python3 - <<'PY'
import subprocess
try:
    subprocess.run(['./check', 'stall'], capture_output=True, timeout=1)
except subprocess.TimeoutExpired as e:
    assert e.stdout == b'entered\n'
    print('stalled entry terminated externally')
else:
    raise AssertionError('stall returned')
PY
python3 - <<'PY'
from http.server import HTTPServer, SimpleHTTPRequestHandler
from pathlib import Path
from threading import Thread
from urllib.request import urlopen
with HTTPServer(('127.0.0.1', 0), SimpleHTTPRequestHandler) as server:
    thread = Thread(target=server.serve_forever)
    thread.start()
    try:
        for name in ('contract.hpp', 'support.hpp', 'examples.cpp'):
            with urlopen(f'http://127.0.0.1:{server.server_port}/{name}') as response:
                assert response.read() == Path(name).read_bytes()
        print('3 exact downloads')
    finally:
        server.shutdown()
        thread.join()
PY
```

Expected and observed on x86-64 Linux, GCC 12.2, exit 0 with three HTTP 200 responses.

```
ok period=100000 snapshot=2 miss late core=32 entry=24 cadence=16
stalled entry terminated externally
3 exact downloads
```

The stall argument deliberately never returns. Use only the bounded subprocess above. Its one-second timeout tests containment on the host. It measures no device deadline. Local publication checks cover staged sources for this pass.
