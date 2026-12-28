#include "contract.hpp"
#include <cstdio>
using namespace minimidi::storage;
#define CHECK(x) do { if (!(x)) return __LINE__; } while(false)

int main() {
    using Source=Window<std::uint8_t,5,3,2>;
    Source invalid(11,19,true);
    CHECK(invalid.failed() && !invalid.front());
    Source s(11,20,true);
    Source::Request r{};
    Source::Ticket a,b;
    CHECK(s.start(r,a)==Status::ok && r.bytes==15);
    for (unsigned i=0;i<15;++i) r.data[i]=i;
    CHECK(s.finish(a,15)==Status::ok);
    CHECK(s.start(r,b)==Status::ok && r.offset==26 && r.bytes==5);
    for (unsigned i=0;i<5;++i) r.data[i]=40+i;
    CHECK(s.finish(b,5)==Status::ok);
    const auto primed=s.ready();
    CHECK(primed==4 && Source::capacity==6);
    for (unsigned i=0;i<3;++i) {
        const auto* p=s.front();
        CHECK(p && p[4]==5*i+4);
        CHECK(s.advance());
    }
    CHECK(s.start(r,a)==Status::ok && r.offset==11);
    CHECK(s.ready()==1 && s.front() && s.front()[4]==44);
    s.close();
    CHECK(!s.front() && s.pending() && !s.done());
    for (unsigned i=0;i<15;++i) r.data[i]=99;
    CHECK(s.finish(a,15)==Status::ok && s.done() && !s.ready());
    CHECK(s.finish(a,15)==Status::stale);
    Revision<unsigned> slot;
    const unsigned old=1, fresh=2;
    CHECK(slot.publish(nullptr,old) && !slot.publish(nullptr,fresh));
    CHECK(slot.get()==&old && slot.publish(&old,fresh));
    std::printf("primed=%u closed=%d ready=%u revision=%u\n",primed,s.done(),s.ready(),*slot.get());
}
