#include "contract.hpp"
#include <cstdio>
using namespace minimidi;
using namespace minimidi::processing;
using Duo=Job<Synth<2>>;
MINIMIDI_JOB_V1(duo,Duo)
#define CHECK(x) do { if (!(x)) return __LINE__; } while(false)

int main() {
    Pcm wave{};
    for (auto& x:wave.sample) x=1024;
    const auto tables=tuned(wave);
    const Instrument setup{&tables,3,0};
    Duo lead, other;
    MidiWindow events{}, empty{};
    Pcm a{}, b{};
    MidiAudio ports{&events,&a};
    Process* entry=duo_pb;
    CHECK(entry(&lead,0,&ports)==unsigned(Result::stopped));
    CHECK(duo_prepare(&lead,&setup)==0 && other.prepare(setup)==Result::ok);
    CHECK(events.append(3,{0x90,60,127})==Delivery::ok);
    CHECK(events.append(3,{0x90,64,63})==Delivery::ok);
    CHECK(events.append(3,{0x90,60,31},8)==Delivery::ok);
    CHECK(events.append(3,{0x80,60,0},8)==Delivery::ok);
    CHECK(events.append(3,{0x90,60,0},31)==Delivery::ok);
    CHECK(entry(&lead,0,&ports)==0 && other.pb(0,{&empty,&b})==Result::ok);
    std::printf("chord=%d steal=%d held=%d other=%d bytes=%zu\n",
                a.sample[0],a.sample[8],a.sample[30],b.sample[0],sizeof lead);
    CHECK(a.sample[0]==1536 && a.sample[8]==768 && a.sample[30]==768 && !b.sample[0]);
    CHECK(lead.pb(1,{&empty,&a})==Result::ok && a.sample[0]==512);
    duo_stop(&lead);
    CHECK(lead.prepare(setup)==Result::ok && lead.pb(0,{&empty,&a})==Result::ok);
    CHECK(!a.sample[0]);
    ByteStream tx;
    Job<ClockLamp> lamp;
    Byte bytes[64]{};
    CHECK(tx.write(bytes,64) && lamp.prepare({&tx})==Result::ok);
    CHECK(events.append(3,{0xf8,0,0},31)==Delivery::ok);
    CHECK(lamp.pb(0,{&events})==Result::ok && lamp.rr()==Result::idle);
    CHECK(tx.read(bytes,64) && lamp.rr()==Result::ok && tx.read(bytes,1));
    std::printf("retry=%u reset=%d\n",unsigned(bytes[0]),a.sample[0]);
    CHECK(bytes[0]==1 && lamp.rr()==Result::idle);
}
