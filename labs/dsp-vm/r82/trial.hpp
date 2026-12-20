#pragma once
#include "reference.hpp"

namespace trial {
#include "banks.inc"
using namespace ref;
constexpr unsigned Rate=48000, MHz=125, Sustained=12032, Length=24576;

// The first nine paths are unchanged R64 settings. Stress goes beyond
// stock polyphony in a separate run. A single measured stream sums all voices.
enum Extra { WideVM=Paths, WideCompact, WideShared, End };
struct Row {
    unsigned path, scene, width, notes, frames, voices, first, last, peak, clips, hash;
    unsigned blocks, mean, median, p99, worst, at, misses, start, attack, hold, lift, release, quiet;
    unsigned stackLoad, stackRender, live, loadPeak, renderOps, object, count, checksum;
};
static_assert(sizeof(Row)==32*4);
inline unsigned seal(const Row &r) {
    auto p=reinterpret_cast<const uint8_t*>(&r);
    unsigned h=2166136261u;
    for (unsigned i=0;i<offsetof(Row,checksum);++i) h=(h^p[i])*16777619u;
    return h;
}

constexpr unsigned limit(unsigned width) {return width*125000u/48;}
inline unsigned cycles[MaxFrames/32];
inline Event batch[48];
inline int mix[64];
inline Sample pcm[64];

// Hardware and host share the same loop. A row is one complete score or
// one pressure chord including attack, sustain, simultaneous lift and silence.
template <class Synth, class Timer>
__attribute__((noinline)) void play(Synth &s, Row &r, Timer &timer) {
    const bool stress=r.path>=Paths;
    Score score(stress ? Note : int(r.scene));
    r.frames=stress?Length:unsigned(score.length);
    const unsigned release=stress?Sustained:unsigned(score.release);
    unsigned cursor=0;
    uint64_t sum=0;
    r.first=r.last=~0u;
    r.hash=2166136261u;
    for(unsigned f=0;f<r.frames;f+=r.width) {
        timer.service();
        std::span<Event> events;
        if(!stress) events=score.window(f,r.width,cursor,batch);
        else if(!f || f==release) {
            for(unsigned k=0;k<r.notes;k++)
                batch[k]={0, f?Event::Off:Event::On,1+int(k%2),1,int(36+k),f?0:32};
            events={batch,r.notes};
        }
        auto t=timer.read();
        s.render({mix,r.width},events);
        unsigned peak=0,clips=0;
        for(unsigned j=0;j<r.width;j++){
            pcm[j]=dsp::saturate(mix[j]);
            clips+=mix[j]!=pcm[j];
            peak=std::max(peak,unsigned(std::abs(mix[j])));
        }
        const unsigned dt=(t-timer.read())&0xffffff;
        cycles[r.blocks++]=dt;
        sum+=dt;
        if(dt>r.worst) {r.worst=dt;r.at=f;}
        r.misses+=dt>limit(r.width);
        auto &phase=!f?r.start:f<=release && release<f+r.width?r.lift:
            f>=release+Release?r.quiet:f>=release?r.release:f<Attack+Decay?r.attack:r.hold;
        phase=std::max(phase,dt);
        r.voices=std::max(r.voices,s.active());
        r.clips+=clips;
        r.peak=std::max(peak,r.peak);
        for(unsigned j=0;j<r.width;j++) {
            if(pcm[j]) {
                if(r.first==~0u) r.first=f+j;
                r.last=f+j;
            }
            r.hash=(r.hash^uint16_t(pcm[j]))*16777619u;
        }
    }
    if(!r.peak || s.active() || r.last>=r.frames-64 || (stress?r.voices!=r.notes:cursor!=score.n))
        std::abort();
    r.mean=unsigned(sum/r.blocks);
}

template<class T, class Monitor, class... Args>
void run(Row &row, Monitor &timer, Args...args) {
    // The owner would normally live in the desk. Keep its size separate
    // from temporary load/render stack and the dynamic payload.
    alignas(T) static unsigned char store[sizeof(T)];
    row.object=sizeof(T);
    timer.begin();
    auto obj=new(store) T(args...);
    timer.loaded(row);
    play(*obj,row,timer);
    timer.rendered(row);
    obj->~T();
    timer.finished();
    std::sort(cycles,cycles+row.blocks);
    row.median=cycles[row.blocks/2];
    row.p99=cycles[99*row.blocks/100];
}
// A single starter instrument supports 16 slots. Extra stress uses
// independent 16-voice instruments, assigning consecutive keys to each.
template<Wave W, unsigned Groups> struct Layered {
    Keys<W,16> banks[Groups];
    void render(std::span<int> out, std::span<const Event> list) {
        int extra[64];
        for(unsigned i=0;i<Groups;i++) {
            auto here=list.first(std::min<size_t>(16,list.size()));
            list=list.subspan(here.size());
            banks[i].render(i?std::span<int>(extra,out.size()):out,here);
            if(i) for(unsigned j=0;j<out.size();j++) out[j]+=extra[j];
        }
    }
    unsigned active() const {
        unsigned n=0;
        for(auto &k:banks) n+=k.active();
        return n;
    }
};
template<Wave W, class Monitor> void wide(Row &r, Monitor &timer) {
    if(r.notes<=16) return run<Keys<W,16>>(r,timer);
    if(r.notes<=32) return run<Layered<W,2>>(r,timer);
    return run<Layered<W,3>>(r,timer);
}
template<class Monitor>
void runOne(Row &r, Monitor &timer) {
    switch (r.path) {
    case DuoVM: return run<RackKeys>(r,timer,std::span<const uint8_t>(Duo));
    case Raw8: return run<RackKeys>(r,timer,std::span<const uint8_t>(Eight));
    case Quiet8: return run<RackKeys>(r,timer,std::span<const uint8_t>(Quiet));
    case Next2: return run<Native<Next,2,Original>>(r,timer);
    case Compact2: return run<Native<Compact,2,Original>>(r,timer);
    case Shared2: return run<Native<Shared,2,Original>>(r,timer);
    case Next8: return run<Keys<Next>>(r,timer);
    case Compact8: return run<Keys<Compact>>(r,timer);
    case Shared8: return run<Keys<Shared>>(r,timer);
    case WideVM: return run<RackKeys>(r,timer,banks[r.notes-1]);
    case WideCompact: return wide<Compact>(r,timer);
    case WideShared: return wide<Shared>(r,timer);
    default: std::abort();
    }
}
} // namespace trial
