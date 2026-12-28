# Replay locally

Run from the consumer directory with assertions enabled.

```sh
set -eu
tmp=$(mktemp -d)
root=labs/contract-design/contracts
out="$tmp/D12/final"
mkdir -p "$out" "$tmp/D01/final"
git show 4cdc1ff557683dd81ec6d9d13ed9358a1cf18b58:$root/D12/v1/contract.hpp > "$out/contract.hpp"
git show 1849d20afadfa6b5a44754b4488567036c44d024:$root/D01/final/contract.hpp > "$tmp/D01/final/contract.hpp"
flags="-std=c++17 -O2 -Wall -Wextra -Werror"
echo '#include "contract.hpp"' | g++ $flags -I"$out" -x c++ -fsyntax-only -
cp examples.cpp support.hpp "$out/"
cd "$out"
g++ $flags examples.cpp -o check
./check
g++ $flags -fsanitize=undefined -fno-sanitize-recover=all examples.cpp -o sanitized
./sanitized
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

Expected and observed with GCC 12.2 on x86-64 Linux, exit 0 without diagnostics. Both builds printed the same line and all three GETs returned HTTP 200.

```
ok nodes=4 lead=2/3 tx=48 pcm=312 map=72 worker=40
3 exact downloads
```

These checks cover the locally staged source layout. The browser player and site assembly belong to later passes.
