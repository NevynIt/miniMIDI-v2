#include "contract.hpp"
#include "../../D01/final/contract.hpp"
#include "../../D03/final/contract.hpp"

namespace call = minimidi::d04;
using U = std::uint32_t;
using I = std::int16_t;
using Lane = I[32];
using Wide = std::int32_t[32];
static_assert(sizeof(Lane)==64 && sizeof(Wide)==128);

// Example package signatures, not required imports. One owner per context.
struct Bank;
struct Routes;
struct Catalog;
struct RouteTicket { U session, slot, generation; };
struct LookupTicket { U slot, generation; }; // quiescent before catalog reuse
struct Applied { U revision; };
struct Asset { U catalog_revision, slot, frames; };
extern "C" {
    I gain_get(const Bank*) noexcept; // Q15, immutable during render
    U gain_set(Bank*, I) noexcept;    // pre-render owner, nonnegative
    void widen32(const I*, std::int32_t*) noexcept; // disjoint Q15 -> Q31
    U route_submit(Routes*, U choice, U expected_revision, RouteTicket*) noexcept;
    U route_collect(Routes*, RouteTicket, Applied*) noexcept;
    U lookup_submit(Catalog*, U id, U revision, LookupTicket*) noexcept;
    U lookup_collect(Catalog*, LookupTicket, Asset*) noexcept;
}
static_assert(sizeof(RouteTicket)==12 && sizeof(LookupTicket)==8 && sizeof(Asset)==12 && sizeof(Applied)==4);

// Independent synchronous snippets. A rejected edit leaves gain unchanged.
U before_render(Bank& bank) { return gain_set(&bank, 16384); }
I snapshot(const Bank& bank) { return gain_get(&bank); }
void convert(const Lane& in, Wide& out) { widen32(in, out); }
static_assert(-32768LL*65536 == -2147483648LL && 32767LL*65536 == 2147418112LL);

// Owner retains t only on pending. Later calls never resubmit a live ticket.
U edit(Routes& routes, RouteTicket& t) { return route_submit(&routes,2,7,&t); }
U later(Routes& routes, RouteTicket t, Applied& result) {
    return route_collect(&routes,t,&result); // read revision only on done
}
U select_asset(Catalog& catalog, LookupTicket& t) {
    return lookup_submit(&catalog,101,4,&t);
}
U observe(Catalog& catalog, LookupTicket t, Asset& result) {
    return lookup_collect(&catalog,t,&result); // metadata only on done
}

// Two occupied cells. Third submit returns busy, no ticket or new loan.
// Slot 0 becomes reusable after collection, never by matching slot alone.
constexpr LookupTicket first{0,1}, second{1,1}, next{0,2};
static_assert(first.slot != second.slot && first.generation != next.generation);
constexpr U submit_trace[]{call::pending,call::pending,call::busy};
static_assert(submit_trace[2]==call::busy);

// Tracks and Rhythm use the same prepared slot lookup. An absent binding
// is known silence. A bound slot requires a separately ready D01 range.
// Only the validated source map may supply a null binding. Lookup failure
// leaves the old selection intact and never creates this binding.
struct Slot { const Lane* planned; };
extern const Lane resident;
constexpr Slot hit{&resident}, missing{nullptr};
static_assert(hit.planned != missing.planned);
// Same hit binding, two different service outcomes at the consumption cut.
constexpr bool on_time = true, late = false;
static_assert(on_time != late);
constexpr U route_trace[]{call::pending,call::pending,call::done};
constexpr Applied applied{8};
static_assert(route_trace[2]==call::done && applied.revision==8);
constexpr Asset found{4,2,1600};
static_assert(found.catalog_revision==4 && found.frames==1600);
static_assert(7000/32==218 && 7000%32==24);
static_assert(minimidi::d01::slot(218,0,7)==2);

// Source estimates in illustrative cycles, no timing qualification.
// One job with two conversions, each including 32 primitive invocations.
constexpr U conversion = 12 + 32*4;
constexpr U inclusive = 40 + 8 + 2*conversion;
static_assert(inclusive==328);

// Illustrative effect metadata for one 2048-byte write, independent
// of the route and catalog providers. Reason 1 means media removal.
// UINT32_MAX means unknown accepted extent. No durability guarantee.
struct WriteReport { U reason, accepted_bytes; };
struct Writer;
struct WriteTicket { U slot, generation; };
extern "C" U write_collect(Writer*, WriteTicket, WriteReport*) noexcept;
U drain(Writer& owner, WriteTicket t, WriteReport& report) {
    return write_collect(&owner,t,&report); // inspect report even on failed
}
constexpr WriteReport partial{1,512}, uncertain{1,UINT32_MAX};
static_assert(partial.accepted_bytes < 2048 && uncertain.accepted_bytes > 2048);

// Admission vectors. Two coupled grants need two exclusive free cells.
constexpr U free_cells=1, coupled=2;
static_assert(coupled > free_cells); // refuse both before render
constexpr U steps=2, gap=2, observation=3;
static_assert(steps*gap + observation == 7); // independent completion cells
static_assert(steps*(gap + observation) == 10); // head blocks until collected
static_assert(32 - 7000%32 == 8); // frames after the cut, including onset
