# Local replay

Run from the consumer directory. Keep assertions enabled.

```sh
set -eu
tmp=$(mktemp -d)
root=labs/contract-design/contracts
out="$tmp/D05/final"
mkdir -p "$out" "$tmp/D01/final" "$tmp/D04R/final" "$tmp/D02/final"
git show cd6695bd5fdf3266b896024ea1c1b88b0fd01eab:$root/D05/v1/contract.hpp > "$out/contract.hpp"
git show 1849d20afadfa6b5a44754b4488567036c44d024:$root/D01/final/contract.hpp > "$tmp/D01/final/contract.hpp"
git show 921ae0ce9ee519f2e130042d43241aa90c8d2fc8:$root/D04R/final/contract.hpp > "$tmp/D04R/final/contract.hpp"
flags="-std=c++17 -O2 -Wall -Wextra -Werror"
echo '#include "contract.hpp"' | g++ $flags -I"$out" -x c++ -fsyntax-only -
git show 29dfd601b3bfb0fe36403539b1da50f6165921b1:$root/D02/final/contract.hpp > "$tmp/D02/final/contract.hpp"
cp examples.cpp support.hpp "$out/"
cd "$out"
g++ $flags examples.cpp -o check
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
        for name in ('contract.hpp', 'support.hpp', 'examples.cpp'):
            with urlopen(f'http://127.0.0.1:{server.server_port}/{name}') as response:
                assert response.read() == Path(name).read_bytes()
        print('3 exact downloads')
    finally:
        server.shutdown()
        thread.join()
PY
```

Expected and observed with GCC 12.2 on x86-64 Linux, no compiler diagnostics, exit 0 and three HTTP 200 responses.

```
ok range=2048 audio=600 pulse=9 lane=56 tile=10 controls=16/28
3 exact downloads
```

The staged layout verifies source delivery for this pass. Browser playback and the assembled site are later checks.
