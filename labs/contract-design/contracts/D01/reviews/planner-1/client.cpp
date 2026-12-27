#include "contract.hpp"
#define CHECK(x) do { if (!(x)) return 1; } while (false)
#include <cstdio>

int main() {
    using namespace minimidi;
    using Ring = Track<Pcm,8,2>;
    Pcm storage[8];
    Ring track;
    const Ring& mix = track;
    const Ring& monitor = track;
    bool bad = track.prepare(storage,last_block-1);
    CHECK(!bad && track.prepare(storage,7));
    track.edit(1)->add(0,12000);
    bool outside = !track.edit(-7) && !track.read(3);
    CHECK(outside && track.advance(8));
    int a = mix.read()->sample[0], b = monitor.read()->sample[0];
    CHECK(a == 12000 && b == a && track.advance(9));
    track.edit(-1)->add(0,-4000);
    int c = mix.read(-1)->sample[0], d = monitor.read(-1)->sample[0];
    CHECK(c == 8000 && d == c);
    auto send = track.borrow(-1);
    CHECK(send.data && track.advance(13));
    bool held = !track.advance(14);
    CHECK(held && track.current() == 13 && !track.edit(-5));
    CHECK(send.data->sample[0] == c && track.complete(send.ticket,true));
    CHECK(track.advance(14));
    auto input = track.receive(2);
    CHECK(input.data == &storage[0] && input.data->sample[0] == 0);
    input.data->sample[0] = 900;
    bool stale = track.complete(send.ticket,true);
    CHECK(!stale && !mix.read(2) && track.complete(input.ticket,false));
    int muted = monitor.read(2)->sample[0];
    CHECK(muted == 0);
    std::printf("badAccepted=%d outsideRejected=%d click=%d/%d history=%d/%d held=%d staleAccepted=%d failedInput=%d\n",
                bad,outside,a,b,c,d,held,stale,muted);
}
