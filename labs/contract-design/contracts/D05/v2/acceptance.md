# D05 · Five acceptance tests

## 1. Independent extension

A padded nine-column monochrome inspection strip crosses a byte boundary. The owner marks its last column, rejects an out-of-range write, rejects a seven-byte completion for the eight-byte image and resubmits successfully. No panel protocol or scheduler is implemented. Save this conformance translation unit as check.cpp in an empty scratch directory.

```cpp
#include "contract.hpp"
using namespace minimidi;
using namespace minimidi::hal;
using S=calls::Status;
using Tile=Pixels<9,2,Format::mono,4>;
constexpr calls::Bound<&Input::submit> offer{7,calls::Path::service,1,20};
constexpr calls::Bound<&Output::submit> send{7,calls::Path::service,1,18};
template<auto F>
constexpr bool fits(calls::Bound<F> b,unsigned bytes,unsigned space) {
    return bytes<=space && b.fits(7,calls::Path::service,1,20);
}
static_assert(fits(offer,2048,2048) && fits(send,sizeof(Tile),8));
static_assert(!fits(offer,2048,2047) && !fits(send,sizeof(Tile),7));
static_assert(!offer.fits(7,calls::Path::block,1,20));
extern "C" bool mark(Tile* t,unsigned x) { return t->put(x,1,1,0,0); }
#ifdef RANGE
extern "C" unsigned submit(Input* lane,Input::Ticket* t) {
    return unsigned(lane->submit(0,2048,*t));
}
unsigned char laneBytes[sizeof(Input)];
unsigned char ticketBytes[sizeof(Input::Ticket)];
#endif
#ifndef OBJECT
#include "../../D02/final/contract.hpp"
#include <cassert>
#include <cstdio>
int main() {
    Tile tile{};
    assert(mark(&tile,8) && !mark(&tile,9) && tile.bytes[5]==128);
    Output panel(tile.bytes,sizeof tile.bytes);
    Output::Ticket p,e;
    Output::Request r{};
    Output::Ready sent{};
    assert(panel.submit(0,8,p)==S::accepted && panel.start(r,e)==S::ok);
    assert(r.data==tile.bytes && r.data[5]==128 && r.bytes==8);
    assert(panel.finish(e,7)==S::ok && panel.poll(p,sent)==S::failed && !sent.data);
    assert(panel.submit(0,8,p)==S::accepted && panel.start(r,e)==S::ok);
    assert(panel.finish(e,8)==S::ok && panel.poll(p,sent)==S::ok && sent.bytes==8);
    Pixels<1,1,Format::rgb565> a{};
    Pixels<1,1,Format::rgb> b{};
    assert(a.put(0,0,255,0,0) && a.bytes[1]==248);
    assert(b.put(0,0,1,2,3) && b.bytes[2]==3);

    Byte page[2048]{};
    Input in(page,4096);
    Input::Ticket owner,echo;
    Input::Request d{};
    Input::Ready ready{};
    assert(in.submit(UINT64_MAX,2,owner)==S::invalid);
    assert(in.submit(0,UINT64_MAX,owner)==S::invalid);
    assert(in.submit(2048,2048,owner)==S::accepted);
    assert(in.submit(0,1,owner)==S::busy && in.start(d,echo)==S::ok);
    assert(d.data==page && d.offset==2048 && d.bytes==2048);
    assert(in.poll(owner,ready)==S::pending && !ready.data);

    Track<Pcm,4,1> audio;
    alignas(64) Pcm cells[4]{};
    assert(audio.prepare(cells));
    auto tx=audio.borrow(0);
    Endpoint<MidiWindow> midi(1);
    auto session=midi.attach();
    auto* ports=midi.access(session);
    assert(ports && ports->rx.append(1,{0xf8,0,0})==Delivery::ok);
    assert(tx.data && audio.advance(1) && audio.complete(tx.ticket,true));
    ports->rx.clear();
    assert(midi.detach(session) && !midi.access(session));
    d.data[2047]=73; // other bytes already initialized, device access ends here
    assert(in.finish(echo,2048)==S::ok && in.submit(0,1,owner)==S::busy);
    assert(in.poll(owner,ready)==S::ok && ready.bytes==2048 && ready.data[2047]==73);
    auto old=echo;
    assert(in.submit(0,1,owner)==S::accepted && in.start(d,echo)==S::ok);
    assert(in.finish(old,1)==S::stale && in.fail(echo)==S::ok);
    assert(in.poll(owner,ready)==S::failed && !ready.data && !ready.bytes);
    std::int16_t samples[2]{};
    Lane<std::int16_t> pcm(samples,4);
    Lane<std::int16_t>::Ticket pt;
    assert(pcm.submit(1,2,pt)==S::invalid && pcm.submit(0,3,pt)==S::invalid);
    Controls<3> c;
    assert(c.append(Kind::touch,301,65535,4,2)==S::ok);
    assert(c.append(Kind::axis,2,-1,4)==S::invalid);
    assert(c.append(Kind::delta,2,-1,3)==S::invalid);
    assert(c.append(Kind::delta,2,-1,4)==S::ok);
    assert(c.append(Kind::lift,301,0,31)==S::ok && c[1].x==-1);
    assert(c.append(Kind::gate,0,1,31)==S::busy && c.size()==3);
    c.clear();
    assert(c.append(Kind::axis,1,32768)==S::ok);
    assert(c.append(Kind::gate,0,1,31)==S::ok);
    assert(c.append(Kind::gate,0,0,31)==S::ok && c[2].x==0);
    auto rx=audio.receive(1);
    assert(rx.data && !audio.read(1) && audio.complete(rx.ticket,false));
    assert(audio.read(1) && !audio.read(1)->sample[0]);
    ByteStream serial;
    assert(serial.write(page,64) && !serial.write(page,1) && serial.read(page,64));
    std::printf("ok tile=%zu lane=%zu ticket=%zu controls=%zu\n",
                sizeof tile,sizeof in,sizeof owner,sizeof c);
}
#endif
```

## 2. Remove examples

From D05/v2 set t to the absolute scratch path. See [dependency layout](README.md) for D01, D04R and optional D02. The first compilation needs only D01 and D04R. Run with GCC 12.2, Arm GNU 12.2.1, Emscripten 3.1.64 and Node. The two final compilations must fail.

```bash
set -e
flags="-std=c++17 -Wall -Wextra -Werror -Os -I."
echo '#include "contract.hpp"' | c++ $flags -x c++ -fsyntax-only -
c++ $flags -fsanitize=undefined "$t/check.cpp" -o "$t/check"
"$t/check"
source /opt/emsdk/emsdk_env.sh >/dev/null 2>&1
em++ $flags "$t/check.cpp" -sENVIRONMENT=node -o "$t/check.js"
node "$t/check.js"
for cpu in cortex-m0plus cortex-m33; do
 for extra in '' -DRANGE; do
  arm-none-eabi-g++ $flags -DOBJECT $extra -mcpu=$cpu -mthumb -fno-exceptions -fno-rtti -c "$t/check.cpp" -o "$t/o"
  arm-none-eabi-size "$t/o"
  arm-none-eabi-nm -SC "$t/o"
 done
done
for decl in 'Controls<0> bad;' 'Pixels<9,2,Format::mono,1> bad;'; do
 if printf '#include "contract.hpp"\nusing namespace minimidi::hal;\n%s\n' "$decl" |
    c++ $flags -x c++ -fsyntax-only -; then exit 1; fi
done
```

Expected and observed, host with UBSan then WASM

```text
ok tile=8 lane=56 ticket=16 controls=40
ok tile=8 lane=56 ticket=12 controls=40
```

The header compiled silently. Both programs exited zero. GCC rejected zero control capacity and undersized mono stride at compile time.

## 3. Coverage

The [inventory matrix](../v1/analysis.md) covers 57 units, 90 capabilities and all five families. The probe exercises every required worked shape. One 2 KiB range remains pending across MIDI arrival and audio advance. One start supplies the entire descriptor. The marker write represents a completed initialized buffer. No DMA throughput claim. Busy preserves the original length and ticket. An obsolete completion cannot publish into a later request. Removal after dispatch produces no usable bytes. Additional checks cover invalid wide ranges, PCM alignment, stream pressure, failed receive retirement, tie order, control saturation and three pixel encodings. Circuit behavior remains an integration obligation.

## 4. Planner uniformity

The same fits predicate accepts an input page and output tile at their exact local byte budgets, rejects a one-byte deficit on each and disallows this service-only input from PB. The D04R values 20 and 18 are synthetic arithmetic fixtures. They establish no device timing. The complete admission rule in analysis includes transfer residence, simultaneous resource use and mandatory deadlines.

## 5. Unused cost

Arm relocatable sizes in bytes at -Os, data zero throughout

| Target | Mark only text/BSS | Add submission and size markers text/BSS |
|---|---|---|
| M0+ | 32/0 | 122/68 |
| M33 | 30/0 | 120/68 |

The mark symbol stays 32 or 30 bytes. No lane, queue, control array or planner symbol occurs in the minimal object. The specialized submit body adds 90 text bytes. The two BSS arrays measure a 56-byte lane and 12-byte ticket on each target. Add another echo, descriptor, actual buffers, service and retirement code, stack and synchronization separately. The marker arrays are measurement aids. Object sizes cannot qualify hardware or price a whole backend.

## Revision 2 · startup and independent replays

Run after the commands above in D05/v2 with a fresh scratch tree. The planner fixture keeps its original include spelling. Its scratch v1 path contains this revision's header. Install D02 only after checking isolation.

```bash
root=labs/contract-design/contracts
plan=6cbf13576df7496e4f36f2cb046033f7aadba191
runtime=a7dd7bb026bcdae60b060b397d7624f936b2baf3
consumer=1714c1f0ca4893eab4123cc124099b2d4e54e8d0
out="$t/D05/v1"
mkdir -p "$out" "$t/D01/final" "$t/D04R/final" "$t/D02/final"
cp contract.hpp "$out/"
git show "1849d20afadfa6b5a44754b4488567036c44d024:$root/D01/final/contract.hpp" >"$t/D01/final/contract.hpp"
git show "921ae0ce9ee519f2e130042d43241aa90c8d2fc8:$root/D04R/final/contract.hpp" >"$t/D04R/final/contract.hpp"
git show "$plan:$root/D05/reviews/planner-1/client.cpp" >"$out/plan.cpp"
git show "$runtime:$root/D05/reviews/runtime-1/client.cpp" >"$out/run.cpp"
flags="-std=c++17 -Wall -Wextra -Werror -I$t"
echo '#include <D05/v1/contract.hpp>' | c++ $flags -x c++ -fsyntax-only -
for option in -DDIRECT ''; do
 c++ $flags -Os -DOBJECT $option -c "$out/plan.cpp" -o "$t/plan.o"
 size -A "$t/plan.o"
done
for option in '' -DRANGE; do
 arm-none-eabi-g++ $flags -mcpu=cortex-m0plus -mthumb -Os -DOBJECT $option -c "$out/run.cpp" -o "$t/run.o"
 arm-none-eabi-size "$t/run.o"
 arm-none-eabi-nm -SC "$t/run.o"
done
git show "29dfd601b3bfb0fe36403539b1da50f6165921b1:$root/D02/final/contract.hpp" >"$t/D02/final/contract.hpp"
for file in examples.cpp support.hpp; do
 git show "$consumer:$root/D05/consumers/1/$file" >"$out/$file"
done
for n in plan run examples; do
 opt=
 if [ "$n" = run ]; then opt=-DRANGE; fi
 c++ $flags -O2 -fsanitize=undefined -fno-sanitize-recover=all $opt "$out/$n.cpp" -o "$t/$n"
 "$t/$n"
 em++ $flags -O2 $opt "$out/$n.cpp" -sENVIRONMENT=node -o "$t/$n.js"
 node "$t/$n.js"
done
```

Expected and observed in pairs, host with UBSan then WASM, assertions enabled

```text
tile=16 range=2048 last=72 edges=2 lane=56 ticket=16 controls=28
tile=16 range=2048 last=72 edges=2 lane=56 ticket=12 controls=28
tile=128 bytes=2048 last=1023 lane=56 ticket=16
tile=128 bytes=2048 last=1023 lane=56 ticket=12
ok range=2048 audio=600 pulse=9 lane=56 tile=10 controls=16/28
ok range=2048 audio=600 pulse=9 lane=56 tile=10 controls=16/28
```

Unlike the earlier size markers, both enabled reviewer objects construct a global lane. On x86-64 the planner comparison grew .text from 31 to 154 and .bss from 16 to 80 bytes, with 64 bytes of .text.startup and 8 of .init_array. Cortex-M0+ runtime objects measured text/data/BSS 48/0/8 and 232/4/2112. The enabled object contains a 52-byte initializer and an unresolved memset. The 40-byte mark body is unchanged. Check startup and linked helper placement before deploying. The simulated fills establish logical transitions only. [Responses](responses.md) distinguish per-binding, startup and transfer costs.
