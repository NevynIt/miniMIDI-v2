#pragma once
#include <cstdint>
#include <type_traits>

namespace minimidi::calls {

// Bind evidence to a concrete free function or member without wrapping it.
// Use constexpr declarations in the planner. Call the original function.
// A block-qualified closure may also run on service under the same profile.
enum class Path { block, service };

template<auto Entry>
struct Bound {
    using F = decltype(Entry);
    static_assert(std::is_function_v<std::remove_pointer_t<F>> ||
                  std::is_member_function_pointer_v<F>, "expected a function");
    static_assert(!std::is_same_v<std::integral_constant<F,Entry>,
                                  std::integral_constant<F,nullptr>>, "missing entry");

    std::uint32_t profile; // nonzero key into the prepared build evidence
    Path path;
    std::uint32_t limit;   // max units per invocation (1 for fixed work)
    std::uint32_t cycles;  // start with exclusive cost, zero is unqualified

    // Check an invocation against its caller. Charge full cost even for
    // smaller requests. A missing proof never fits, even with spare budget.
    constexpr bool fits(std::uint32_t build, Path caller, std::uint64_t units,
                        std::uint32_t available) const noexcept {
        return profile && profile==build && limit && units<=limit &&
               cycles && cycles<=available &&
               (caller==Path::block || caller==Path::service) &&
               (path==Path::block || (path==Path::service && caller==Path::service));
    }

    // Declare one synchronous edge with its worst workload and multiplicity.
    // Use the child's inclusive bound. Reject overflow instead of wrapping.
    // Returns a new total without retaining edges. Independently check
    // the linked call graph for missing edges and incorrect counts.
    template<auto Child>
    [[nodiscard]] constexpr Bound including(Bound<Child> child, std::uint64_t units,
                                            std::uint64_t calls=1) const noexcept {
        Bound total=*this;
        if (!cycles || !calls || !child.fits(profile,path,units,UINT32_MAX) ||
            calls>(UINT32_MAX-cycles)/child.cycles)
            total.cycles=0;
        else
            total.cycles+=std::uint32_t(calls)*child.cycles;
        return total;
    }
};

// Infallible direct functions may return an ordinary value or void.
// ok is complete. accepted transfers a request. busy takes nothing.
enum class Status : std::uint32_t {
    ok, accepted, busy, pending, idle, invalid, stale, failed, exhausted
};

// Small fixed descriptor pool. Single serialized owner ONLY. A worker gets
// a copied request and ticket via a separate synchronized handoff. It never
// touches this object. Caller pins any referenced resources until quiescent
// completion and consumption. No ticket may survive its queue lifetime.
// Use small value records, never copy payload ranges through this API.
template<class Request,class Reply,unsigned N>
class Queue {
    static_assert(N>0 && N<=65535);
    template<class T> static constexpr bool record=std::is_trivially_copyable_v<T> &&
        std::is_nothrow_default_constructible_v<T> &&
        std::is_trivially_copy_assignable_v<T>;
    static_assert(record<Request> && record<Reply>);
    enum class Phase : std::uint8_t { free, queued, active, ready, error };
    struct Slot {
        Reply output;
        std::uint32_t sequence;
        Request input;
        Phase phase;
    };
    Slot slots[N]{};
    std::uint32_t serial=0;
public:
    static constexpr unsigned capacity=N;
    Queue()=default;
    Queue(const Queue&)=delete;
    Queue& operator=(const Queue&)=delete;
    class Ticket {
        friend class Queue;
        const Queue* owner=nullptr;
        std::uint32_t sequence=0;
        std::uint16_t index=0;
    };

    // Use distinct ticket storage for each live request. Acceptance writes
    // out even if it held your only handle to an earlier result.
    // At most N probes. On refusal neither ticket nor queue changes.
    [[nodiscard]] Status submit(const Request& request,Ticket& out) noexcept {
        if (serial==UINT32_MAX) return Status::exhausted;
        for (unsigned i=0;i<N;++i) {
            auto& s=slots[i];
            if (s.phase!=Phase::free) continue;
            s.input=request;
            s.sequence=++serial;
            s.phase=Phase::queued;
            out.owner=this;
            out.sequence=serial;
            out.index=std::uint16_t(i);
            return Status::accepted;
        }
        return Status::busy;
    }

    // One FIFO dispatch. Reserve downstream capacity first. Separate output
    // storage for each live ticket. Idle leaves outputs untouched.
    // Shutdown outside PB: stop admission, start queued items in FIFO
    // order and fail each without launching. Do not fail a queued ticket.
    [[nodiscard]] Status start(Request& request,Ticket& echo) noexcept {
        unsigned first=N;
        for (unsigned i=0;i<N;++i)
            if (slots[i].phase==Phase::queued &&
                (first==N || slots[i].sequence<slots[first].sequence)) first=i;
        if (first==N) return Status::idle;
        auto& s=slots[first];
        s.phase=Phase::active;
        request=s.input;
        echo.owner=this;
        echo.sequence=s.sequence;
        echo.index=std::uint16_t(first);
        return Status::ok;
    }

    // Only after confirmed retirement of worker access and visibility of
    // the bytes. Failure also requires quiescence. Out-of-order is fine.
    // After launch refusal fail the active ticket. Drain all terminal
    // tickets via poll. Separately complete any D01 transfer, even on
    // failure. Freeing a queue slot cannot release that reservation.
    [[nodiscard]] Status finish(Ticket ticket,const Reply& reply) noexcept {
        Slot* s=find(ticket);
        if (!s || s->phase!=Phase::active) return Status::stale;
        s->output=reply;
        s->phase=Phase::ready;
        return Status::ok;
    }
    [[nodiscard]] Status fail(Ticket ticket) noexcept {
        Slot* s=find(ticket);
        if (!s || s->phase!=Phase::active) return Status::stale;
        s->phase=Phase::error;
        return Status::ok;
    }

    // Later owner turn. ok copies the result. failed returns no data.
    // Either consumes the ticket. All other results leave outputs untouched.
    [[nodiscard]] Status poll(Ticket ticket,Reply& out) noexcept {
        Slot* s=find(ticket);
        if (!s) return Status::stale;
        if (s->phase==Phase::queued || s->phase==Phase::active) return Status::pending;
        const bool ready=s->phase==Phase::ready;
        if (ready) out=s->output;
        s->phase=Phase::free;
        return ready ? Status::ok : Status::failed;
    }
private:
    Slot* find(Ticket t) noexcept {
        if (t.owner!=this) return nullptr;
        auto& s=slots[t.index];
        return s.phase!=Phase::free && s.sequence==t.sequence ? &s : nullptr;
    }
};

} // namespace minimidi::calls
