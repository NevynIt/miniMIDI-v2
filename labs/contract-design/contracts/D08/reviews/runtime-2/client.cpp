#include "contract.hpp"
#include <cstdio>
using namespace minimidi;
using namespace minimidi::interaction;
#define CHECK(x) do { if (!(x)) return __LINE__; } while(false)

using Index=Value<struct IndexTag,0,15>;
bool moveBy(Index& i,const int& delta) noexcept {
    return delta>=-15 && delta<=15 && i.set(i.get()+delta);
}
int main() {
    Endpoint<MidiWindow> left(7);
    Endpoint<ByteStream> right(8);
    Peer a(left),b(right);
    auto l=left.attach(),r=right.attach();
    Edits<Index,int,2> edits(Index{});
#ifdef REJECT
    (void)edits.step<nullptr>();
#endif
    CHECK(edits.submit(a,l,1,0,4)==Result::queued);
    CHECK(edits.submit(b,r,1,0,6)==Result::queued && edits.read().get()==0);
    CHECK(edits.step<moveBy>().result==Result::applied);
    auto conflict=edits.step<moveBy>();
    CHECK(conflict.source.id==8 && conflict.result==Result::stale && edits.read().get()==4);
    Held<Index> held;
    CHECK(held.capture(edits.read()));
    CHECK(edits.submit(b,r,2,conflict.revision,6)==Result::queued);
    CHECK(edits.step<moveBy>().result==Result::applied);
    CHECK(!held.release([](const Index&) noexcept { return false; }));
    int released=-1;
    CHECK(held.release([&](const Index& i) noexcept { released=i.get(); return true; }));
    auto idle=edits.step<moveBy>();
    CHECK(!held.get() && released==4 && idle.result==Result::idle && idle.revision==2);
    CHECK(edits.read().get()==10 && left.detach(l) && right.detach(r));
    std::printf("applied=%d released=%d revision=%u\n",edits.read().get(),released,unsigned(idle.revision));
}
