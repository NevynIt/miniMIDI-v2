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
struct Ticket { U session, slot, generation; };
struct Applied { U revision; };
struct Asset { U catalog_revision, slot, frames; };
extern "C" {
    I gain_get(const Bank*) noexcept; // Q15, immutable during render
    U gain_set(Bank*, I) noexcept;    // pre-render owner, nonnegative
    void widen32(const I*, std::int32_t*) noexcept; // disjoint Q15 -> Q31
    U route_submit(Routes*, U choice, U expected_revision, Ticket*) noexcept;
    U route_collect(Routes*, Ticket, Applied*) noexcept;
    U lookup_submit(Catalog*, U id, U revision, Ticket*) noexcept;
    U lookup_collect(Catalog*, Ticket, Asset*) noexcept;
}
static_assert(sizeof(Ticket)==12 && sizeof(Asset)==12 && sizeof(Applied)==4);

// Independent synchronous snippets. A rejected edit leaves gain unchanged.
U before_render(Bank& bank) { return gain_set(&bank, 16384); }
I snapshot(const Bank& bank) { return gain_get(&bank); }
void convert(const Lane& in, Wide& out) { widen32(in, out); }
static_assert(-32768LL*65536 == -2147483648LL && 32767LL*65536 == 2147418112LL);

// Owner retains t only on pending. Later calls never resubmit a live ticket.
U edit(Routes& routes, Ticket& t) { return route_submit(&routes,2,7,&t); }
U later(Routes& routes, Ticket t, Applied& result) {
    return route_collect(&routes,t,&result); // read revision only on done
}
U select_asset(Catalog& catalog, Ticket& t) {
    return lookup_submit(&catalog,101,4,&t);
}
U observe(Catalog& catalog, Ticket t, Asset& result) {
    return lookup_collect(&catalog,t,&result); // metadata only on done
}

// Two occupied cells. Third submit returns busy, no ticket or new loan.
// Slot 0 becomes reusable after collection, never by matching slot alone.
constexpr Ticket first{9,0,1}, second{9,1,1}, next{9,0,2};
static_assert(first.slot != second.slot && first.generation != next.generation);
constexpr U submit_trace[]{call::pending,call::pending,call::busy};
static_assert(submit_trace[2]==call::busy);

// Tracks and Rhythm use the same prepared slot lookup. An absent binding
// is known silence. A bound slot requires a separately ready D01 range.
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
