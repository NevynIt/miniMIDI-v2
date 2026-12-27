#include "contract.hpp"
#include <cstdio>
using namespace minimidi;
using namespace minimidi::calls;
using namespace minimidi::processing;
#define CHECK(x) do { if (!(x)) return __LINE__; } while(false)

int main() {
    static const Sample tone[]={9000,7000,5000,3000};
    Loads<2> q;
#ifdef __ARM_EABI__
    static_assert(sizeof q==36 && sizeof(Loads<2>::Ticket)==12);
#endif
    Loads<2>::Ticket good,bad,queued,x,y,z;
    Byte key{};
    CHECK(q.submit(0,good)==Status::accepted && q.submit(1,bad)==Status::accepted);
    CHECK(q.start(key,x)==Status::ok && key==0);
    CHECK(q.finish(x,{tone,4,0})==Status::ok);
    CHECK(q.submit(2,queued)==Status::busy);
    Clip plan[2]={{},{tone,4,1}};
    CHECK(atHit(q,good,plan[0])==Status::ok);
    CHECK(q.submit(2,queued)==Status::accepted);
    CHECK(q.start(key,y)==Status::ok && key==1);
    CHECK(q.finish(y,{nullptr,4,1})==Status::ok);
    auto malformed=atHit(q,bad,plan[1]);
    CHECK(malformed==Status::invalid && !plan[1].frames && !plan[1].data && !plan[1].group);
    Clip scratch=plan[0];
    CHECK(atHit(q,bad,scratch)==Status::stale && !scratch.frames);
    CHECK(q.fail(queued)==Status::stale);
    CHECK(q.start(key,z)==Status::ok && key==2 && q.fail(z)==Status::ok);
    CHECK(q.poll(queued,scratch)==Status::failed);
    std::printf("pool=%zu ticket=%zu invalid=%d drained=%u\n",sizeof q,sizeof x,
                malformed==Status::invalid,unsigned(key));
    Job<Sampler<1>> drum;
    CHECK(drum.prepare({plan,2,1})==Result::ok);
    MidiWindow hits{};
    CHECK(hits.append(1,{0x90,0,100},5)==Delivery::ok);
    CHECK(hits.append(1,{0x90,1,100},7)==Delivery::ok);
    Pcm bus{};
    CHECK(drum.pb(0,{&hits,&bus})==Result::ok);
    std::printf("hit=%d tail=%d cut=%d\n",bus.sample[5],bus.sample[6],bus.sample[7]);
    CHECK(bus.sample[5]==9000 && bus.sample[6]==7000 && !bus.sample[7]);
    drum.stop();
}
