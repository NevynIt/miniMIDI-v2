#include "D03/v1/contract.hpp"
#include <cstdio>
using namespace minimidi;
using namespace minimidi::processing;
#define CHECK(test) do { if (!(test)) { std::printf("failed %d\n",__LINE__); return 1; } } while (false)

using Mono = Job<Synth<1>>;
MINIMIDI_JOB_V1(lead, Mono)
int main() {
    constexpr auto ok = Result::ok;
    constexpr auto sent = Delivery::ok;
    constexpr auto tables = tuned(Pcm{{1024,1024,1024,1024,1024,1024,1024,1024,
        1024,1024,1024,1024,1024,1024,1024,1024,1024,1024,1024,1024,1024,1024,
        1024,1024,1024,1024,1024,1024,1024,1024}});
    Mono lead, silent;
    Instrument binding{&tables,7,0};
    auto bad = lead.prepare({&tables,7,16});
    CHECK(bad==Result::invalid && lead_prepare(&lead,&binding)==0);
    CHECK(silent.prepare({&tables,7,1})==ok);
    Job<LimitVelocity> limit;
    CHECK(limit.prepare({})==ok);
    MidiWindow input{}, events{};
    CHECK(input.append(7,{0x90,60,99},1)==sent);
    CHECK(input.append(7,{0x90,60,88},3)==sent);
    CHECK(input.append(7,{0x80,60,0},4)==sent);
    CHECK(input.append(7,{0xf8,0,0},31)==sent);
    CHECK(limit.pb(0,{&input,&events,63})==ok);
    Pcm a{}, b{};
    MidiAudio ports{&events,&a};
    CHECK(lead_pb(&lead,0,&ports)==0 && silent.pb(0,{&events,&b})==ok);
    CHECK(!a.sample[0] && a.sample[1]==512 && a.sample[31]==512 && !b.sample[31]);
    ByteStream tx;
    Job<ClockLamp> lamp;
    Byte light{};
    CHECK(lamp.prepare({&tx})==ok && lamp.pb(0,{&events})==ok);
    CHECK(lamp.rr()==ok && tx.read(&light,1) && light==1 && lamp.rr()==Result::idle);
    std::printf("invalid=%d attack=%d afterOldOff=%d peer=%d light=%d\n",
        bad==Result::invalid,a.sample[1],a.sample[31],b.sample[31],light);
    events.clear();
    CHECK(events.append(7,{0x90,60,0})==sent && lead.pb(1,ports)==ok);
    CHECK(a.sample[0]==512 && a.sample[1]==256 && !a.sample[2]);
    lead_stop(&lead);
    CHECK(lead.pb(2,ports)==Result::stopped);
    std::printf("release=%d,%d,%d monoBytes=%zu threeBytes=%zu\n",
        a.sample[0],a.sample[1],a.sample[2],sizeof(Mono),sizeof(Job<Synth<3>>));
    // A late fault while rendering directly into a reserved future slot.
    Track<Pcm,4,1> track;
    alignas(64) Pcm cells[4];
    CHECK(track.prepare(cells,1285) && lead.prepare(binding)==ok);
    MidiWindow repeated{}, last{};
    for (unsigned i=0;i<51;++i) CHECK(repeated.append(7,{0x90,60,63})==sent);
    for (Block i=0;i<1285;++i) CHECK(lead.pb(i,{&repeated,&a})==ok);
    CHECK(last.append(7,{0x90,60,63},31)==sent);
    auto dest = track.edit(1);
    CHECK(dest && lead.pb(1285,{&last,dest})==Result::fault);
    CHECK(lead.rr()==Result::stopped);
    auto inspect = track.read(1); // owner diagnostic only, never publish this slot
    CHECK(inspect && inspect->sample[30]==512 && inspect->sample[31]==0);
    std::printf("fault slot frames 30/31=%d/%d stopped=1\n",
                inspect->sample[30],inspect->sample[31]);
    lead.stop();
    lamp.stop(); silent.stop(); limit.stop();
}
