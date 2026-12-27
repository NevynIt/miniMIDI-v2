#pragma once
#include "../../D01/final/contract.hpp"

namespace minimidi::distributed {
using Id = std::uint32_t;

// Offline. One physical lane in one simultaneous schedule. Each bit is
// one indivisible wire position, kept by the same writer across the block.
struct Reservation {
    Id channel, writer, mask;
};
template<std::size_t N>
constexpr bool fits(Id available,const Reservation (&rows)[N]) noexcept {
    for (std::size_t i=0;i<N;++i) {
        auto r=rows[i];
        if (r.writer!=rows[0].writer || !r.mask || (r.mask & ~available)) return false;
        for (std::size_t k=0;k<i;++k)
            if (r.channel==rows[k].channel)
                return false;
        available &= ~r.mask;
    }
    return true;
}

struct Ticket {
    std::uint64_t epoch;
    Id node, generation, plan;
    constexpr bool matches(Ticket t) const noexcept {
        return epoch && generation && plan && epoch==t.epoch && node==t.node &&
               generation==t.generation && plan==t.plan;
    }
};
struct Grant { Ticket ticket; Block first; }; // first absolute source block

// One serialized controller owner per logical node. Never re-use an epoch
// after losing this owner's generation counter. No hardware I/O here.
class Worker {
    enum class Phase : unsigned char { isolated, loading, ready, live };
    Phase state=Phase::isolated;
    Ticket current;
    Id length=0, used=0;
public:
    explicit Worker(Id node) noexcept : current{0,node,0,0} {}
    Worker(const Worker&)=delete;
    Worker& operator=(const Worker&)=delete;

    // After withdrawal and quiescence. Count only the prepared payload.
    [[nodiscard]] bool select(std::uint64_t epoch,Id plan,Id bytes,Ticket& out) noexcept {
        if (state!=Phase::isolated || !epoch || epoch<current.epoch || !plan || !bytes)
            return false;
        if (epoch!=current.epoch) current.generation=0;
        if (current.generation==UINT32_MAX) return false;
        current={epoch,current.node,current.generation+1,plan};
        state=Phase::loading;
        length=bytes;
        used=0;
        out=current;
        return true;
    }
    // Acknowledge only completed, ordered writes. Offset and count are bytes.
    [[nodiscard]] bool wrote(Ticket t,Id offset,Id bytes) noexcept {
        if (state!=Phase::loading || !current.matches(t) || offset!=used ||
            !bytes || bytes>length-used) return false;
        used+=bytes;
        return true;
    }
    // Owner has verified identity, bytes, initialization and local readiness.
    [[nodiscard]] bool ready(Ticket t) noexcept {
        if (state!=Phase::loading || used!=length || !current.matches(t)) return false;
        state=Phase::ready;
        return true;
    }
    // Supply the agreed aligned absolute frame after timing and lease approval.
    [[nodiscard]] bool start(Ticket t,std::uint64_t frame,Grant& out) noexcept {
        if (state!=Phase::ready || !current.matches(t) || frame%32) return false;
        out={current,frame/32};
        state=Phase::live;
        return true;
    }
    [[nodiscard]] bool live(Ticket t) const noexcept {
        return state==Phase::live && current.matches(t);
    }
    [[nodiscard]] bool isolate(Ticket t) noexcept {
        if (state==Phase::isolated || !current.matches(t)) return false;
        state=Phase::isolated;
        return true;
    }
};

struct Route {
    Grant grant;
    Id channel;
    Id lead; // blocks from source to effective interval
    constexpr bool valid() const noexcept {
        return grant.ticket.matches(grant.ticket) && grant.first<=last_block-lead;
    }
};

// Local representations only. Encode fields explicitly in the HAL.
// Bytes have a prepared schema shared by both endpoints.
template<std::size_t N> struct Payload {
    static_assert(N>0);
    std::uint8_t bytes[N];
};
template<std::size_t N> struct Packet {
    Ticket ticket;
    Id channel, lead;
    Block source;
    Payload<N> value;
};

template<std::size_t N> class Sender {
    Route route;
    Block next;
public:
    explicit Sender(Route r) noexcept : route(r),next(r.grant.first) {}
    Sender(const Sender&)=delete;
    Sender& operator=(const Sender&)=delete;
    // A jump skips unsent blocks permanently. Output unchanged on failure.
    [[nodiscard]] bool send(Block source,const Payload<N>& value,Packet<N>& out) noexcept {
        if (!route.valid() || source<next || source>last_block-route.lead) return false;
        out={route.grant.ticket,route.channel,route.lead,source,value};
        next=source+1;
        return true;
    }
};

enum class Result { ok, stale, late, early, duplicate, gap, invalid };

// One cooperative owner per local subscription. Keep accepting data even
// without a listener. Construct a fresh subscription for a new grant.
template<std::size_t N,std::size_t Slots>
class Receiver {
    static_assert(Slots && !(Slots&(Slots-1)) && Slots<=UINT32_MAX);
    // Only [next,next+Slots) can be occupied. Its indices are unique.
    // The cursor advances only when its cell is consumed or already empty.
    struct Cell { bool full; Payload<N> value; };
    Cell cells[Slots]{};
    Route route;
    Block next;
public:
    explicit Receiver(Route r,Block firstTarget) noexcept : route(r),next(firstTarget) {}
    Receiver(const Receiver&)=delete;
    Receiver& operator=(const Receiver&)=delete;
    Block cursor() const noexcept { return next; }

    [[nodiscard]] Result receive(const Packet<N>& p) noexcept {
        if (!route.valid() || next>last_block) return Result::invalid;
        if (!route.grant.ticket.matches(p.ticket) || p.channel!=route.channel ||
            p.lead!=route.lead || p.source<route.grant.first) return Result::stale;
        if (p.source>last_block-route.lead) return Result::invalid;
        Block target=p.source+route.lead;
        if (target<next) return Result::late;
        if (target-next>=Slots) return Result::early;
        auto& c=cells[target&(Slots-1)];
        if (c.full) return Result::duplicate;
        c.value=p.value;
        c.full=true;
        return Result::ok;
    }

    // Call once per effective block at its cut. A gap closes the interval
    // and clears output. Invalid calls leave output and cursor untouched.
    [[nodiscard]] Result take(Block target,Payload<N>& out) noexcept {
        if (!route.valid() || target!=next || target>last_block) return Result::invalid;
        auto& c=cells[next++&(Slots-1)];
        if (!c.full) {
            out={};
            return Result::gap;
        }
        out=c.value;
        c.full=false;
        return Result::ok;
    }
};
}
