# D07 · Five tests and reproduction

## 1. Independent extension

A three-byte diagnostic record crosses a nine-byte looping slice starting at byte nine. The final request is one record, then the offset returns to nine. The sink crosses a full queue, rejects a short final transfer and retains the old root. A fresh private sink drains a partial page before publication. A stale conditional replacement fails. These are control-flow probes with fixed immutable identities. They do not simulate filesystem validation or persistence. A second sweep checks every take length from 1 through 79 bytes with seven-byte pages, delayed retirement, wrap and last-page clipping.

## 2. Remove the examples

The isolated include below needs [D05](../../D05/final/contract.hpp), D04R and D01 only. Timing probe adds D06, D03R and D02. Keep contracts in sibling Dxx/final directories with these Git revisions. The isolated include produced no diagnostics. No consumer support, HAL driver or example is linked.

| Contract | Revision |
|---|---|
| D01 | 1849d20afadfa6b5a44754b4488567036c44d024 |
| D02 | 29dfd601b3bfb0fe36403539b1da50f6165921b1 |
| D03R | cdcf44caa919773c02e4480f445d1b9b5e8014ed |
| D04R | 921ae0ce9ee519f2e130042d43241aa90c8d2fc8 |
| D05 | 1bc8258189cd4e65068630f8813f5276ddeab685 |
| D06 | bdf2f69e0ccdee28ad1c06a2ad148d107bcb95e0 |

## 3. Coverage

The [inventory and rate analysis](../v1/analysis.md) distinguishes composition from execution. The probe primes eight mono pages of a one-hour repeat, consumes 256 blocks and drains 16 stereo pages concurrently in logical time. One input remains in flight while recording proceeds. Stale echo, empty read, unavailable device, closed source with delayed completion, wrapped extent, shorter loop, blocked sink and interrupted save are asserted. The long duration is an address range. Repeated wrap is exercised on the small slice. No physical concurrent I/O. The independent stereo probe replays observed read spans with and without synthetic interference. The consumer owns full musical examples.

## 4. Planner uniformity

Both directions use the same byte-slice check, one outstanding D05 operation and two owner actions per successful transfer. The payload is device-accessible in place. D06 at 150 MHz and 48 kHz yields 100000 cycles per release. This arithmetic does not assign that entire period to storage. Before admission require capacity, measured service bounds, alignment, response and turnover lead, backing extent and lifetime proof per binding. Reject concurrent saves without separate evidence. A failed transfer is terminal for that window. Reopen after quiescence. Interrupted persistence leaves the old validated catalogue visible.

## 5. Unused cost

GCC host and wasm32 both used 16936 bytes per 16384-byte payload, including page lanes and fixed metadata. The two-page diagnostic used 184 bytes for 12 payload bytes, an intentionally poor match for tiny transfers. Use resident data for such cases. Revision adds one pointer only when instantiated. No heap, virtual calls, timer, per-sample synchronization or per-cell DMA poll. Each front and advance is constant time. Page retirement restores sink credit. Wide offset arithmetic stays at setup or page boundaries. The PB path retains cursor, readiness and page checks. A partial page can pin an entire allocation. Place large objects in a prepared arena, outside small stacks.

Arm GNU 12.2.1 relocatable text at -Os, bytes. The first object exposes front and advance. The second adds start and finish. Neither defines an instance or includes construction, adapter, linked helpers, copying, cache work or synchronization.

| Target | Local only | With service |
|---|---:|---:|
| Cortex-M0+ | 172 | 1064 |
| Cortex-M33 | 142 | 834 |

No cycle or target qualification. V04 needs an adapter build with independent progress, throughput and CPU evidence. V05 and V07 own physical comparisons.

## Reproduce

From D07/v2 set t to an absolute scratch directory and save the following three fences as check.cpp, cost.cpp and tail.cpp there. Use Bash, GCC 12.2, Arm GNU 12.2.1, Emscripten 3.1.64, Node and Python 3. Keep assertions enabled. Use R279 from d5aa8073db15ccbe87b9fc48eaebe7c6d31d1dd1 at the indicated archive path.

### check.cpp

```cpp
#include "contract.hpp"
#include "../../D06/final/contract.hpp"
#include <cassert>
#include <cstdio>
using namespace minimidi::storage;
using In=Window<std::int16_t,32,32,8>;
using Out=Window<const std::int16_t,64,16,8>;
static_assert(In::batchBytes==2048 && Out::batchBytes==2048);
static_assert(minimidi::timing::period(150000000,48000)==100000);
int main() {
    In source(44,96000ull*3600,true);
    Out sink(0,192000ull*3600);
    In::Request r; In::Ticket t;
    Out::Request w; Out::Ticket u;
    assert(!source.front() && !source.advance() && sink.ready()==128);
    for(unsigned i=0;i<8;i++){
        assert(source.start(r,t)==Status::ok && r.bytes==2048 && r.offset==44+2048*i);
        for(unsigned j=0;j<1024;j++) r.data[j]=i+1;
        assert(source.finish(t,r.bytes)==Status::ok);
    }
    assert(source.ready()==256 && source.start(r,t)==Status::idle);
    auto stale=t;
    for(unsigned b=0;b<256;b++){
        if(b==32){
            assert(source.start(r,t)==Status::ok);
            assert(source.finish(stale,2048)==Status::stale && source.pending());
        }
        assert(*source.front()==int(b/32+1));
        assert(source.advance());
        for(unsigned j=0;j<64;j++) sink.front()[j]=b;
        assert(sink.advance());
        if(b%16==15){
            assert(sink.start(w,u)==Status::ok && w.offset==(b-15)*128);
            assert(w.bytes==2048 && w.data[0]==int(b-15) && w.data[1023]==int(b));
            assert(sink.finish(u,w.bytes)==Status::ok);
        }
    }
    assert(!source.front() && source.start(r,t)==Status::busy);
    source.close();
    assert(!source.done() && source.finish(t,2048)==Status::ok && source.done());
    sink.close(); assert(sink.done());
    In offline(0,2048);
    assert(offline.start(r,t)==Status::ok && offline.finish(t,0)==Status::failed);
    assert(offline.failed() && !offline.front() && !offline.pending());
    In bad(UINT64_MAX-1,64); assert(bad.failed());
    using Tiny=Window<std::uint8_t,3,2,2>;
    Tiny loop(9,9,true);
    Tiny::Request q; Tiny::Ticket e;
    for(unsigned i=0;i<1000;i++){
        assert(loop.start(q,e)==Status::ok && q.offset==9+(i%2)*6);
        assert(q.bytes==(i%2?3u:6u));
        for(unsigned j=0;j<q.bytes;j++) q.data[j]=42;
        assert(loop.finish(e,q.bytes)==Status::ok);
        while(loop.ready()) { assert(*loop.front()==42); assert(loop.advance()); }
    }
    using Write=Window<const std::uint8_t,3,2,1>;
    Write take(10,9);
    Write::Request a; Write::Ticket k;
    for(int i=0;i<2;i++) { for(int j=0;j<3;j++) take.front()[j]=7; assert(take.advance()); }
    assert(take.start(a,k)==Status::ok && !take.front() && !take.advance());
    assert(take.finish(k,6)==Status::ok && take.ready()==1);
    for(int j=0;j<3;j++) take.front()[j]=8;
    assert(take.advance() && take.start(a,k)==Status::ok && a.bytes==3 && a.offset==16);
    Revision<int> slot;
    const int old=1,candidate=2;
    assert(slot.publish(nullptr,old));
    assert(take.finish(k,2)==Status::failed && !take.done() && slot.get()==&old);
    Write retry(100,30);
    for(int j=0;j<3;j++) retry.front()[j]=9;
    assert(retry.advance()); retry.close();
    assert(retry.start(a,k)==Status::ok && a.bytes==3 && retry.finish(k,3)==Status::ok);
    assert(retry.done() && slot.publish(&old,candidate));
    assert(!slot.publish(&old,old) && slot.get()==&candidate);
    using Sink=Window<const std::uint8_t,1,7,3>;
    for(unsigned n=1;n<80;n++){
        Sink z(17,n);
        Sink::Request b; Sink::Ticket token;
        unsigned written=0,read=0;
        for(unsigned tick=0;!z.done();++tick){
            assert(tick<300 && !z.failed());
            if(z.front()){
                *z.front()=++written;
                assert(z.advance());
            }
            if(z.pending() && tick%11==0){
                assert(b.offset==17+read);
                for(unsigned j=0;j<b.bytes;j++) assert(b.data[j]==++read);
                assert(z.finish(token,b.bytes)==Status::ok);
            }
            if(!z.pending()){
                auto status=z.start(b,token);
                assert(status==Status::ok || status==Status::idle);
            }
        }
        assert(written==n && read==n);
    }
    std::printf("ok %zu %zu %zu %zu\n",sizeof(In),sizeof(Out),sizeof(Tiny),sizeof(slot));
}
```

### cost.cpp

```cpp
#include "contract.hpp"
using namespace minimidi::storage;
using W=Window<std::int16_t,32,32,8>;
extern "C" const std::int16_t* readBlock(W& w) { return w.front(); }
extern "C" bool consume(W& w) { return w.advance(); }
#ifdef SERVICE
extern "C" Status issue(W& w,W::Request& r,W::Ticket& t) { return w.start(r,t); }
extern "C" Status retire(W& w,W::Ticket t,unsigned n) { return w.finish(t,n); }
#endif
```

### tail.cpp

```cpp
#include "contract.hpp"
#include <cassert>
#include <cstdio>
using namespace minimidi::storage;
template<unsigned Pages> void replay(const unsigned* times) {
    using W=Window<std::int16_t,64,16,Pages>;
    W w(512,2048*1024,true);
    typename W::Request q;
    typename W::Ticket t;
    for(unsigned i=0;i<Pages;i++){
        assert(w.start(q,t)==Status::ok);
        assert(w.finish(t,q.bytes)==Status::ok);
    }
    unsigned misses=0;
    for(unsigned i=0;i<128;i++){
        while(w.start(q,t)==Status::idle) assert(w.advance());
        assert(w.pending());
        unsigned delay=(times[i]*3+1999)/2000;
        while(delay--) if(!w.advance()) ++misses;
        assert(w.finish(t,2048)==Status::ok);
    }
    std::printf(" %u",misses);
}
int main(){
    unsigned times[128];
    for(int row=0;row<8;row++){
        for(auto& n:times) assert(std::scanf("%u",&n)==1);
        replay<2>(times); replay<8>(times); std::puts("");
    }
}
```

### Commands

```bash
set -e
flags="-std=c++17 -I. -Os -Wall -Wextra -Werror"
echo '#include "contract.hpp"' | c++ $flags -x c++ -fsyntax-only -
c++ $flags -fsanitize=undefined "$t/check.cpp" -o "$t/check"
"$t/check"
source /opt/emsdk/emsdk_env.sh >/dev/null 2>&1
em++ $flags "$t/check.cpp" -sENVIRONMENT=node -o "$t/check.js"
node "$t/check.js"
for cpu in cortex-m0plus cortex-m33; do
 for mode in '' -DSERVICE; do
  arm-none-eabi-g++ $flags -fno-exceptions -fno-rtti -mthumb -mcpu=$cpu $mode -c "$t/cost.cpp" -o "$t/o"
  arm-none-eabi-size "$t/o"
 done
done
python3 - <<'PY' > "$t/times"
import csv
for name in ('sd','usb'):
    def rows(s):return csv.DictReader(open('/mnt/data/Firmware/R279/'+name+s+'.csv'))
    saves=[int(r['span_us']) for r in rows('-save') if r['op']=='save' and r['requested']=='8192']
    for rep in ('1','2'):
        a=[int(r['span_us']) for r in rows('') if r['op']=='cold' and r['requested']=='2048' and r['load']=='1' and r['rep']==rep]
        assert len(a)==128 and len(saves)==192
        print(*a)
        for i in range(32):a[4*i+3]+=saves[i]
        print(*a)
PY
c++ -std=c++17 -I. -Wall -Wextra -Werror -fsanitize=undefined "$t/tail.cpp" -o "$t/tailtest"
"$t/tailtest" < "$t/times"
```

Expected and observed size lines for host and WASM respectively, followed by the Arm table above and these eight replay rows.

```text
ok 16936 16936 184 8
ok 16936 16936 184 4
 522 0
 1538 499
 0 0
 1016 0
 1 0
 6269 5565
 1 0
 6272 5565
```

Rows alternate read-only and mixed, in order SD pass 1, SD pass 2, USB pass 1, USB pass 2. Columns count missing 32-frame stereo PCM16 quanta for 4 and 16 KiB. Start full. Wait for a whole reusable page, round each 2 KiB operation span up to block ticks, then post completion. Every fourth mixed request adds one recorded save span. Count empty ticks without consuming content. This occupancy diagnostic deliberately uses no sample values, assumes immediate service when eligible and does not model card writes concurrent with reads. Different frame width, rounding and page reuse explain differences from R279's continuous PCM24 model. A zero is limited to this finite trace.

## First-pass regressions against v2

From D07/v2 with the same scratch directory. The planner probe targets the revised header by changing its include path only. The other files are unmodified. Keep these clients in scratch storage.

```bash
set -e
base=labs/contract-design/contracts/D07
git show adf282c3026a97a1ea2b32249fbe178174df88d0:$base/reviews/planner-1/client.cpp |
  sed 's|D07/v1/contract.hpp|contract.hpp|' > "$t/planner.cpp"
git show a9c795158e11788e68d697cf3765ef0a34c62714:$base/reviews/runtime-1/client.cpp > "$t/runtime.cpp"
for n in examples.cpp support.hpp; do
  git show c2dc5884894e9d5d255c9b85e4f0d123d8041ccb:$base/consumers/1/$n > "$t/$n"
done
for name in planner runtime examples; do
  c++ -std=c++17 -I. -O2 -Wall -Wextra -Werror -fsanitize=undefined "$t/$name.cpp" -o "$t/client"
  "$t/client"
done
```

Expected and observed on GCC x86-64, all three exit zero without UBSan diagnostics.

```text
tail=3 mono=2152 double=4264 ticket=16
primed=5 nominal=8 wrapped=9 source=200 sink=184 revision=8
last=9 retry=17 sizes=200/200
ok wraps=2 blocks=256 mono=6376 stereo=6376 take=6376 peaks=1192 revision=8
```

With the same Emscripten environment, repeat the consumer check. Expected and observed the same last line except revision=4 on wasm32.

```bash
em++ -std=c++17 -I. -O2 -Wall -Wextra -Werror "$t/examples.cpp" -sENVIRONMENT=node -o "$t/examples.js"
node "$t/examples.js"
```

The independent extension adds a peak-pair sink. Isolation still needs only the D05 chain. The consumer executed two mono wraps plus one block, 256 stereo input blocks, mono capture, overlapping simulated requests, late discard and interrupted staging. The planner and runtime probes confirm partial-page admission and restoration of sink credit. Across these layouts the separate Revision costs one pointer. No physical timing follows from these runs.
