# Reproduce the D03 coverage audit

Run from the repository root in Bash. Only the diagnostic source and the pinned final headers are needed for the default probe. No same-pass or revised provider required. The four approved console clients are separate regression checks. Followed all handoff inputs with git show, checking stage IDs across 29 distinct commits. Extracted final headers and clients match the linked worktree bytes.

## Approved inputs and standalone checks

```sh
set -eo pipefail
root=labs/contract-design/contracts
t=$(mktemp -d)
flags="-std=c++17 -Wall -Wextra -Werror"
for pair in D01:1849d20afadfa6b5a44754b4488567036c44d024 D02:29dfd601b3bfb0fe36403539b1da50f6165921b1 D03:0620a6f305562ab0af654d2689dea2aded1c5a2c D04:13ef941f50d5c3601c42f372e410c6282d2c9d72
do
  dep=${pair%:*}
  mkdir -p "$t/$dep/final"
  for file in contract.hpp examples.cpp
  do
    git show "${pair#*:}:$root/$dep/final/$file" > "$t/$dep/final/$file"
  done
  printf '#include "%s/%s/final/contract.hpp"\nint main(){}\n' "$t" "$dep" |
    c++ $flags -x c++ - -o "$t/alone"
  "$t/alone"
  c++ $flags "$t/$dep/final/examples.cpp" -o "$t/client"
  "$t/client"
done
mkdir -p "$t/D03/audit"
cp "$root/D03/audit/probe.cpp" "$t/D03/audit/"
cd "$t/D03/audit"
c++ $flags probe.cpp -o probe
./probe
c++ $flags -O2 -fsanitize=undefined -fno-sanitize-recover=all probe.cpp -o ub
./ub
```

All standalone headers, approved clients and both diagnostic builds exited zero with Debian GCC 12.2.0. Expected and observed on x86-64

```text
restart 100 jobs source 4 history 16 background 24 synth 288/312
source 12000 sink 6000 history 16384 echo 12000 RR 73
```

The example assertions check more than the printed values. Selected expected and observed regression results

| Pin | Observation |
|---|---|
| D01 | Stale completion rejected, retired input 9000, both profiles pinned 4000 then flip 8000 |
| D02 | 48-event burst, 51 ordered, final release once, both profiles chain 31/0 and flip offset 24 |
| D03 | Solo 4096, stolen 2048, tail 1024, end 0. Trio 6144, 32 frames matched. Both profiles retrigger 1100, flip 2100, CC 1100, missing 100, choke 2100, bus 3622. Partial 3232 became zero in history. Fixed and float negative half 0 and −1 |
| D04 | Both profiles dry 16384, wet 8192, stale off −4096, absent and late zero, busy 1. Failed receive hidden until separate track retirement. Queue 56 and ticket 16 bytes |

## Entry removal and native export

```sh
c++ $flags -DOMIT_PB probe.cpp -o omit
./omit
if c++ $flags -DOMIT_PB -DEXPORT_SERVICE -c probe.cpp -o bad.o 2>negative.log
then exit 1
fi
grep 'no member named.*process' negative.log
c++ $flags -Os -c probe.cpp -o plain.o
c++ $flags -Os -DEXPORT_SERVICE -c probe.cpp -o service.o
size plain.o service.o
nm -S --radix=d service.o | grep ' T service_only'
nm -SC plain.o | grep -E 'Synth|Sampler|ClockLamp|extension_pb'
```

Expected and observed that typed RR alone succeeds and the attempted native export without a PB method fails at D03 contract.hpp line 60. GCC reports that Background has no member named process. With the rejecting stub enabled the native build succeeds. GNU size reports text 2576 and 2764, data zero and BSS 16384 in both. The BSS is the external ring. The difference includes object metadata and all four exports. Only extension_pb matched the last filter. This checks symbol emission, not absence of every inlined operation.

## Header separation counterfactual

In the same scratch tree, construct a prefix copy up to the approved marker and close its two namespaces. Never edit a pinned input. The first compilation should pass, the second should fail on the removed types. Both predictions held. D04 lines 5 and 76 require Clip and Kit even though main only uses Trim.

```sh
(
  cd "$t"
  mkdir -p split/D03/final split/D04/final
  ln -s "$t/D02" split/D02
  cp D04/final/contract.hpp split/D04/final/
  sed '/^\/\/ Portable contract probes/,$d' D03/final/contract.hpp >split/D03/final/contract.hpp
  echo '}}' >>split/D03/final/contract.hpp
  printf '#include "split/D03/final/contract.hpp"\nint main(){}\n' |
    c++ $flags -x c++ - -o alone
  printf '#include "split/D04/final/contract.hpp"\nint main(){minimidi::calls::Trim t;return t.get();}\n' >trim.cpp
  if c++ $flags trim.cpp -o trim 2>trim.err
  then exit 1
  fi
  grep -m4 -E 'Clip|Kit' trim.err
)
```

## Optional archived VM check

Use the numbered Firmware exports matching R204 1ce55d19b1374744b0a157f0f4a245b5cda60c47, R208 e559e604daeb65a6334a60b3876dcd236e1471a4 and R266 25a05e05e96cfbbe9d7674838e66c33cad414002. Set m to their common parent. Only this diagnostic mode links historical C sources. Original provider and fixture notices apply.

```sh
for part in vm fixture
do
  cc -std=c11 -Wall -Wextra -Werror -I"$m/R204/include" -I"$m/R208" -c "$m/R266/$part.c" -o "$part.o"
done
c++ $flags -DVM_LIMIT -I"$m/R204/include" -I"$m/R266" probe.cpp vm.o fixture.o -o vmtest
./vmtest
```

Expected and observed VM accepted 4 rejected 5, followed by the normal trace. D02 accepted the five note-ons. The independent R266 check uses its original block type. No D03 VM adapter or Lua interpreter was linked into the ordinary probe.

## Portability and cost

```sh
em++ $flags -O2 probe.cpp -sENVIRONMENT=node -o probe.js
node probe.js
for cpu in cortex-m0plus cortex-m33
do
  arm-none-eabi-g++ $flags -mcpu=$cpu -mthumb -Os -fno-exceptions -fno-rtti -DEXPORT_SERVICE -c probe.cpp -o "$cpu.o"
  arm-none-eabi-nm --radix=d -S "$cpu.o" | grep -E ' T (extension|service_only)_(pb|rr)'
done
```

Emscripten 3.1.64 and Node 22.24.0 returned zero. Same values with job sizes 4, 8, 12 and 280/300. Arm GCC 12.2.1 produced these decimal symbol sizes in bytes, excluding callees

| Target | Mixed PB | Mixed RR | Background PB | Background RR |
|---|---:|---:|---:|---:|
| M0+ | 26 | 20 | 22 | 18 |
| M33 | 24 | 18 | 18 | 14 |

Object checks only. These figures do not qualify linked SRAM closure, concurrency, callback timing or deadlines.

## Inventory reconciliation

From repository root, compare the CSV against the primary inventory at 5b073889c71df9e470f48587f86c26f248c94918. The check must find 57 units, 90 distinct capabilities, 24 P units and 46 P capabilities.

```sh
python3 - <<'PY'
import csv, re, subprocess
from collections import Counter
with open('labs/contract-design/contracts/D03/audit/coverage.csv') as stream:
    rows=list(csv.DictReader(stream))
pin='5b073889c71df9e470f48587f86c26f248c94918'
inventory=subprocess.check_output(['git','show',pin+':firmware/inventory/07-binary-module-plan.md'],text=True)
expected={}
for line in inventory.splitlines():
    if line.startswith('| <a'):
        unit=re.search(r'\*\*(\w+) ·',line)[1]
        expected[unit]=line.split('|')[2].strip()
assert len(rows)==len(expected)==57
assert {r['unit']:r['capabilities'] for r in rows}==expected
assert all(all(r.values()) for r in rows)
ids=[i for r in rows for i in r['capabilities'].split(', ')]
assert len(ids)==len(set(ids))==90
p=[r for r in rows if r['unit'].startswith('P')]
assert len(p)==24 and sum(len(r['capabilities'].split(', ')) for r in p)==46
print(Counter(r['verdict'] for r in rows))
PY
```
