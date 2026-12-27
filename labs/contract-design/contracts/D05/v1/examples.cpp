#include "contract.hpp"
#include "../../D01/final/contract.hpp"
#include "../../D02/final/contract.hpp"
#include "../../D04/final/contract.hpp"
using namespace minimidi;
using U = std::uint32_t;
using Byte = std::uint8_t;
using Lane = std::int16_t[32];
using Page = Byte[2048];
using Tile = std::uint16_t[8][16];
static_assert(sizeof(Page)==32*sizeof(Lane) && sizeof(Tile)==256);

// Example D04 provider signatures. One prepared object and sink per
// binding. Ticket belongs to the issuing queue, never a global handle.
struct Store;
struct Screen;
struct Ticket { U session, slot, generation; };
struct Report { U reason, bytes; }; // UINT32_MAX means unknown here
extern "C" {
    U read_exact(Store*, U offset, Page*, Ticket*) noexcept;
    U collect_read(Store*, Ticket, Report*) noexcept;
    U paint(Screen*, const Tile*, Ticket*) noexcept; // fixed origin
    U collect_paint(Screen*, Ticket, Report*) noexcept;
}

// Separate turns. Destination is caller-owned disposable static storage.
// On pending keep ticket and storage. No collection loop inside PB.
U start(Store& s, Page& inactive, Ticket& t) {
    return read_exact(&s,4096,&inactive,&t);
}
U observe(Store& s, Ticket t, Report& result) {
    return collect_read(&s,t,&result);
}
U display(Screen& s, const Tile& fixed_tile, Ticket& t) {
    return paint(&s,&fixed_tile,&t);
}
U display_turn(Screen& s, Ticket t, Report& r) {
    return collect_paint(&s,t,&r);
}
// Expected statuses for a single occupied cell and a second submission.
constexpr U submit[]{d04::pending,d04::busy};
constexpr U collect[]{d04::pending,d04::done};
constexpr Report success{0,2048}, removed{1,512};
static_assert(submit[1]==d04::busy && collect[1]==d04::done);
static_assert(success.bytes==sizeof(Page) && removed.bytes<sizeof(Page));
constexpr Ticket old{7,0,1}, rebound{8,0,1};
static_assert(old.session!=rebound.session);

// PB at t=100. Timing, ownership and lane readiness already established.
// MIDI is independent of audio. No storage or display checks here.
void process(const Lane&, Lane&);
void route(const d02::Window&);
void tick(Lane (&rx)[8], Lane (&tx)[8], const d02::Window& midi) {
    process(rx[d01::slot(100,-1,7)],tx[d01::slot(100,2,7)]);
    route(midi);
}
static_assert(d01::slot(100,-1,7)==3 && d01::slot(100,2,7)==6);

// Input channels 0 button, 1 detents, 2 axis, 3 touch, 4 calibrated CV.
// Preserve both gate edges on output even at one offset.
constexpr d05::Control input[]{
    {1,0,0,5,0}, {-2,0,1,5,0}, {65535,0,2,6,2},
    {120,800,3,7,1}, {-500000,0,4,8,0}
};
constexpr d05::Control loss[]{{0,0,0,9,4},{120,800,3,9,4}};
constexpr d05::Control gate[]{{1,0,0,12,0},{0,0,0,12,0}};
static_assert(input[1].x==-2 && loss[1].y==input[3].y);
static_assert(gate[0].offset==gate[1].offset && gate[0].x!=gate[1].x);
static_assert(7000/32==218 && 7000%32==24);
