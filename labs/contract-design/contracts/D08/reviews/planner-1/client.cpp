#include "D08/v1/contract.hpp"
#include <cassert>
#include <cstdio>

using namespace minimidi;
using namespace minimidi::interaction;
using Trim = Value<struct TrimUnit,-12,12>;

bool replace(Trim& candidate, const int& n) noexcept {
    return candidate.set(n) && n != 7; // exercise rollback after a valid write
}

template<class Stream, unsigned Depth>
void check(unsigned id) {
    using Domain = Edits<Trim,int,Depth>;
    constexpr auto fits = [](unsigned burst, unsigned service) {
        return burst <= Depth && burst <= service; // empty queue, next cut
    };
    static_assert(fits(Depth,Depth) && !fits(Depth+1,Depth+1) && !fits(Depth,Depth-1));
    Endpoint<Stream> port(id);
    Peer peer(port);
    auto s = port.attach();
    Trim initial;
    assert(initial.set(0));
    Domain q(initial);
    for (unsigned i=1; i<=Depth; ++i)
        assert(q.submit(peer,s,i,0,4)==Result::queued);
    assert(q.read().get()==0 && q.submit(peer,s,Depth+1,1,7)==Result::busy);
    assert(q.template step<replace>().result==Result::applied);
    assert(q.submit(peer,s,Depth+1,1,7)==Result::queued);
    for (unsigned i=1; i<Depth; ++i)
        assert(q.template step<replace>().result==Result::stale);
    assert(q.template step<replace>().result==Result::refused);
    assert(q.read().get()==4 && q.revision()==1);
    assert(q.submit(peer,s,Depth+2,1,9)==Result::queued);
    assert(port.detach(s));
    auto next = port.attach();
    auto old = q.template step<replace>();
    assert(old.source.generation==s.generation && old.result==Result::offline);
    assert(q.submit(peer,next,1,1,-2)==Result::queued);
    assert(q.template step<replace>().result==Result::applied && q.read().get()==-2);
    assert(port.detach(next));
    std::printf("depth=%u domain=%zu endpoint=%zu\n",Depth,sizeof(Domain),sizeof(port));
}

int main() {
    check<MidiWindow,1>(1);
    check<ByteStream,3>(2);
    std::printf("value=%zu peer=%zu receipt=%zu\n",sizeof(Trim),sizeof(Peer),sizeof(Receipt));
}
