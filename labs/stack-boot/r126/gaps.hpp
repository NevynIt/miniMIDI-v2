#pragma once
#include "halo.hpp"

namespace gaps {
using namespace halo;
constexpr u8 Listen=0xa6;
constexpr unsigned Blocks=2000, Bins=8;
struct Energy { uint16_t bin[Bins]{}; };
static_assert(sizeof(Energy)==16);

// One consecutive 120 BPM bar. Start on its downbeat with a fresh Meter.
// Supply the actual absolute block number and transport epoch, never fill holes.
struct Meter {
    u32 epoch, first, blocks=0;
    uint64_t sum=0;
    Energy e{};
    bool broken=false;
    void lost(){ broken=true; }
    bool push(u32 run,u32 number,const int16_t* stereo){
        if(broken || run!=epoch || number!=first+blocks || !stereo || blocks>=Blocks){
            lost(); return false;
        }
        for(unsigned j=0;j<96;j++){
            int32_t x=stereo[j];
            sum+=u32(x*x);
        }
        ++blocks;
        if(blocks%250==0){
            e.bin[blocks/250-1]=uint16_t(sum>>29); // max 48000
            sum=0;
        }
        return true;
    }
    bool complete() const { return !broken && blocks==Blocks; }
};

inline bool dynamic(const Energy& e){
    bool varied=false;
    for(auto x:e.bin){
        if(x>48000) return false;
        varied|=x!=e.bin[0];
    }
    return varied;
}

// Only the optional Delta image needs this dispatcher. R104 Ask is unchanged.
inline Packet respond(const Packet& q,u32 boot){
    if(q.kind!=Listen) return compose(q,boot);
    if(!boot || !valid(q) || q.count!=Bins) return {};
    Packet r{};
    r.tag=q.tag;
    r.tag.boot=boot;
    if(q.tag.boot!=boot) r.kind=Restarted;
    else {
        Energy e{};
        std::memcpy(e.bin,q.notes,sizeof e.bin);
        if(!dynamic(e)) return {};
        unsigned lo=0,next=1;
        if(e.bin[next]<e.bin[lo]) {lo=1; next=0;}
        for(unsigned i=2;i<Bins;i++){
            if(e.bin[i]<e.bin[lo]) {next=lo; lo=i;}
            else if(e.bin[i]<e.bin[next]) next=i;
        }
        r.kind=Answer;
        r.count=2;
        r.notes[lo>next]={74,48,u8(2*lo),1};
        r.notes[lo<next]={81,38,u8(2*next),1};
    }
    seal(r);
    return r;
}

// One foreground owner. Use link.hello/bind/receive/take unchanged.
// Keep this guard across worker restarts. Advance epoch on scene/transport changes.
struct Sender {
    Client link{};
    u32 lastEpoch=0,lastFirst=0,lastBar=0;
    bool used=false;
    bool prepare(Packet& wire,const Meter& m,u32 epoch,u32 scene,u32 target,u32 boundary){
        if(!m.complete() || m.epoch!=epoch || !dynamic(m.e) ||
           (used && epoch==lastEpoch && (int32_t(m.first-lastFirst)<=0 ||
                                          int32_t(target-lastBar)<=0))) return false;
        if(!link.boot || link.state==Pending || link.state==Accepted) return false;
        // Retain Ask as the local lifecycle marker. Only Listen goes on the wire.
        link.query={};
        link.query.kind=Ask;
        link.query.tag={link.boot,epoch,scene,target,++link.seq};
        link.boundary=boundary;
        link.state=Pending;
        wire={};
        wire.kind=Listen;
        wire.tag=link.query.tag;
        wire.count=Bins;
        std::memcpy(static_cast<void*>(wire.notes),m.e.bin,sizeof m.e.bin);
        seal(wire);
        used=true; lastEpoch=epoch; lastFirst=m.first; lastBar=target;
        return true;
    }
};
}
