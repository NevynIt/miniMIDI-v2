#include "D08/v2/contract.hpp"
#include <cassert>
#include <cstdio>

using namespace minimidi;
using namespace minimidi::interaction;
using Mask = Value<struct EnabledLines,0,15>;

bool toggle(Mask& m, const Byte& bit) noexcept {
    return bit < 4 && m.set(m.get() ^ (1 << bit));
}

template<unsigned Depth>
void probe() {
    using Queue = Edits<Mask,Byte,Depth>;
    constexpr auto fits = [](unsigned pending, unsigned incoming, unsigned steps) {
        return pending <= Depth && pending <= steps &&
               incoming <= Depth-pending && incoming <= steps-pending;
    };
    static_assert(fits(1,1,2) && !fits(1,2,2) && !fits(1,1,0));
    static_assert(!fits(1,Depth,Depth+1));
    Endpoint<MidiWindow> a(11);
    Endpoint<ByteStream> b(12);
    Peer first(a), second(b);
    auto x = a.attach(), y = b.attach();
    Queue q(Mask{});
    assert(q.submit(first,x,1,0,0)==Result::queued);
    assert(a.detach(x));
    assert(q.submit(second,y,1,0,2)==Result::queued);
    assert(q.read().get()==0);
    auto r = q.template step<toggle>();
    assert(r.source.id==11 && r.result==Result::offline && q.revision()==0);
    r = q.template step<toggle>();
    assert(r.source.id==12 && r.result==Result::applied && q.read().get()==4);
    assert(q.submit(second,y,1,1,2)==Result::duplicate);
    x = a.attach();
    assert(q.submit(first,x,1,0,1)==Result::queued);
    assert(q.template step<toggle>().result==Result::stale);
    assert(q.submit(first,x,2,q.revision(),1)==Result::queued);
    assert(q.template step<toggle>().result==Result::applied);
    r = q.template step<toggle>();
    assert(r.result==Result::idle && !r.source.id && !r.sequence);
    assert(r.revision==2 && q.read().get()==6);
    assert(a.detach(x) && b.detach(y));
    std::printf("depth=%u queue=%zu peers=%zu local=%zu receipt=%zu\n",
                Depth,sizeof(q),2*sizeof(Peer),sizeof(Mask),sizeof(r));
}

int main() {
    probe<2>();
    probe<3>();
}
