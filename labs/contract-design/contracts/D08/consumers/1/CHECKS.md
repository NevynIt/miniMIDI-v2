# Local replay

Run from the consumer directory with assertions enabled.

```sh
set -eu
tmp=$(mktemp -d)
root=labs/contract-design/contracts
out="$tmp/D08/final"
mkdir -p "$out"
git show 9037ead3e9da99be6885be241258c52532b407ff:$root/D08/v1/contract.hpp > "$out/contract.hpp"
stage_header(){
  mkdir -p "$tmp/$1/final"
  git show "$2:$root/$1/final/contract.hpp" > "$tmp/$1/final/contract.hpp"
}
stage_header D01 1849d20afadfa6b5a44754b4488567036c44d024
stage_header D02 29dfd601b3bfb0fe36403539b1da50f6165921b1
flags="-std=c++17 -O2 -Wall -Wextra -Werror"
echo '#include "contract.hpp"' | g++ $flags -I"$out" -x c++ -fsyntax-only -
stage_header D04R 921ae0ce9ee519f2e130042d43241aa90c8d2fc8
stage_header D05 1bc8258189cd4e65068630f8813f5276ddeab685
cp support.hpp examples.cpp "$out/"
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

Expected and observed on x86-64 Linux, GCC 12.2, exit 0 without compiler diagnostics and three successful HTTP responses.

```
ok level=2 held=2 board=80 editor=48 peer=24 pixels=6
3 exact downloads
```

Local checks cover the staged sources. The player and assembled site belong to later passes.
