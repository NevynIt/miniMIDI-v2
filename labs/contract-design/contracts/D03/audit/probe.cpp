// D03 shape probes. Fixture processors only. Default build uses only the approved D03 chain.
#include "../final/contract.hpp"
#include <cstdio>
#ifdef VM_LIMIT
#include "vm.h"
extern "C" const program266 gate;
#endif
using namespace minimidi;
using namespace minimidi::processing;
#define CHECK(x) do { if (!(x)) { std::printf("failure line %d\n",__LINE__); return 1; } } while(false)

struct Source {
    struct Setup { Sample pulse; };
    struct Ports { Pcm* out; };
    static constexpr Work work{0,0,1,0,0,false};
    static bool valid(Setup) noexcept { return true; }
    Result process(Setup s,Block,Ports p) noexcept {
        if (!p.out) return Result::invalid;
        *p.out={};
        p.out->sample[5]=s.pulse;
        return Result::ok;
    }
};

struct Sink {
    struct Setup { Sample* peak; };
    struct Ports { const Pcm* in; };
    static constexpr Work work{0,1,0,0,0,false};
    static bool valid(Setup s) noexcept { return s.peak; }
    Result process(Setup s,Block,Ports p) noexcept {
        if (!p.in) return Result::invalid;
        Sample high=0;
        for (auto v:p.in->sample) if (v>high) high=v;
        *s.peak=high;
        return Result::ok;
    }
};

// A prepared external history remains owned by the instance. The owner
// initializes it before prepare. Only a pointer goes through Setup.
struct History {
    struct Setup { Pcm (*ring)[256]; };
    struct Ports { const Pcm* in; Pcm* out; };
    static constexpr Work work{0,1,1,0,0,false};
    Byte head=0;
    static bool valid(Setup s) noexcept { return s.ring; }
    Result process(Setup s,Block,Ports p) noexcept {
        if (!p.in || !p.out || p.in==p.out) return Result::invalid;
        auto& cell=(*s.ring)[head++];
        *p.out=cell;
        cell=*p.in;
        return Result::ok;
    }
};

// A bounded mixed extension with native entry. Reject the whole request
// before mutation when the output cannot hold the extra metering event.
struct Mixed {
    struct Setup { Byte level; };
    struct Ports { const MidiWindow* midi; const Pcm* in; MidiWindow* echo; Pcm* out; };
    static constexpr Work work{0,1,1,1,1,false};
    static bool valid(Setup s) noexcept { return s.level<=127; }
    Result process(Setup s,Block,Ports p) noexcept {
        if (!p.midi || !p.in || !p.echo || !p.out || p.echo==p.midi ||
            !p.midi->room()) return Result::invalid;
        *p.echo=*p.midi;
        if (p.echo->append(1,{0xb0,74,s.level},31)!=Delivery::ok) return Result::fault;
        for (Count i=0;i<32;++i) p.out->sample[i]=Fixed16::scale(p.in->sample[i],16384);
        return Result::ok;
    }
};
using Extension=Job<Mixed>;
MINIMIDI_JOB_V1(extension,Extension)

// Model one bounded mailbox step. No VM, socket or Lua runtime linked.
// A background-only provider has no scheduled PB call.
struct Background {
    struct Setup { ByteStream* messages; Byte* last; };
    struct Ports {};
    static constexpr Work work{0,0,0,0,0,true};
    static bool valid(Setup s) noexcept { return s.messages && s.last; }
#ifndef OMIT_PB
    Result process(Setup,Block,Ports) noexcept { return Result::invalid; }
#endif
    Result step(Setup s) noexcept {
        return s.messages->read(s.last,1) ? Result::ok : Result::idle;
    }
};

#ifdef EXPORT_SERVICE
MINIMIDI_JOB_V1(service_only,Job<Background>)
#endif

// A portless continuity check reports progress during service. A gap
// faults the job before the next report. No block views are retained.
struct Continuity {
    struct Setup { Block* report; };
    struct Ports {};
    static constexpr Work work{0,0,0,0,0,true};
    Block next=0;
    bool seen=false;
    static bool valid(Setup s) noexcept { return s.report; }
    Result process(Setup,Block b,Ports) noexcept {
        if (seen && b!=next) return Result::fault;
        next=b+1;
        seen=true;
        return Result::ok;
    }
    Result step(Setup s) noexcept {
        if (!seen) return Result::idle;
        *s.report=next-1;
        return Result::ok;
    }
};

// Only the shape dimension of an offline admission test. Costs, schema
// and actual entry selection are separate inputs to the real plan.
template<class J>
constexpr bool fits(unsigned in,unsigned out,unsigned eventBudget) {
    constexpr auto w=J::work;
    return w.rate==48000 && w.audioIn<=in && w.audioOut<=out &&
           w.maxEvents()<=eventBudget;
}
static_assert(fits<Job<Source>>(0,1,0) && fits<Job<Sink>>(1,0,0));
static_assert(fits<Extension>(1,1,51) && !fits<Extension>(1,1,50));
static_assert(!fits<Job<Source>>(1,0,0));
constexpr bool equalWork(Work a,Work b) {
    return a.voices==b.voices && a.audioIn==b.audioIn && a.audioOut==b.audioOut &&
           a.midiIn==b.midiIn && a.midiOut==b.midiOut &&
           a.hasRR==b.hasRR && a.rate==b.rate;
}
static_assert(equalWork(Background::work,Continuity::work));
static_assert(equalWork(Gain<>::work,History::work));

int main() {
#ifdef VM_LIMIT
    // Compare the old engine's acceptance with D02. No translation layer.
    vm266 vm{};
    fw_midi input[5]{};
    MidiWindow window{};
    for (auto& m:input) {
        m={0x90,60,127};
        CHECK(window.append(1,{m.status,m.a,m.b})==Delivery::ok);
    }
    fw_block block{{0,48000,32},input,4};
    Pcm signal{{12000}},output{};
    CHECK(run266(&gate,&vm,&block,signal.sample,output.sample) && vm.count==4);
    block.count=window.size();
    CHECK(block.count==5 && !run266(&gate,&vm,&block,signal.sample,output.sample));
    std::printf("VM accepted 4 rejected %u\n",unsigned(block.count));
#endif
    Job<Source> src;
    Job<Sink> meter;
    Pcm a{},b{},z{};
    Sample peak=0;
    CHECK(src.prepare({12000})==Result::ok && src.pb(0,{&a})==Result::ok);
    CHECK(meter.prepare({&peak})==Result::ok);
    Extension ext;
    Mixed::Setup setup{88};
    MidiWindow events{},echo{};
    CHECK(events.append(1,{0x90,60,100},5)==Delivery::ok);
    Mixed::Ports ports{&events,&a,&echo,&b};
    Process* native=extension_pb;
    CHECK(!extension_prepare(&ext,&setup) && !native(&ext,0,&ports));
    CHECK(echo.size()==2 && echo[0].offset==5 && echo[1].offset==31 && echo[1].message.b==88);
    CHECK(meter.pb(0,{&b})==Result::ok && peak==6000);
    for (unsigned i=1;i<MidiWindow::capacity;++i)
        CHECK(events.append(1,{0xf8,0,0},6)==Delivery::ok);
    CHECK(native(&ext,1,&ports)==unsigned(Result::invalid) && echo.size()==2);
    discard(echo);
    discard(b);
    extension_stop(&ext);
    meter.stop();
    src.stop();

    static Pcm storage[256]{};
    Job<History> delay;
    static_assert(sizeof(delay)<sizeof(storage));
    CHECK(delay.prepare({nullptr})==Result::invalid);
    CHECK(delay.prepare({&storage})==Result::ok);
    CHECK(delay.pb(0,{&a,&b})==Result::ok && !b.sample[5]);
    for (unsigned i=1;i<=256;++i) CHECK(delay.pb(i,{&z,&b})==Result::ok);
    CHECK(b.sample[5]==12000);
    delay.stop();

    Block report=0;
    Job<Continuity> monitor;
    CHECK(monitor.prepare({nullptr})==Result::invalid);
    CHECK(monitor.prepare({&report})==Result::ok && monitor.rr()==Result::idle);
    CHECK(monitor.pb(40,{})==Result::ok && monitor.pb(41,{})==Result::ok);
    CHECK(monitor.rr()==Result::ok && report==41);
    CHECK(monitor.pb(43,{})==Result::fault && monitor.rr()==Result::stopped);
    monitor.stop();
    CHECK(monitor.prepare({&report})==Result::ok && monitor.pb(100,{})==Result::ok);
    CHECK(monitor.rr()==Result::ok && report==100);
    monitor.stop();

    Job<Background> service;
    ByteStream inbox{};
    Byte value=0,send=73;
    CHECK(service.prepare({&inbox,&value})==Result::ok && service.rr()==Result::idle);
#ifndef OMIT_PB
    CHECK(service.pb(40,{})==Result::invalid); // intentionally wrong entry
#endif
    CHECK(inbox.write(&send,1) && service.rr()==Result::ok && value==send);
    CHECK(service.rr()==Result::idle);
    service.stop();
    CHECK(service.rr()==Result::stopped);
    std::printf("restart %u jobs source %zu history %zu background %zu synth %zu/%zu\n",
        unsigned(report),sizeof src,sizeof delay,sizeof service,
        sizeof(Job<Synth<1>>),sizeof(Job<Synth<3>>));
    std::printf("source %d sink %d history %zu echo %d RR %u\n",
                a.sample[5],peak,sizeof storage,b.sample[5],unsigned(value));
}
