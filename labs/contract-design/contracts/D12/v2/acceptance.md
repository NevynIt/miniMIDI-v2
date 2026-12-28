# D12 · Five acceptance tests

## 1. Independent extension

A four-byte revision stream uses a different channel, payload size, lead and depth from the 64-byte region. The receiver refuses a changed epoch. The matching packet arrives before rollover, survives a subsequent mutation of the sender copy and publishes at absolute block 2^32. The previous cut closes as a gap. A last-block send with positive lead fails. This checks value publication. The owner interprets the revision and retains its prior bank on gaps.

## 2. Remove examples

The isolated include uses only D01 at 1849d20afadfa6b5a44754b4488567036c44d024. Restore the sibling D01/final/contract.hpp with git show at that revision under labs/contract-design/contracts. No consumer support, codec, SDK or driver is needed. The [four pins](handoff.json) define deployment composition. The probe uses standard C++17 assertions.

## 3. Coverage

The [unit crosswalk](../v1/analysis.md) covers 57 units and 90 capabilities. These are digital diagnostics only.

| Worked requirement | Probe and boundary |
|---|---|
| One controller, three workers and cold boot | Three independent Worker records begin isolated. Start before ready and an out-of-order chunk fail. Two workers start while a third transfer remains short. This models host confirmations only. Physical SWD is unqualified |
| Cross-lane identity | The independent planner probe below deliberately bypasses demultiplexing. Both lane maps pass fits. Same ticket and channel admit the wrong value 91. With B assigned channel 1, B refuses A as stale and delivers its own 37. Verified for 8 and 64 bytes. Offline admission must reject the ambiguous combined map |
| Two-node transport | A producer and local receiver exchange copied 64-byte values with two-block lead. Reordering succeeds. Duplicate, mismatched channel or lead, out-of-window arrival and double send fail. Independent peer uses lead zero in a synchronous model |
| Late or missing worker | A missing cut clears output. A late copy is refused and the following interval recovers. During replacement a peer closes two valid blocks while the affected lane gaps |
| Stale generation and rejoin | A failed attempt loses authority. Delayed write and isolation requests cannot affect the replacement. Unaligned start fails. Stale data is refused on the fresh subscription |
| Controlled replacement | Live selection fails. Isolate, select a new plan, confirm all bytes, report ready and grant a new cut. The probe simulates content verification and quiescence. It never writes executable code |
| Route change | Advance a D01 track without reading it. After a gap, attach and read the earlier two retained values. D08 route projection and the musical mix remain consumer work |

## 4. Planner uniformity

The reservation check accepts disjoint masks from one writer and refuses unavailable positions, overlapping masks and multiple writers. The same template handles both payloads without a channel policy branch. Check payload capacity and all header, control, maintenance and turnaround costs separately. Verify D11 on every participating node, D06 lead and group timing, D05 quiescence and D10 activation before deploying. A 35-frame transport delay already exceeds a single 32-frame interval. Even a two-block allocation would leave only 29 frames for all remaining costs under that assumption. This arithmetic is not a bound for another path.

## 5. Unused cost

Omit the endpoints for local-only routes. The offline mask check takes at most N(N−1)/2 channel comparisons, constant scratch. Worker transitions are constant time. A successful send, receive and take each copy N payload bytes plus any packet metadata. A gap clears N bytes. One receiver stores Slots payloads and one occupancy flag per slot plus route and cursor. No heap, callbacks or per-sample timestamp math. Zero initialization is a setup cost. Include packet storage, local history, HAL buffers, manifests, stack, timing and transfer cost separately.

| Arm GNU 12.2.1 -Os | Omitted text/data/BSS | 64-byte receive and take wrappers | Undefined symbols |
|---|---|---|---|
| M0+ | 0/0/0 | 464/0/0 | memcpy, memset |
| M33 | 0/0/0 | 380/0/0 | memset |

Relocatable objects exclude instances and linked helpers. Audit linked helper placement and cycles before admission. No physical target timing follows. Host and WASM sizes below are bytes.

## Reproduce

From D12/v2 set t to an absolute empty scratch directory. Save each C++ fence there under the indicated name. Use Bash, GCC 12.2, Arm GNU 12.2.1, Emscripten 3.1.64 and Node 22. Leave assertions enabled.

### check.cpp

```cpp
#include "contract.hpp"
#include <cassert>
#include <cstdio>
using namespace minimidi::distributed;
using minimidi::Block;
constexpr Reservation map[]{{0,1,1},{5,1,6}}, clash[]{{1,2,3},{2,2,2}};
constexpr Reservation split[]{{1,2,1},{2,3,2}};
static_assert(fits(7,map) && !fits(3,map) && !fits(7,clash) && !fits(7,split));

int main() {
    Worker a(1),b(2),c(3);
    Ticket ta{},tb{},tc{};
    Grant ga{},gb{},gc{};
    assert(a.select(7,41,64,ta) && b.select(7,42,64,tb) && c.select(7,43,64,tc));
    assert(!a.start(ta,0,ga) && !a.wrote(ta,1,64));
    assert(a.wrote(ta,0,64) && a.ready(ta) && a.start(ta,0,ga));
    assert(b.wrote(tb,0,64) && b.ready(tb) && b.start(tb,0,gb));
    assert(c.wrote(tc,0,8) && !c.ready(tc) && c.isolate(tc));
    assert(a.live(ta) && b.live(tb) && !c.live(tc));
    Ticket old=tc;
    assert(c.select(7,44,64,tc) && !c.wrote(old,0,64));
    assert(c.wrote(tc,0,64) && c.ready(tc) && !c.start(tc,1153,gc));
    assert(c.start(tc,1152,gc) && !c.isolate(old));
    assert(!c.select(8,45,64,old) && !c.live(tb));
    // Two local endpoints, one 64-byte region. Keep history without a reader.
    Route route{ga,0,2};
    Sender<64> tx(route);
    Receiver<64,4> rx(route,0);
    using Data=Payload<64>;
    Data storage[8]{}, value{}, out{};
    minimidi::Track<Data,8,0> history;
    assert(history.prepare(storage));
    Packet<64> p{},q{};
    value.bytes[0]=23;
    assert(tx.send(0,value,p) && !tx.send(0,value,p));
    value.bytes[0]=24;
    assert(tx.send(1,value,q));
    ++p.channel;
    assert(rx.receive(p)==Result::stale);
    --p.channel;
    ++p.lead;
    assert(rx.receive(p)==Result::stale);
    --p.lead;
    assert(rx.receive(q)==Result::ok && rx.receive(p)==Result::ok);
    assert(rx.receive(p)==Result::duplicate);
    assert(tx.send(2,value,q) && rx.receive(q)==Result::early);
    assert(rx.take(1,out)==Result::invalid);
    for(Block i=0;i<5;++i) {
        assert(history.advance(i));
        auto status=rx.take(i,*history.edit());
        assert(status==((i==2 || i==3)?Result::ok:Result::gap));
    }
    assert(rx.receive(q)==Result::late && history.read()->bytes[0]==0);
    assert(history.read(-2)->bytes[0]==23 && history.read(-1)->bytes[0]==24);
    assert(tx.send(3,value,q) && rx.receive(q)==Result::ok);
    assert(rx.take(5,out)==Result::ok && out.bytes[0]==24);
    Route peer{gb,1,0};
    Sender<64> other(peer);
    Receiver<64,1> localPeer(peer,6);
    assert(a.isolate(ta) && !a.live(ta) && b.live(tb) && c.live(tc));
    Ticket fresh{};
    assert(a.select(7,45,8,fresh) && a.wrote(fresh,0,8) && a.ready(fresh));
    assert(a.start(fresh,192,ga) && !a.isolate(ta));
    Route replacement{ga,0,2};
    Receiver<64,4> joined(replacement,6);
    assert(joined.receive(q)==Result::stale);
    Sender<64> resumed(replacement);
    assert(resumed.send(6,value,p) && joined.receive(p)==Result::ok);
    for (Block i=6;i<8;++i) {
        assert(joined.take(i,out)==Result::gap);
        assert(other.send(i,value,q) && localPeer.receive(q)==Result::ok);
        assert(localPeer.take(i,out)==Result::ok && out.bytes[0]==24);
    }
    assert(joined.take(8,out)==Result::ok);
    // Independent four-byte revision stream, no audio dependency.
    const Block k=Block(1)<<32;
    Route meter{gb,9,1};
    Sender<4> send(meter);
    Receiver<4,2> receive(meter,k-1);
    Payload<4> revision{{1,2,3,4}}, local{};
    Packet<4> update{};
    assert(send.send(k-1,revision,update));
    ++update.ticket.epoch;
    assert(receive.receive(update)==Result::stale);
    --update.ticket.epoch;
    assert(receive.receive(update)==Result::ok);
    update.value.bytes[0]=99;
    assert(receive.take(k-1,local)==Result::gap);
    assert(receive.take(k,local)==Result::ok && local.bytes[0]==1);
    assert(!send.send(minimidi::last_block,revision,update));
    std::printf("worker=%zu sender=%zu rx64=%zu rx4=%zu\n",
                sizeof(a),sizeof(tx),sizeof(rx),sizeof(receive));
}
```

### cost.cpp

```cpp
#include "contract.hpp"
#ifdef ENABLE
using namespace minimidi::distributed;
Result put(Receiver<64,4>& r,const Packet<64>& p) { return r.receive(p); }
Result get(Receiver<64,4>& r,minimidi::Block b,Payload<64>& p) { return r.take(b,p); }
#endif
```

### Compile and execute

```bash
set -e
flags="-std=c++17 -I. -Wall -Wextra -Werror -Os"
echo '#include "contract.hpp"' | c++ $flags -x c++ -fsyntax-only -
c++ $flags -fsanitize=undefined -fno-sanitize-recover=undefined "$t/check.cpp" -o "$t/check"
"$t/check"
source /opt/emsdk/emsdk_env.sh >/dev/null 2>&1
em++ $flags "$t/check.cpp" -sENVIRONMENT=node -o "$t/check.js"
node "$t/check.js"
for cpu in cortex-m0plus cortex-m33; do
 for mode in '' -DENABLE; do
  arm-none-eabi-g++ $flags -fno-exceptions -fno-rtti -mthumb -mcpu=$cpu $mode -c "$t/cost.cpp" -o "$t/o"
  arm-none-eabi-size "$t/o"
  arm-none-eabi-nm -u "$t/o"
 done
done
```

Expected and observed silent include success, exit zero throughout, Arm table above and this line on both x86-64 UBSan and wasm32

```text
worker=40 sender=48 rx64=312 rx4=64
```

## Prior evidence replay

Use the Firmware revisions in ../v1/analysis.md plus R237's pinned dependencies. This reruns the R237 host sanitizer client and checks archived records for the other rounds. It does not recreate physical activity or run an emulator. R283 hashes are comparisons of recorded per-lane results.

```bash
set -e
cd /mnt/data/Firmware
bash R237/check.sh pc
python3 - <<'PY'
import json
from pathlib import Path
def load(name):
    return json.loads(Path(name).read_text())
faults=load('R254/trace.json')
assert len(faults)==24 and sum(map(len,faults.values()))==1134
assert load('R280/fault.json')['C']['diag'][11]==7
base=load('R283/build/0.json')
for i in range(3):
    case=load(f'R283/build/{i+1}.json')
    assert len(case['trace'])==98
    assert [k for k,r in enumerate(case['trace']) if not r['tickets'][i]]==[0,1,34,35,36,37]
    for j in range(5):
        if j!=i:
            assert case['lanes'][j]==base['lanes'][j]
    for x,y in zip(case['trace'],base['trace']):
        for j in range(3):
            if j!=i:
                for key in ('tickets','clocks','swd'):
                    assert x[key][j]==y[key][j]
print('24 scenarios, flags 7, three isolated outages')
PY
```

Expected and observed four dependency checks, PASS native and `24 scenarios, flags 7, three isolated outages`.

## Independent pass-one replay

1. **Extension.** A four-byte clipping bitmap reports frames 0 and 31 after reordered arrival. Zero bytes with ok mean a quiet interval. Zero bytes with gap mean missing evidence. A generation-only mismatch is refused.
2. **Isolation.** D01 remains the only include dependency. The planner include path is redirected to the header under test. Runtime and consumer files are unchanged.
3. **Coverage.** The planner's ambiguous case is intentionally unsafe and must be excluded before deployment. Its corrected case tests receiver rejection. The consumer starts above block 2^32, isolates one missing worker, retries under a new generation and reads −103 now and −101 two blocks earlier on a late listener join. The runtime client closes the final representable interval without wrapping.
4. **Uniformity.** With 36 diagnostic bytes and eight additional framing bytes, PCM requires 108 of 128 bytes and the bitmap 48 of 64. Two blocks cover 63 frames and refuse 65. Three cover 80. For arrival two positions ahead, four slots allow immediate admission. Two require a retry after the first cut. The mask check alone cannot certify any of these bounds.
5. **Unused cost.** The enabled M0+ comparison below includes a global receiver and startup code, unlike the wrapper-only table. Expected and observed text/data/BSS for identity, three bytes and 64 bytes with four slots are 2/0/0, 548/4/64 and 596/4/312. Both enabled objects reference memcpy and memset. Omit the monitor to save its receiver, sender, packets, lane reservation and 32 comparisons per block.

From D12/v2 with the same absolute scratch directory, GCC 12.2 on x86-64 Linux and the pinned Git objects, run

```bash
set -eu
base=labs/contract-design/contracts/D12
git show 11f6329c1dfdf4e53d07c9e3ef3dbd488935a0f0:$base/reviews/planner-1/client.cpp > "$t/original.cpp"
sed 's|D12/v1/contract.hpp|contract.hpp|' "$t/original.cpp" > "$t/planner.cpp"
git show e27a70291b3c8f2dd5bce9d23b68ce23bbfd87d2:$base/reviews/runtime-1/client.cpp > "$t/runtime.cpp"
for file in examples.cpp support.hpp; do
  git show ebc1d90eeb81ffcf73b21cf1031d17b3f9ae097f:$base/consumers/1/$file > "$t/$file"
done
flags="-std=c++17 -I. -O2 -Wall -Wextra -Werror"
for unit in planner runtime examples; do
  for mode in '' '-fsanitize=undefined -fno-sanitize-recover=all'; do
    c++ $flags $mode "$t/$unit.cpp" -o "$t/$unit"
    "$t/$unit"
  done
done
for opt in EMPTY WIDTH=3 WIDTH=64; do
  arm-none-eabi-g++ $flags -mcpu=cortex-m0plus -mthumb -Os -fno-exceptions -D$opt -c "$t/runtime.cpp" -o "$t/test.o"
  arm-none-eabi-size "$t/test.o"
  arm-none-eabi-nm -u "$t/test.o"
done
```

Expected and observed exit zero throughout. Each client's output repeated in plain and UBSan modes.

```text
N=8 slots=2 packet=48 receiver=72
N=64 slots=4 packet=104 receiver=312
3/2 rx=56 tx=48 packet=48 gap,7,9,closed
64/4 rx=312 tx=48 packet=104 gap,7,9,closed
ok nodes=4 lead=2/3 tx=48 pcm=312 map=72 worker=40
```
