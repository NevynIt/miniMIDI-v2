#include "D04/v2/contract.hpp"
#include <cstdio>
using namespace minimidi;
using namespace minimidi::calls;
#define CHECK(test) do { if (!(test)) return __LINE__; } while (false)

int main() {
    using S = Status;
    Routes<3> routes;
    CHECK(routes.request(3)==S::invalid && routes.current()==0);
    CHECK(routes.request(2)==S::accepted && routes.boundary()==2);
    constexpr processing::Sample sound[]{2400,1800,1200};
    constexpr unsigned key=1;
    const Clip clips[]={{},{sound,3,0}};
    processing::Kit catalog{clips,2,6};
    Clip reply{};
    CHECK(lookup(catalog,256,reply)==S::invalid && key<catalog.count);
    Loads<2> loads;
    Loads<2>::Ticket a,b,c,x,y,z;
    CHECK(loads.submit(Byte(key),a)==S::accepted && loads.submit(0,b)==S::accepted);
    Byte k{};
    CHECK(loads.start(k,x)==S::ok && k==key && lookup(catalog,k,reply)==S::ok);
    CHECK(loads.finish(x,reply)==S::ok && loads.submit(0,c)==S::busy);
    Clip plan[2]{};
    CHECK(atHit(loads,a,plan[1])==S::ok && plan[1].data==sound);
    CHECK(loads.submit(1,c)==S::accepted);
    Clip scratch=reply;
    CHECK(loads.poll(a,scratch)==S::stale && scratch.data==sound);
    CHECK(atHit(loads,a,scratch)==S::stale && !scratch.data && !scratch.frames);
    CHECK(atHit(loads,b,plan[0])==S::late);
    CHECK(loads.start(k,y)==S::ok && k==0 && loads.fail(y)==S::ok);
    CHECK(loads.poll(b,reply)==S::failed && reply.data==sound);
    CHECK(loads.start(k,z)==S::ok && k==1);
    CHECK(loads.finish(z,{nullptr,3,1})==S::ok);
    scratch=reply;
    CHECK(atHit(loads,c,scratch)==S::invalid && !scratch.frames && !scratch.group);
    CHECK(loads.poll(c,scratch)==S::stale);

    processing::Job<processing::Sampler<1>> drum;
    CHECK(drum.prepare({plan,2,6})==processing::Result::ok);
    MidiWindow hits{};
    CHECK(hits.append(6,{0x90,1,100},29)==Delivery::ok);
    CHECK(hits.append(6,{0x90,0,100},31)==Delivery::ok);
    Pcm pcm{};
    CHECK(drum.pb(0,{&hits,&pcm})==processing::Result::ok);
    CHECK(pcm.sample[29]==2400 && pcm.sample[30]==1800 && pcm.sample[31]==0);
    std::printf("route=%d pool=%zu malformedFrames=%d hit=%d,%d,%d\n",
        routes.current(),sizeof loads,scratch.frames,pcm.sample[29],pcm.sample[30],pcm.sample[31]);
    drum.stop();
}
