#pragma once
#include "gaps.hpp"
#include "wire.hpp"
namespace demo {
using namespace gaps;
constexpr u32 epoch=31,boot=104,scene=7;
// Model a validated fixed lane. No hooks to real PIO or DMA.
inline Meter passive(const int16_t* pcm,r120::Role role,int skip=-1,int stale=-1){
    const r120::Peer peer{role,1,7,3,epoch};
    auto first=role==r120::Role::C?r120::Hop:0u;
    Meter meter{epoch,first};
    for(unsigned k=0;k<Blocks;k++){
        r120::Wire w;
        r120::Stereo block;
        std::memcpy(block.pcm,pcm+k*96,sizeof block.pcm);
        auto actual=peer;
        if(int(k)==stale) ++actual.boot;
        w.begin(actual,k+first);
        if(!w.put(r120::Main,block)){meter.lost(); break;}
        w.seal();
        r120::Input rx(int(k)==skip?nullptr:&w,peer,k+first);
        r120::Stereo audio;
        if(!rx.read(r120::Main,audio)){meter.lost(); break;}
        meter.push(epoch,w.number(),audio.pcm);
    }
    return meter;
}
inline Meter local(const int16_t* pcm){
    Meter m{epoch,0};
    for(unsigned k=0;k<Blocks;k++) m.push(epoch,k,pcm+k*96);
    return m;
}
inline Packet deliver(const Meter& m){
    Sender s;
    auto& link=s.link;
    Packet q{},out{};
    if(!link.bind(respond(link.hello(epoch),boot))) return {};
    if(!s.prepare(q,m,epoch,scene,3,192000)) return {};
    auto reply=respond(q,boot);
    if(link.receive(reply,97000)!=Accepted || !link.take(out,97000)) return {};
    return out;
}
inline int primary(const Packet& p){
    for(unsigned i=0;i<p.count;i++) if(p.notes[i].key==74) return p.notes[i].step/2;
    return -1;
}
}
