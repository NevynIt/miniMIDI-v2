// L12 independent consumer. Hold a frozen meter snapshot across a clock update.
#include <minimidi/windows.hpp>
#include <cassert>
#include <cstdio>

struct Meter { unsigned char peaks[128]; };

template<class W, std::size_t N, std::size_t F>
void freeze(W (&storage)[N]) {
    using Ring = minimidi::Track<W,N,F>;
    Ring ring, foreign;
    W other[N];
    assert(foreign.prepare(other));
    assert(!ring.prepare(storage, minimidi::last_block-F+1));
    assert(ring.prepare(storage));
    assert(!ring.read(-Ring::history-1) && !ring.edit(F+1));
    assert(ring.edit(F) && ring.read(-Ring::history));
    auto first = ring.borrow(0);
    assert(first.data && !ring.edit(0) && ring.read(0));
    assert(!ring.receive(F).data);
    assert(ring.advance(Ring::history));
    assert(!ring.advance(Ring::history+1));
    assert(ring.current()==Ring::history);
    auto independent = foreign.borrow(0);
    assert(independent.data && independent.ticket.id==first.ticket.id);
    assert(!foreign.complete(first.ticket,true));
    assert(foreign.complete(independent.ticket,true));
    assert(ring.complete(first.ticket,false));
    assert(ring.advance(Ring::history+1));
    auto next = ring.receive(F);
    assert(next.data && !ring.read(F) && !ring.edit(F));
    assert(!ring.complete(first.ticket,true));
    *next.data = W{};
    assert(ring.complete(next.ticket,false));
    assert(!ring.complete(next.ticket,true));
    assert(ring.advance(minimidi::last_block-F));
    assert(!ring.advance(minimidi::last_block-F+1));
    std::printf("%zu slots, %zu storage, %zu owner\n",N,sizeof(storage),sizeof(ring));
}

int main() {
    Meter meters[4];
    minimidi::Pcm sound[8];
    freeze<Meter,4,0>(meters);
    freeze<minimidi::Pcm,8,2>(sound);
    minimidi::Track<Meter,4,0> ring;
    assert(ring.prepare(meters));
    ring.edit()->peaks[37]=201;
    auto snapshot=ring.borrow(0);
    assert(snapshot.data && snapshot.data->peaks[37]==201);
    assert(ring.complete(snapshot.ticket,false));
    assert(ring.read()->peaks[37]==201);
    auto replacement=ring.receive(0);
    assert(replacement.data && ring.complete(replacement.ticket,false));
    assert(ring.read()->peaks[37]==0);
}
