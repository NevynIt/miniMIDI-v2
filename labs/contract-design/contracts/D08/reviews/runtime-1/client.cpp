#include "contract.hpp"
using namespace minimidi;
using namespace minimidi::interaction;
using Level=Value<struct LevelTag,-8,8>;
Level local;
bool setLocal(int n) { return local.set(n); }

#ifdef SHARED
struct Pair {
    Level a,b;
    bool operator==(const Pair& p) const noexcept { return a==p.a && b==p.b; }
};
struct Change { int a,b; };
using Domain=Edits<Pair,Change,2>;
Domain domain(Pair{});
bool revise(Pair& p,const Change& c) noexcept { return p.a.set(c.a) && p.b.set(c.b); }
Receipt apply() { return domain.step<revise>(); }
#ifndef OBJECT
#include <cstdio>
#define CHECK(x) do { if (!(x)) return __LINE__; } while(false)
int main() {
    CHECK(setLocal(-8) && !setLocal(9) && local.get()==-8);
    Endpoint<ByteStream> e(9);
    Peer peer(e);
    auto s=e.attach();
    CHECK(domain.submit(peer,s,1,0,{5,9})==Result::queued);
    CHECK(domain.submit(peer,s,2,0,{3,-4})==Result::queued);
    CHECK(domain.submit(peer,s,3,0,{1,2})==Result::busy);
    CHECK(apply().result==Result::refused && domain.read().a.get()==-8);
    CHECK(domain.submit(peer,s,3,0,{1,2})==Result::queued);
    CHECK(apply().result==Result::applied && apply().result==Result::stale);
    CHECK(domain.submit(peer,s,3,1,{1,2})==Result::duplicate);
    CHECK(domain.submit(peer,s,4,1,{1,2})==Result::queued);
    CHECK(e.detach(s));
    auto next=e.attach();
    CHECK(domain.submit(peer,next,1,1,{3,-4})==Result::queued);
    auto dropped=apply();
    CHECK(dropped.result==Result::offline && dropped.source.generation==s.generation);
    CHECK(apply().result==Result::unchanged && domain.revision()==1);
    std::printf("pair=%d/%d revision=%u sizes=%zu/%zu/%zu\n",
        domain.read().a.get(),domain.read().b.get(),unsigned(domain.revision()),
        sizeof local,sizeof peer,sizeof domain);
    CHECK(domain.read().a.get()==3 && domain.read().b.get()==-4);
}
#endif
#endif
