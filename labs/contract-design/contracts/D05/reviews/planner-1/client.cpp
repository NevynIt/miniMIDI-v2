#include "D05/v1/contract.hpp"
#include <cstdio>
using namespace minimidi::hal;
#define CHECK(x) do { if (!(x)) return __LINE__; } while (false)
using Capture=Lane<std::int16_t>;
using Tile=Pixels<3,2,Format::rgb565,8>;
Tile tile;
bool mark(unsigned x) { return tile.put(x,1,255,0,255); }
#ifndef DIRECT
Output screen(tile.bytes,sizeof tile.bytes);
Status offer(Output::Ticket& t) { return screen.submit(0,sizeof tile.bytes,t); }
#ifndef OBJECT
static_assert(std::is_same_v<decltype(Output::Request::data),const std::uint8_t*>);
template<class L>
constexpr bool fits(unsigned budget) {
    constexpr minimidi::calls::Bound<&L::submit> cost{4,minimidi::calls::Path::service,1,27};
    return cost.fits(4,minimidi::calls::Path::service,1,budget);
}
static_assert(fits<Capture>(27) && fits<Output>(27) && !fits<Output>(26));
int main() {
    CHECK(mark(2) && !mark(3) && tile.bytes[12]==31 && tile.bytes[13]==248 && tile.bytes[14]==0);
    Output::Ticket d,e;
    Output::Request draw{};
    CHECK(offer(d)==Status::accepted && screen.start(draw,e)==Status::ok);
    std::int16_t samples[1024]{};
    Capture capture(samples,8192);
    Capture::Ticket t,x,retry;
    Capture::Request req{};
    Capture::Ready ready{};
    CHECK(capture.submit(1,2048,t)==Status::invalid);
    CHECK(capture.submit(6146,2048,t)==Status::invalid);
    CHECK(capture.submit(6144,2048,t)==Status::accepted);
    CHECK(capture.start(req,x)==Status::ok && req.offset==6144 && req.bytes==2048);
    CHECK(capture.finish(e,2048)==Status::stale);
    req.data[0]=-301;
    CHECK(capture.finish(x,2046)==Status::ok);
    CHECK(capture.submit(0,2,retry)==Status::busy);
    CHECK(capture.poll(t,ready)==Status::failed && !ready.data && !ready.bytes);
    CHECK(capture.submit(6144,2048,retry)==Status::accepted);
    CHECK(capture.start(req,x)==Status::ok && capture.fail(t)==Status::stale);
    CHECK(capture.poll(retry,ready)==Status::pending && !ready.data);
    CHECK(screen.finish(e,draw.bytes)==Status::ok);
    Output::Ready sent{};
    CHECK(screen.poll(d,sent)==Status::ok && sent.bytes==16 && sent.data[13]==248);
    for (auto& sample:samples) sample=72; // simulated device fill
    CHECK(capture.finish(x,2048)==Status::ok && capture.poll(retry,ready)==Status::ok);
    CHECK(ready.bytes==2048 && ready.data[1023]==72);
    Controls<2> edges;
    CHECK(edges.append(Kind::gate,9,1,31)==Status::ok);
    CHECK(edges.append(Kind::gate,9,0,30)==Status::invalid);
    CHECK(edges.append(Kind::gate,9,0,31)==Status::ok && edges[1].x==0);
    CHECK(edges.append(Kind::axis,8,2,31)==Status::busy && edges.size()==2);
    std::printf("tile=%u range=%u last=%d edges=%u lane=%zu ticket=%zu controls=%zu\n",
        unsigned(sent.bytes),unsigned(ready.bytes),ready.data[1023],edges.size(),
        sizeof capture,sizeof t,sizeof edges);
}
#endif
#endif
