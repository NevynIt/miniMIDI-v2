# D02 timing assessment for D03

**Keep Event.offset.** Use the existing default zero for untimed arrivals. Retain the single ordered representation through scheduling, transformations and rendering. This assessment changes no published pin. The comparison uses [D02 final](../../D02/final/contract.hpp), [D01 geometry](../../D01/final/README.md) and this [D03 processor](contract.hpp).

## Storage

|capacity|timed bytes with count|block-only bytes with count|raw saving|64-byte cells each|
|---|---:|---:|---:|---:|
|48|241|193|48|4|
|51|256|205|51|4|

These are compact layouts before D01 rounding. A live 48-event prefix in today's window still reserves 256 bytes. Even 48 four-byte records fill three cells before the count. Both proposed sizes need padding to satisfy Track. Eight windows still cost 2048 bytes and normal advance still clears 256. Duplex endpoints using those padded windows retain their payload cost. Packed independent scratch could save the raw difference. Three cells with an inline count cap block-only at 47, losing even the 16-triad case. Moving counts outside Track requires separate ownership, clear and history rules. Four cells could instead fit 63 untimed events, increasing worst-case work if admitted.

## Work and musical effect

* Untimed append drops range and monotonicity checks. A fixed source order permits concatenation with capacity checks. A full two-way timed merge compares up to 50 heads for 51 outputs. Record traffic falls from 255 to 204 payload bytes written without offsets. Actual instruction cost depends on alignment and code generation. Select still visits every event. Fanout still shares storage.
* D03 could drain once before the 32-frame loop, saving offset tests. The timed cursor advances once per event with at most 32 unsuccessful frame checks. Voice allocation, release accounting, mixing and 32 frames of DSP remain. A stable list preserves ties and repeated-key identity within a stream. Concatenating a late left attack before an early right release can invert chronology. Even a presorted block loses duration. One-shots can replace an earlier hit before its first sample. CC or choke can affect the entire block.
* HAL arrival order alone supplies no sub-block clock. Batch external MIDI at zero as today. Capture latency, USB/DIN serialization and actual wire scheduling remain adapter questions. For sequenced or timestamped sources, flooring to block start advances by 0–31 frames (up to 646 microseconds at 48 kHz, rounded). Live events already past that boundary need a later offer. D01 still maps absolute blocks and lead. A constant remote lead cannot restore discarded remainders. Delay taps, recordings, MIDI transforms, automation, offline bounce and local/remote replay all need the same timing convention. A side queue or split render ranges introduce extra joins or dispatches and another capacity proof.
* Both Circuit profiles require exact prepared cuts. The 120 BPM sixteenth is 6000 frames, a sixth of that is 1000. At 0, 3000 and 7000 repeated after 12000 the block-only version alternates between exact hits and 24-frame advances (0.5 ms). Lane B remaining held through 24000 cannot mask the error in lane A. A missing flip cuts early too. Pattern boundary 31/32 retains order but expands a one-frame gap to 32. Keep seeded play/skip and source bytes in preparation. The [D02 chain](../../D02/final/README.md) also crosses 95999/96000. Quantization would change the required PCM oracle for both profiles.

## Offline comparison

Save the following as timing.cpp alongside contract.hpp and run `c++ -std=c++17 -O2 -Wall -Wextra -Werror timing.cpp -o timing && ./timing`. The compact records are real objects. Expand them at offset zero solely to isolate timing with the same D03 synth. This compares semantics and layout, without estimating cycles or simulating device transport.

```cpp
#include "contract.hpp"
#include <cstdio>
using namespace minimidi;
using namespace minimidi::processing;
struct Plain { Message message; Byte port; };
template<class T, unsigned N> struct Batch { T data[N]; Byte count; };
template<unsigned N> void layout() {
    constexpr auto a=sizeof(Batch<Event,N>), b=sizeof(Batch<Plain,N>);
    static_assert((a+63)/64==4 && (b+63)/64==4);
    std::printf("%u events %zu -> %zu bytes\n",N,a,b);
}
int main() {
    layout<48>();
    layout<51>();
    Batch<Plain,51> batch{};
    batch.data[0]={{0x90,60,127},1};
    batch.data[1]={{0x80,60,0},1};
    batch.count=2;
    MidiWindow exact{}, flat{};
    for (unsigned i=0;i<batch.count;++i) {
        auto e=batch.data[i];
        if (exact.append(e.port,e.message,i?24:8)!=Delivery::ok ||
            flat.append(e.port,e.message)!=Delivery::ok) return 1;
    }
    static constexpr Tables table=tuned({{
        4096,4096,4096,4096,4096,4096,4096,4096,
        4096,4096,4096,4096,4096,4096,4096,4096}});
    Job<Synth<1>> a,b;
    Pcm x{},y{};
    if (a.prepare({&table,1,0})!=Result::ok || b.prepare({&table,1,0})!=Result::ok ||
        a.pb(0,{&exact,&x})!=Result::ok || b.pb(0,{&flat,&y})!=Result::ok) return 2;
    unsigned nx=0,ny=0;
    for (unsigned i=0;i<32;++i) {
        nx+=x.sample[i]!=0;
        ny+=y.sample[i]!=0;
    }
    std::printf("nonzero %u -> %u frame 8 %d -> %d\n",nx,ny,x.sample[8],y.sample[8]);
    constexpr unsigned hits[]={0,3000,7000,12000,15000,19000,31,32};
    for (auto frame:hits) std::printf("%u -> %u\n",frame,frame/32*32);
    return nx==20 && ny==4 && x.sample[8]==4096 && !y.sample[8] ? 0 : 3;
}
```

Observed on x86-64 with exit zero. The four remaining frames are the release tail.

```text
48 events 241 -> 193 bytes
51 events 256 -> 205 bytes
nonzero 20 -> 4 frame 8 4096 -> 0
0 -> 0
3000 -> 2976
7000 -> 6976
12000 -> 12000
15000 -> 14976
19000 -> 18976
31 -> 0
32 -> 32
```
