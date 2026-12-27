#include "contract.hpp"
#include <cstdio>
using namespace minimidi;
using namespace minimidi::calls;
using namespace minimidi::processing;
#define CHECK(x) do { if (!(x)) return __LINE__; } while(false)

int main() {
    static const Sample snare[]={-12000,6000};
    Loads<2> loads;
    Loads<2>::Ticket a,b,x,y,next;
    CHECK(loads.submit(7,a)==Status::accepted && loads.submit(8,b)==Status::accepted);
    CHECK(loads.submit(9,next)==Status::busy);
    Byte first{},second{};
    CHECK(loads.start(first,x)==Status::ok && first==7);
    CHECK(loads.start(second,y)==Status::ok && second==8);
    CHECK(loads.finish(y,{snare,2,0})==Status::ok);
    Clip bank[2]={{snare,2,0},{}};
    auto missed=atHit(loads,a,bank[0]);
    CHECK(missed==Status::late && !bank[0].frames && !bank[0].data);
    CHECK(atHit(loads,b,bank[1])==Status::ok);
    CHECK(loads.submit(9,next)==Status::accepted);
    CHECK(loads.finish(y,{})==Status::stale);
    CHECK(loads.finish(x,{snare,2,0})==Status::ok);
    Clip later{};
    CHECK(loads.poll(a,later)==Status::ok && later.data==snare);
    CHECK(loads.start(first,x)==Status::ok && first==9);
    CHECK(loads.finish(x,{})==Status::ok && atHit(loads,next,later)==Status::absent);
    std::printf("late=%d absent=%d pool=%zu ticket=%zu\n",missed==Status::late,
                !later.frames,sizeof loads,sizeof a);

    Job<Sampler<1>> drums;
    CHECK(drums.prepare({bank,2,4})==Result::ok);
    MidiWindow hits{};
    CHECK(hits.append(4,{0x90,0,90},2)==Delivery::ok);
    CHECK(hits.append(4,{0x90,1,90},9)==Delivery::ok);
    Pcm bus{};
    CHECK(drums.pb(0,{&hits,&bus})==Result::ok);
    Trim trim;
    CHECK(trim.set(16384)==Status::ok && trim.set(-1)==Status::invalid);
    Job<Gain<>> gain;
    CHECK(gain.prepare({})==Result::ok && gain.pb(0,{&bus,&bus,trim.get()})==Result::ok);
    Packed24 packed{};
    pack(bus,packed);
    std::printf("hits=%d/%d/%d packed=%02x%02x%02x\n",bus.sample[2],bus.sample[9],
                bus.sample[10],unsigned(packed.bytes[27]),unsigned(packed.bytes[28]),unsigned(packed.bytes[29]));
    CHECK(bus.sample[2]==0 && bus.sample[9]==-6000 && bus.sample[10]==3000);
    CHECK(!packed.bytes[27] && packed.bytes[28]==0x90 && packed.bytes[29]==0xe8);
    drums.stop();
    gain.stop();
}
