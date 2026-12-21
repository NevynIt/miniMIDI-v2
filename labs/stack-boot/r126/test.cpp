#include "music.hpp"
#include "listen.hpp"
#include <cassert>
#include <cstdio>
#include <algorithm>
using namespace demo;
static int16_t pcm[2*music::N];

static void faults(){
    auto meter=local(pcm);
    auto absent=passive(pcm,r120::Role::A,1001);
    auto changed=passive(pcm,r120::Role::A,-1,999);
    assert(!deliver(absent).count && !deliver(changed).count);
    Meter m{epoch,0};
    assert(!deliver(m).count);
    assert(m.push(epoch,0,pcm) && !m.push(epoch,0,pcm) && !m.push(epoch,1,pcm));
    assert((!Meter{epoch,0}.push(epoch+1,0,pcm)));
    Meter stopped=meter;
    stopped.lost();
    assert(!deliver(stopped).count);
    Sender s;
    auto& link=s.link;
    auto ready=respond(link.hello(epoch),boot);
    assert(link.bind(ready) && !link.bind(ready));
    Packet q{},out{};
    assert(!s.prepare(q,meter,epoch+1,scene,3,192000));
    assert(s.prepare(q,meter,epoch,scene,3,192000));
    auto original=respond(q,boot);
    assert(!compose(q,boot).kind); // Unmodified R104 fails closed on Listen.
    for(unsigned i=0;i<384;i++){
        auto damage=q;
        reinterpret_cast<u8*>(&damage)[i/8]^=1<<(i%8);
        assert(!respond(damage,boot).kind);
        damage=original;
        reinterpret_cast<u8*>(&damage)[i/8]^=1<<(i%8);
        assert(link.receive(damage,100000)==Invalid);
    }
    assert(link.receive(original,191952)==Late && !link.take(out,191953));
    assert(!s.prepare(q,meter,epoch,scene,4,288000));
    meter.first+=Blocks;
    assert(s.prepare(q,meter,epoch,scene,4,288000));
    assert(link.receive(original,234000)==Stale);
    auto reboot=respond(q,boot+1);
    assert(link.receive(reboot,234001)==Stale && !link.boot);
    auto hello=link.hello(epoch);
    assert(!link.bind(ready));
    assert(link.bind(respond(hello,boot+1)));
    assert(!s.prepare(q,meter,epoch,scene,4,288000));
    meter.first+=Blocks;
    assert(s.prepare(q,meter,epoch,scene,5,384000));
    auto r=respond(q,boot+1);
    assert(link.receive(reboot,301000)==Stale && link.boot==boot+1);
    assert(link.receive(r,301001)==Accepted && link.receive(r,301002)==Duplicate);
    assert(link.take(out,301003) && !link.take(out,301004));
    meter.first+=Blocks;
    assert(!s.prepare(q,meter,epoch,scene,5,384000));
    assert(s.prepare(q,meter,epoch,scene,6,480000));
    assert(link.receive(respond(q,boot+1),400000)==Accepted);
    link.cancel(); // Stop, Panic, scene or lost clock
    assert(!link.take(out,400001));
    Note held[]={{62,72,0,0},{65,68,0,0},{69,70,0,0}};
    assert(link.request(epoch+1,scene,7,576000,held,3));
    auto old=compose(link.query,boot+1), compat=respond(link.query,boot+1);
    assert(old.count==2 && !memcmp(&old,&compat,sizeof old));
    std::fill_n(pcm,192000,INT16_MIN);
    auto flat=local(pcm);
    assert(flat.e.bin[0]==48000 && !deliver(flat).count);
    std::fill_n(pcm,192000,0);
    assert(!deliver(local(pcm)).count);
    puts("PASS no clock / dropped block / repeated block / epoch / stale lane / flat / silent / CRC 384+384 / late / duplicate generation / reboot + rebind / cancel / R104");
}
int main(){
    printf("Meter=%zu Sender=%zu Packet=%zu bytes\n",sizeof(Meter),sizeof(Sender),sizeof(Packet));
    for(int mute=-1;mute<8;mute++){
        music::dry(pcm,mute);
        auto a=local(pcm),d=passive(pcm,r120::Role::A);
        assert(a.complete() && d.complete() && !memcmp(&a.e,&d.e,sizeof a.e));
        auto r=deliver(a),v=deliver(d);
        assert(!memcmp(&r,&v,sizeof r) && valid(r) && playable(r) && r.count==2);
        unsigned sorted[]={0,1,2,3,4,5,6,7};
        std::stable_sort(sorted,sorted+8,[&](auto x,auto y){return a.e.bin[x]<a.e.bin[y];});
        assert(primary(r)==int(sorted[0]) && (mute<0 || primary(r)==mute));
        printf("mute=%d bins",mute);
        for(auto x:a.e.bin) printf(" %u",x);
        for(auto note:r.notes) if(note.velocity){
            assert(note.step/2==sorted[note.key==74?0:1]);
            printf(" | %u@%u",note.key,note.step);
        }
        puts("");
    }
    faults();
}
