# Local replay

Run from the consumer directory. The isolated compile sees only D04R before the example's D01 dependency is installed. The second compile uses the intended sibling layout.

```sh
set -eu
tmp=$(mktemp -d)
root=labs/contract-design/contracts
out="$tmp/D04R/final"
mkdir -p "$out" "$tmp/D01/final"
git show 2de4a1619f9608d0a5c648e37e1a74a2692409ea:$root/D04R/v1/contract.hpp > "$out/contract.hpp"
flags="-std=c++17 -O2 -Wall -Wextra -Werror"
echo '#include "contract.hpp"' | g++ $flags -I"$out" -x c++ -fsyntax-only -
git show 1849d20afadfa6b5a44754b4488567036c44d024:$root/D01/final/contract.hpp > "$tmp/D01/final/contract.hpp"
cp examples.cpp support.hpp "$out/"
cd "$out"
g++ $flags examples.cpp -o check
./check
```

Expected and observed on x86-64 Linux with GCC 12.2, assertions enabled, no compiler diagnostics and exit 0.

```
cut=3 gain=0.50 cycles=256 level=4 routes=104 ticket=16 hit silence late busy failure ok
```

Continue in the staged directory for the local download check.

```sh
python3 - <<'PY'
from http.server import HTTPServer, SimpleHTTPRequestHandler
from pathlib import Path
from threading import Thread
from urllib.request import urlopen
with HTTPServer(('127.0.0.1',0), SimpleHTTPRequestHandler) as server:
    thread = Thread(target=server.serve_forever)
    thread.start()
    try:
        for name in ('contract.hpp','support.hpp','examples.cpp'):
            with urlopen(f'http://127.0.0.1:{server.server_port}/{name}') as response:
                assert response.read() == Path(name).read_bytes()
        print('3 exact downloads')
    finally:
        server.shutdown()
        thread.join()
PY
```

Expected and observed three HTTP 200 responses and `3 exact downloads`. This checks source assembly only. The player and final page belong to later stages.
