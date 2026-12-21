#pragma once
#include <cstdint>
#include <cstring>

// Wire v1: little-endian, fixed 48 bytes, CRC16/CCITT-FALSE over bytes 0..45.
namespace halo {
using u8=uint8_t;
using u32=uint32_t;
constexpr u8 Address=0x34;
struct Note { u8 key, velocity, step, length; }; // in sixteenths, 0-based
struct Tag { u32 boot, epoch, scene, bar, id; };
struct Packet {
    Tag tag;
    Note notes[4];
    u8 kind, count, reserved[8], crc[2];
};
static_assert(sizeof(Packet)==48 && sizeof(Tag)==20);
static_assert(__BYTE_ORDER__==__ORDER_LITTLE_ENDIAN__);
enum Kind : u8 { Hello=0xa1, Ready, Ask, Answer, Restarted };
inline uint16_t crc16(const Packet& p) {
    auto bytes=reinterpret_cast<const u8*>(&p);
    uint16_t crc=65535;
    for(unsigned i=0;i<46;i++){
        crc^=uint16_t(bytes[i])<<8;
        for(int b=0;b<8;b++) crc=(crc<<1)^((crc&0x8000)?0x1021:0);
    }
    return crc;
}
inline void seal(Packet& p){
    auto crc=crc16(p);
    p.crc[0]=crc; p.crc[1]=crc>>8;
}
inline bool valid(const Packet& p){
    for(auto byte:p.reserved) if(byte) return false;
    return crc16(p)==(p.crc[0]|(p.crc[1]<<8));
}
inline bool matches(Tag a,Tag b){
    return a.boot==b.boot && a.epoch==b.epoch && a.scene==b.scene &&
           a.bar==b.bar && a.id==b.id;
}
inline bool playable(const Packet& p){
    if(!p.count || p.count>4) return false;
    unsigned next=0;
    for(unsigned i=0;i<p.count;i++){
        auto n=p.notes[i];
        if(n.key>127 || !n.velocity || n.velocity>127 || !n.length ||
           n.step<next || n.step+n.length>16) return false;
        next=n.step+n.length;
    }
    return true;
}
// Only the worker and native oracle compile the composer. Bring the held
// chord into a high register, answer rising then falling, accent on velocity.
inline Packet compose(const Packet& q,u32 boot){
    Packet r{};
    if(!boot || !valid(q)) return r;
    r.tag=q.tag;
    r.tag.boot=boot;
    if(q.kind==Hello && !q.tag.boot) r.kind=Ready;
    else if(q.kind!=Ask || !q.count || q.count>4) return {};
    else if(q.tag.boot!=boot) r.kind=Restarted;
    else {
        u8 keys[4]{};
        unsigned accent=0;
        for(unsigned i=0;i<q.count;i++){
            const auto v=q.notes[i];
            if(v.key>127 || !v.velocity || v.velocity>127) return {};
            if(accent<v.velocity) accent=v.velocity;
            unsigned j=i;
            while(j && keys[j-1]>v.key){keys[j]=keys[j-1];--j;}
            keys[j]=v.key;
        }
        r.kind=Answer;
        r.count=accent>=88?4:2;
        const unsigned order[]={0,unsigned(q.count-1),unsigned(q.count/2),0};
        const u8 steps[]={1,6,9,14};
        for(unsigned i=0;i<r.count;i++){
            int pitch=keys[order[i]]+12;
            while(pitch>88) pitch-=12;
            while(pitch<60) pitch+=12;
            r.notes[i]={u8(pitch),u8(20+accent*(i%2?2:3)/4),
                u8(r.count==2?3+8*i:steps[i]),u8(r.count==2?4:2)};
        }
    }
    seal(r);
    return r;
}
enum Result { Accepted, Duplicate, Invalid, Stale, Late, Cancelled, Pending };
struct Client {
    u32 boot=0, seq=0, boundary=0;
    Packet query{}, answer{};
    Result state=Cancelled;
    void cancel(){ state=Cancelled; answer={}; }
    void disconnect(){ cancel(); boot=0; }
    Packet hello(u32 epoch){
        disconnect();
        query={};
        query.kind=Hello;
        query.tag={0,epoch,0,0,++seq};
        seal(query);
        return query;
    }
    bool bind(const Packet& p){
        auto t=query.tag;
        t.boot=p.tag.boot;
        if(query.kind!=Hello || !t.boot || p.kind!=Ready || !valid(p) ||
           !matches(t,p.tag)) return false;
        boot=t.boot; query={}; return true;
    }
    // Call once per target bar. boundary is an absolute 48 kHz frame
    // less than 2^31 frames away. Retire on scene, Stop or Panic.
    bool request(u32 epoch,u32 scene,u32 bar,u32 frame,const Note *held,unsigned count){
        if(!boot || !count || count>4 || !held || state==Pending) return false;
        if(query.kind==Ask && query.tag.epoch==epoch && query.tag.bar==bar &&
           query.tag.scene==scene) return false;
        cancel();
        query={};
        query.kind=Ask; query.tag={boot,epoch,scene,bar,++seq};
        query.count=count;
        for(unsigned i=0;i<count;i++) query.notes[i]=held[i];
        seal(query); boundary=frame; state=Pending;
        return true;
    }
    Result receive(const Packet& p,u32 now){
        if(state==Cancelled) return Cancelled;
        if(!valid(p)) return Invalid;
        if(!matches(query.tag,p.tag)){
            Tag expected=query.tag; expected.boot=p.tag.boot;
            if(p.kind==Restarted && matches(expected,p.tag)) disconnect();
            return Stale;
        }
        if(p.kind!=Answer || !playable(p)) return Invalid;
        if(state==Accepted) return Duplicate;
        if(int32_t(boundary-now)<=48){cancel();return Late;}
        answer=p; state=Accepted; return Accepted;
    }
    // Call on the same core as receive. Pass the copy through the
    // application's queue and recheck its tag on the audio owner.
    bool take(Packet& out,u32 now){
        if(state!=Accepted) return false;
        if(int32_t(boundary-now)<=48){cancel();return false;}
        out=answer; cancel(); return true;
    }
};
}
