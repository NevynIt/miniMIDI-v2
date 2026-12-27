#define MINIMIDI_EXPORT_TRIM_V1
#include "D04/v1/contract.hpp"
#include <cstdio>
using namespace minimidi;
using namespace minimidi::calls;
#define CHECK(x) do { if (!(x)) return __LINE__; } while (false)

int main() {
    using S = Status;
    Routes<2> route;
    CHECK(route.request(2)==S::invalid && route.current()==0);
    CHECK(route.request(1)==S::accepted && route.request(0)==S::busy);
    CHECK(!route.current() && route.boundary()==1);
    Trim trim;
    CHECK(minimidi_trim_set_v1(&trim,16384)==0);
    CHECK(trim.set(32768)==S::invalid && trim.get()==16384);

    Loads<2> loads;
    Loads<2>::Ticket a,b,x,y;
    CHECK(loads.submit(0,a)==S::accepted && loads.submit(1,b)==S::accepted);
    Byte first=9, second=9;
    CHECK(loads.start(first,x)==S::ok && loads.start(second,y)==S::ok);
    CHECK(first==0 && second==1);
    processing::Sample hit[]{-2000,800};
    CHECK(loads.finish(y,{hit,2,0})==S::ok);
    Loads<2>::Ticket retry;
    bool full=loads.submit(2,retry)==S::busy;
    Clip bank[2]{};
    CHECK(full && atHit(loads,b,bank[1])==S::ok);
    bool late=atHit(loads,a,bank[0])==S::late;
    CHECK(late && !bank[0].frames && loads.submit(2,retry)==S::accepted);
    CHECK(loads.fail(y)==S::stale);
    CHECK(loads.finish(x,{})==S::ok);
    Clip drained{};
    CHECK(loads.poll(a,drained)==S::ok);
    CHECK(loads.start(first,x)==S::ok && first==2 && loads.finish(x,{})==S::ok);
    CHECK(atHit(loads,retry,drained)==S::absent);

    processing::Kit kit{bank,2,7};
    Clip verified{};
    CHECK(lookup(kit,1,verified)==S::ok && verified.data==hit);
    processing::Job<processing::Sampler<1>> sampler;
    processing::Job<processing::Gain<>> gain;
    CHECK(sampler.prepare(kit)==processing::Result::ok && gain.prepare({})==processing::Result::ok);
    MidiWindow events{};
    CHECK(events.append(7,{0x90,1,127},30)==Delivery::ok);
    CHECK(events.append(7,{0x90,0,127},31)==Delivery::ok);
    Pcm pcm{};
    CHECK(sampler.pb(0,{&events,&pcm})==processing::Result::ok);
    CHECK(gain.pb(0,{&pcm,&pcm,trim.get()})==processing::Result::ok);
    Packed24 packed{};
    pack(pcm,packed);
    CHECK(pcm.sample[30]==-1000 && !pcm.sample[31]);
    CHECK(!packed.bytes[90] && packed.bytes[91]==24 && packed.bytes[92]==252);
    std::printf("route=%d full=%d late=%d tail=%d/%d packed=%d,%d,%d\n",
        route.current(),full,late,pcm.sample[30],pcm.sample[31],
        packed.bytes[90],packed.bytes[91],packed.bytes[92]);
    // External launch refused. No worker has touched the reserved PCM.
    using Ring = Track<Pcm,4,1>;
    using Transfers = Queue<Ring::Transfer<Pcm>,unsigned,1>;
    Ring ring;
    alignas(64) Pcm cells[4];
    CHECK(ring.prepare(cells));
    ring.edit(1)->sample[0]=400;
    auto reservation=ring.receive(1);
    Transfers jobs;
    Transfers::Ticket owner,echo;
    CHECK(reservation.data && jobs.submit(reservation,owner)==S::accepted);
    Ring::Transfer<Pcm> dispatch{};
    CHECK(jobs.start(dispatch,echo)==S::ok && dispatch.data==reservation.data);
    CHECK(jobs.fail(echo)==S::ok);
    unsigned bytes=99;
    CHECK(jobs.poll(owner,bytes)==S::failed && bytes==99);
    bool hidden=!ring.read(1);
    CHECK(hidden && ring.complete(dispatch.ticket,false));
    CHECK(ring.advance(1) && ring.read()->sample[0]==0);
    std::printf("failedReply=%u hidden=%d retired=%d\n",bytes,hidden,ring.read()->sample[0]);
    sampler.stop();
    gain.stop();
}
