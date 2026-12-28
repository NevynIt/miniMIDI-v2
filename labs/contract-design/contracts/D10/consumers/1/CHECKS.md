# Replay on x86-64 Linux

Run from the consumer directory with assertions enabled.

```sh
set -eu
tmp=$(mktemp -d)
root=labs/contract-design/contracts
out="$tmp/D10/final"
mkdir -p "$out"
git show b350d55a2446a46ff994912aef7ccf63e755eaa6:$root/D10/v1/contract.hpp > "$out/contract.hpp"
stage_header(){
  mkdir -p "$tmp/$1/final"
  git show "$2:$root/$1/final/contract.hpp" > "$tmp/$1/final/contract.hpp"
}
stage_header D01 1849d20afadfa6b5a44754b4488567036c44d024
stage_header D02 29dfd601b3bfb0fe36403539b1da50f6165921b1
stage_header D03R cdcf44caa919773c02e4480f445d1b9b5e8014ed
flags="-std=c++17 -O2 -Wall -Wextra -Werror -fno-pie"
echo '#include "contract.hpp"' | g++ $flags -I"$out" -x c++ -fsyntax-only -
cp support.hpp examples.cpp helper.cpp "$out/"
cd "$out"
g++ $flags -c helper.cpp
for addr in 0x600000 0x700000; do
  g++ $flags -DHELPER_BASE=$addr -no-pie -Wl,--section-start=.pulse=$addr,--section-start=.voice=$(printf "0x%x" $((addr+64))),--section-start=.meter=$(printf "0x%x" $((addr+4096))) examples.cpp helper.o -o check
  objcopy -O binary --only-section=.pulse --only-section=.voice check pulse.bin
  objcopy -O binary --only-section=.meter check meter.bin
  wc -c pulse.bin meter.bin
  objdump -d check | grep 'call.*<pulse>'
  ./check
done
python3 - <<'PY'
from http.server import HTTPServer, SimpleHTTPRequestHandler
from pathlib import Path
from threading import Thread
from urllib.request import urlopen
with HTTPServer(('127.0.0.1', 0), SimpleHTTPRequestHandler) as server:
    thread = Thread(target=server.serve_forever)
    thread.start()
    try:
        for name in ('contract.hpp', 'support.hpp', 'examples.cpp', 'helper.cpp'):
            with urlopen(f'http://127.0.0.1:{server.server_port}/{name}') as response:
                assert response.read() == Path(name).read_bytes()
        print('4 exact downloads')
    finally:
        server.shutdown()
        thread.join()
PY
```

Expected and observed with GCC 12.2, exit 0. Both links produced 310 bytes for pulse.bin and 214 for meter.bin. The direct calls were 0x600107 to 0x600000 and 0x700107 to 0x700000. Both printed the same line.

```
ok hash=2608062464 crossings=2 job=16 meter=16 slot=24
```

All four GETs returned HTTP 200 and the server test printed `4 exact downloads`. This checks local staged sources. The player and assembled site belong to later passes.
