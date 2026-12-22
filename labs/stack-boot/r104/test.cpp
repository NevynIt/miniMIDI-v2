#include "halo.hpp"
#include <cassert>
#include <cstdio>
using namespace halo;
int main(){
    Client c;
    Note held[]={{62,75,0,0},{65,74,0,0},{69,70,0,0},{72,78,0,0}};
    auto hello=c.hello(2);
    assert(c.bind(compose(hello,7)));
    Packet out{};
    for(unsigned bar=1;bar<=1000;bar++){
        held[0].velocity=1+bar%127;
        assert(c.request(2,3,bar,96000,held,1+bar%4));
        auto r=compose(c.query,7);
        assert(valid(r)&&playable(r)&&r.count==(held[0].velocity>=88?4:2));
        for(unsigned i=0;i<384;i++){
            Packet f=r;
            reinterpret_cast<u8*>(&f)[i/8]^=1<<(i%8);
            assert(c.receive(f,42)==Invalid);
        }
        auto prior=r; prior.tag.bar--; seal(prior);
        assert(c.receive(prior,42)==Stale);
        auto other=r; other.tag.scene++;seal(other);
        assert(c.receive(other,42)==Stale);
        assert(c.receive(r,42)==Accepted);
        assert(c.receive(r,43)==Duplicate);
        assert(c.take(out,44)&&!c.take(out,45));
        assert(!c.request(2,3,bar,96000,held,4));
    }
    assert(c.request(2,3,1001,10,held,4));
    assert(c.receive(compose(c.query,7),0xffffff00)==Accepted);
    c.cancel(); assert(!c.take(out,1));
    assert(c.request(2,3,1002,100,held,4));
    assert(c.receive(compose(c.query,7),52)==Late);
    assert(c.request(2,3,1003,100,held,4));
    assert(c.receive(compose(c.query,8),1)==Stale && !c.boot);
    puts("1000 bars, 384000 damaged replies, stale, duplicate, cutoff, restart, wrap passed");
}
