#include "contract.hpp"
using namespace minimidi;
using namespace minimidi::scripting;

struct Edge {
    Cycles seen{};
    Phase reply=Phase::waiting;
    Phase resume(Cycles n) noexcept { seen=n; return reply; }
};
Edge edge;
Phase direct(Cycles n) { return edge.resume(n); }

#if defined(ENABLE) || !defined(OBJECT)
using Turn=Task<Edge>;
Turn task(edge);
Result drive() { return task.rr(); }
#ifndef OBJECT
#include <cstdio>
#define CHECK(x) do { if (!(x)) return __LINE__; } while(false)
struct Broken {
    Phase resume(Cycles) noexcept { return Phase::running; }
};
int main() {
    constexpr calls::Bound<&Turn::rr> grant{3,calls::Path::service,1,70000};
    CHECK(!task.arm(grant,4,50) && !task.arm(grant,3,70000));
    CHECK(drive()==Result::idle && task.arm(grant,3,500));
    CHECK(task.offline()==Result::invalid && drive()==Result::ok);
    CHECK(edge.seen==69500 && task.phase()==Phase::waiting && drive()==Result::idle);
    CHECK(!task.take() && task.freeze() && !task.arm(grant,3,500));
    edge.reply=Phase::done;
    CHECK(task.wake() && !task.wake() && drive()==Result::idle);
    auto limit=edge.seen;
    CHECK(task.offline()==Result::ok && edge.seen==0 && task.phase()==Phase::done);
    CHECK(task.take()==&edge && !task.take() && drive()==Result::idle);
    Broken bad;
    Task<Broken> other(bad);
    constexpr calls::Bound<&Task<Broken>::rr> missing{3,calls::Path::service,1,0};
    CHECK(!other.arm(missing,3,1) && other.offline()==Result::fault);
    CHECK(other.phase()==Phase::failed && other.offline()==Result::idle);
    CHECK(other.freeze() && other.take()==&bad);
    std::printf("limit=%u offline=%u detached=%d task=%zu\n",unsigned(limit),
                unsigned(edge.seen),task.phase()==Phase::detached,sizeof task);
}
#endif
#endif
