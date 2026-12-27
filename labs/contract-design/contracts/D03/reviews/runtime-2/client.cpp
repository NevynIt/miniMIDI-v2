#include "contract.hpp"
#include <cstdio>
using namespace minimidi;
using namespace minimidi::processing;
#define CHECK(x) do { if (!(x)) return __LINE__; } while(false)

int main() {
    static constexpr Tables table=tuned({{8192}});
    Job<Synth<1>> solo;
    static_assert(!solo.work.hasRR && Job<ClockLamp>::work.hasRR);
    const Instrument patch{&table,2,0};
    CHECK(solo.prepare(patch)==Result::ok);
    MidiWindow repeated{}, last{}, empty{};
    for (unsigned i=0;i<51;++i)
        CHECK(repeated.append(2,{0x90,0,63})==Delivery::ok);
    Pcm sink{};
    for (Block b=0;b<1285;++b)
        CHECK(solo.pb(b,{&repeated,&sink})==Result::ok);
    CHECK(last.append(2,{0x90,0,127},7)==Delivery::ok);
    alignas(64) Pcm cells[2];
    Track<Pcm,2,0> bus;
    CHECK(bus.prepare(cells,1285));
    auto out=bus.edit();
    CHECK(out);
    auto result=solo.pb(1285,{&last,out});
    CHECK(result==Result::fault);
    int prefix=out->sample[6];
    discard(*out);
    CHECK(bus.advance(1286));
    auto history=bus.read(-1);
    CHECK(history && history->sample[6]==0);
    std::printf("fault=%u prefix=%d history=%d\n",unsigned(result),prefix,history->sample[6]);
    CHECK(prefix==4096 && solo.rr()==Result::stopped);
    solo.stop();
    CHECK(solo.prepare(patch)==Result::ok);
    CHECK(solo.pb(1286,{&last,&sink})==Result::ok);
    std::printf("restart=%d/%d\n",sink.sample[6],sink.sample[7]);
    CHECK(!sink.sample[6] && sink.sample[7]==8192);
    Job<LimitVelocity> limit;
    CHECK(limit.prepare({})==Result::ok);
    CHECK(limit.pb(0,{&last,&empty,32})==Result::ok && empty.size()==1);
    CHECK(limit.pb(1,{&last,&empty,0})==Result::invalid);
    discard(empty);
    CHECK(empty.size()==0 && last[0].message.b==127);
}
