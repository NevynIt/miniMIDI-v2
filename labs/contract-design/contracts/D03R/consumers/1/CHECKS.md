# Replay from the consumer directory

```sh
set -eu
tmp=$(mktemp -d)
root=labs/contract-design/contracts
for pair in D03R/v1:6badfa06091eb0c5f6b173d34bfefb3ad7eed6c0 D02/final:29dfd601b3bfb0fe36403539b1da50f6165921b1 D01/final:1849d20afadfa6b5a44754b4488567036c44d024
do
  dir=${pair%:*}
  mkdir -p "$tmp/$dir"
  git show "${pair#*:}:$root/$dir/contract.hpp" > "$tmp/$dir/contract.hpp"
done
flags="-std=c++17 -Wall -Wextra -Werror -O2 -I$tmp/D03R/v1"
echo '#include "contract.hpp"' | g++ $flags -x c++ -fsyntax-only -
g++ $flags examples.cpp -o "$tmp/check"
"$tmp/check"
nm -S "$tmp/check" | grep -E ' T (solo|trio|meter)_'
```

Expected and observed with GCC 12.2 x86-64 Linux, assertions enabled, exit 0 and no isolated header diagnostics.

```
ok solo=56 trio=88 slots=4/8 mixer=3 echo=24 meter=32
```

Expected and observed exported prepare, stop and pb for each prefix, rr only for meter. Both voice pb symbols were 86 bytes each, excluding callees. Addresses vary. Assertions cover the values and transitions described in review.md. Keep the three headers isolated from any installed copy.
