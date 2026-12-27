#include "contract.hpp"
#include "../../D01/final/contract.hpp"
#include "../../D02/final/contract.hpp"
#include "../../D04/final/contract.hpp"
using namespace minimidi;
using U = std::uint32_t;

using Lane = std::int16_t[32];
struct alignas(64) Page { Lane lanes[32]; }; // live mono samples
static_assert(alignof(Page)==64 && sizeof(Page)==2048);
using Tile = std::uint16_t[8][16];
static_assert(sizeof(Page)==32*sizeof(Lane) && sizeof(Tile)==256);

// Example D04 provider signatures. One prepared object and sink per
// binding. Each ticket belongs to the issuing queue, never a global handle.
struct Store;
struct Screen;
struct ReadTicket { U session, slot, generation; };
struct PaintTicket { U session, slot, generation; };
struct Report { U reason, bytes; }; // UINT32_MAX means unknown here
extern "C" {
    U read_exact(Store*, U offset, Page*, ReadTicket*) noexcept;
    U collect_read(Store*, ReadTicket, Report*) noexcept;
    U paint(Screen*, const Tile*, PaintTicket*) noexcept; // fixed origin
    U collect_paint(Screen*, PaintTicket, Report*) noexcept;
}

// Separate turns. Destination is caller-owned disposable static storage.
// On pending keep ticket and storage. No collection loop inside PB.
U start(Store& s, Page& inactive, ReadTicket& t) {
    return read_exact(&s,4096,&inactive,&t);
}
U observe(Store& s, ReadTicket t, Report& result) {
    return collect_read(&s,t,&result);
}
U display(Screen& s, const Tile& fixed_tile, PaintTicket& t) {
    return paint(&s,&fixed_tile,&t);
}
U display_turn(Screen& s, PaintTicket t, Report& r) {
    return collect_paint(&s,t,&r);
}
// Expected statuses for a single occupied cell and a second submission.
constexpr U submit[]{d04::pending,d04::busy};
constexpr U collect[]{d04::pending,d04::done};
constexpr Report success{0,2048}, removed{1,512};
static_assert(submit[1]==d04::busy && collect[1]==d04::done);
static_assert(success.bytes==sizeof(Page) && removed.bytes<sizeof(Page));
constexpr ReadTicket old{7,0,1}, rebound{8,0,1};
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
// Unpublished prefix, then reserved recovery tail under ONE count.
struct Batch { U count; d05::Control records[7]; };
constexpr Batch closed{7,{input[0],input[1],input[2],input[3],input[4],
                          {0,0,0,9,4},{120,800,3,9,4}}};
static_assert(sizeof(Batch)==88 && closed.count==7);
// Alternative: loss at closure. Held state from the previous batch.
constexpr Batch following{2,{{0,0,0,0,4},{120,800,3,0,4}}};
static_assert(following.records[1].offset==0);
constexpr d05::Control gate[]{{1,0,0,12,0},{0,0,0,12,0}};
static_assert(input[1].x==-2 && closed.records[6].y==input[3].y);
static_assert(gate[0].offset==gate[1].offset && gate[0].x!=gate[1].x);
static_assert(7000/32==218 && 7000%32==24);

// PCM16 little-endian bytes FE FF encode -2. Opposite native order
// would interpret these same bytes as -257. Decode before publication.
static_assert(0xfffe - 65536 == -2 && 0xfeff - 65536 == -257);
static_assert(sizeof(Page)/sizeof(std::int16_t)==1024);
static_assert(removed.bytes < sizeof(Page)); // failed exact RX, no PCM

// Independent output trace: rise at 31, missing next batch. A previously
// armed irrevocable high must finish before the final idle low.
constexpr d05::Control rise{1,0,0,31,0};
constexpr U last_armed_frame=33, confirmed_idle_frame=34;
static_assert(rise.offset==31 && last_armed_frame<confirmed_idle_frame);
static_assert(7*480+32==3392 && 8*32==sizeof(Tile));
