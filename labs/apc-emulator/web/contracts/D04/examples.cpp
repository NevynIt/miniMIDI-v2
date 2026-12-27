#define MINIMIDI_EXPORT_TRIM_V1
#include "contract.hpp"
#include <cstdio>
#include <initializer_list>

using namespace minimidi;
using namespace minimidi::calls;
using namespace minimidi::processing;
#define CHECK(test) do { if (!(test)) { std::printf("failure line %d\n",__LINE__); return 1; } } while(false)

int main() {
    // A knob controls the wet path. No new MIDI gesture or scheduled job.
    Trim trim;
    CHECK(trim.get()==0 && trim.set(16384)==Status::ok);
    CHECK(trim.set(-1)==Status::invalid && trim.set(32768)==Status::invalid);
    CHECK(trim.get()==16384);
    CHECK(minimidi_trim_set_v1(nullptr,0)==std::uint32_t(Status::invalid));
    CHECK(minimidi_trim_set_v1(&trim,16384)==0 && trim.get()==16384);

    // Offline synthetic library. Two short transients and one empty slot.
    static constexpr Sample kick[]={8192,4096,-4096,-2048,1024,512,256,128};
    static constexpr Sample rim[]={16384,-8192,4096,-2048};
    static constexpr Clip clips[]={{kick,8,0},{rim,4,0},{}};
    constexpr Kit library{clips,3,1};
    // All three literal keys fit this pinned generation. Never truncate
    // a wider selection to Byte first (256 would alias the kick).
    static_assert(library.count==3);
    Clip first{}, empty{};
    CHECK(lookup(library,0,first)==Status::ok);
    CHECK(lookup(library,256,first)==Status::invalid && first.data==kick);
    CHECK(lookup(library,3,first)==Status::invalid && first.data==kick);
    CHECK(lookup(library,2,empty)==Status::absent && !empty.frames);

    // Tracks and Rhythm use distinct prepared ports with the same API.
    for (Byte port:{Byte(2),Byte(3)}) {
        Routes<2> routes;
        CHECK(routes.request(2)==Status::invalid && routes.request(0)==Status::ok);
        Loads<2> loads, other;
        Loads<2>::Ticket a,b,x,y,extra;
        Byte key=99;
        CHECK(loads.start(key,x)==Status::idle && key==99);
        CHECK(loads.submit(0,a)==Status::accepted);
        CHECK(loads.submit(1,b)==Status::accepted);
        const auto pressure=loads.submit(2,extra);
        CHECK(pressure==Status::busy);
        CHECK(other.poll(a,first)==Status::stale && first.data==kick);
        CHECK(loads.finish(a,first)==Status::stale);
        CHECK(loads.start(key,x)==Status::ok && key==0);
        CHECK(loads.start(key,y)==Status::ok && key==1);

        // A simulated external loader finishes the rim first.
        Clip reply{}, ready{}, missed{};
        CHECK(lookup(library,key,reply)==Status::ok);
        CHECK(loads.finish(y,reply)==Status::ok && loads.fail(y)==Status::stale);
        CHECK(loads.submit(2,extra)==Status::busy); // unread result
        CHECK(atHit(loads,b,ready)==Status::ok && ready.data==rim);
        CHECK(atHit(loads,a,missed)==Status::late && !missed.data);
        CHECK(loads.poll(a,ready)==Status::pending && ready.data==rim);
        Clip rejected=ready; // separate scratch, deliberately prefilled
        CHECK(atHit(loads,b,rejected)==Status::stale && !rejected.data && !rejected.frames);

        // Pin an immutable snapshot before the first block. The late hit
        // and the intentional gap both replace the previous head with silence.
        const Clip plan[]={first,ready,empty,missed};
        Job<Sampler<1>> drum;
        Job<Gain<>> gain;
        CHECK(drum.prepare({plan,4,port})==Result::ok && gain.prepare({})==Result::ok);
        MidiWindow hits{};
        CHECK(hits.append(port,{0x90,0,96})==Delivery::ok);
        CHECK(hits.append(port,{0x90,1,96},2)==Delivery::ok);
        CHECK(hits.append(port,{0x80,0,0},3)==Delivery::ok); // stale off
        CHECK(hits.append(port,{0x90,2,96},4)==Delivery::ok);
        CHECK(hits.append(port,{0x90,0,96},6)==Delivery::ok);
        CHECK(hits.append(port,{0x90,3,96},8)==Delivery::ok);
        Pcm dry{}, wet{};
        const Pcm* paths[]={&dry,&wet};
        const auto dryPath=routes.boundary();
        CHECK(dryPath==0);
        CHECK(drum.pb(0,{&hits,&dry})==Result::ok);
        // Dry is the only consumer this block. Gain is stateless.
        CHECK(routes.request(1)==Status::accepted && routes.request(0)==Status::busy);
        const Sample dryRim=paths[dryPath]->sample[2];
        CHECK(routes.current()==dryPath && dryRim==16384);
        CHECK(dry.sample[3]==-8192 && dry.sample[4]==0 && dry.sample[6]==8192 && !dry.sample[8]);

        // A late completion can be drained but cannot change the plan.
        CHECK(loads.finish(x,first)==Status::ok);
        Clip drained{};
        CHECK(loads.poll(a,drained)==Status::ok && drained.data==kick);
        CHECK(loads.submit(2,extra)==Status::accepted);
        CHECK(loads.finish(x,first)==Status::stale && loads.poll(a,drained)==Status::stale);
        CHECK(loads.start(key,x)==Status::ok && key==2 && loads.fail(x)==Status::ok);
        CHECK(loads.poll(extra,drained)==Status::failed && drained.data==kick);

        // An invalid terminal descriptor consumes its slot without exposing PCM.
        CHECK(loads.submit(0,extra)==Status::accepted);
        CHECK(loads.start(key,x)==Status::ok && loads.finish(x,{nullptr,1,0})==Status::ok);
        Clip invalid=first;
        CHECK(atHit(loads,extra,invalid)==Status::invalid && !invalid.data && !invalid.frames);
        CHECK(loads.poll(extra,drained)==Status::stale);

        const auto path=routes.boundary();
        CHECK(path==1 && drum.pb(1,{&hits,&dry})==Result::ok);
        CHECK(gain.pb(1,{&dry,&wet,trim.get()})==Result::ok);
        const auto& bus=*paths[path];
        CHECK(bus.sample[2]==8192 && bus.sample[3]==-4096 && !bus.sample[8]);
        Packed24 wire{};
        pack(bus,wire);
        CHECK(!wire.bytes[6] && !wire.bytes[7] && wire.bytes[8]==32);
        CHECK(!wire.bytes[9] && !wire.bytes[10] && wire.bytes[11]==240);
        std::printf("%s dry %d wet %d off %d absent %d late %d busy %d\n",
            port==2?"Tracks":"Rhythm",dryRim,bus.sample[2],bus.sample[3],
            bus.sample[4],bus.sample[8],pressure==Status::busy);
        drum.stop();
        gain.stop();
    }
    // A receive reserves a future block. Simulate a refused launch with
    // no worker access. Queue retirement alone cannot publish this block.
    using Audio=Track<Pcm,4,1>;
    using Receive=Audio::Transfer<Pcm>;
    using Transfers=Queue<Receive,unsigned,1>;
    alignas(64) Pcm cells[4]{};
    Audio audio;
    CHECK(audio.prepare(cells));
    auto* future=audio.edit(1);
    CHECK(future);
    future->sample[2]=8192;
    auto reservation=audio.receive(1);
    CHECK(reservation.data);
    Transfers transfers;
    Transfers::Ticket owner,echo;
    CHECK(transfers.submit(reservation,owner)==Status::accepted);
    CHECK(transfers.fail(owner)==Status::stale); // still queued
    Receive dispatch{};
    CHECK(transfers.start(dispatch,echo)==Status::ok && dispatch.data==reservation.data);
    CHECK(transfers.fail(echo)==Status::ok);
    unsigned bytes=96;
    CHECK(transfers.poll(owner,bytes)==Status::failed && bytes==96);
    const bool hidden=audio.read(1)==nullptr;
    CHECK(hidden && audio.complete(dispatch.ticket,false));
    CHECK(audio.advance(1));
    const auto* retired=audio.read();
    CHECK(retired);
    for (auto sample:retired->sample) CHECK(sample==0);
    std::printf("refused hidden %d retired %d\n",hidden,retired->sample[2]);
    std::printf("queue %zu ticket %zu clip %zu packed %zu\n",
        sizeof(Loads<2>),sizeof(Loads<2>::Ticket),sizeof(Clip),sizeof(Packed24));
}
