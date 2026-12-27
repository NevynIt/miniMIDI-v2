#pragma once
#include "../../D02/final/contract.hpp"
#include <type_traits>
#include <utility>

namespace minimidi::interaction {

// One owner, already in effective write order. Distinct unit tags prevent
// accidental binding of equal numeric ranges. No session or revision.
template<class Unit,std::int16_t Low,std::int16_t High>
class Value {
    static_assert(Low<=High);
    std::int16_t current=Low;
public:
    constexpr std::int16_t get() const noexcept { return current; }
    friend constexpr bool operator==(Value a,Value b) noexcept { return a.current==b.current; }
    [[nodiscard]] constexpr bool set(std::int32_t n) noexcept {
        if (n<Low || n>High) return false;
        current=static_cast<std::int16_t>(n);
        return true;
    }
};

// One per independently releasable gesture. Preserve the accepted target
// until its release is accepted. Retry without changing the mapping.
template<class Target>
class Held {
    static_assert(std::is_trivially_copyable_v<Target> &&
                  std::is_nothrow_default_constructible_v<Target> &&
                  std::is_trivially_copy_assignable_v<Target>);
    Target target{};
    bool down=false;
public:
    Held()=default;
    Held(const Held&)=delete;
    Held& operator=(const Held&)=delete;
    const Target* get() const noexcept { return down ? &target : nullptr; }
    [[nodiscard]] bool capture(const Target& value) noexcept {
        if (down) return false;
        target=value;
        down=true;
        return true;
    }
    template<class Send>
    [[nodiscard]] bool release(Send&& send) noexcept {
        static_assert(std::is_same_v<decltype(send(std::as_const(target))),bool>
                      && noexcept(send(std::as_const(target))));
        if (!down || !send(std::as_const(target))) return false;
        down=false;
        return true;
    }
};

// One per ordered ingress stream. Keep the endpoint and peer alive through
// retirement. Check the actual D02 session again at the owner boundary.
class Peer {
    void* endpoint;
    bool (*live)(void*,Session) noexcept;
    std::uint32_t generation=0,last=0;
    template<class,class,unsigned> friend class Edits;
public:
    template<class Stream>
    explicit Peer(Endpoint<Stream>& port) noexcept
        :endpoint(&port),live([](void* p,Session s) noexcept {
            return static_cast<Endpoint<Stream>*>(p)->access(s)!=nullptr;
        }) {}
    Peer(const Peer&)=delete;
    Peer& operator=(const Peer&)=delete;
};

enum class Result : std::uint8_t {
    queued, busy, duplicate, offline, idle, stale, refused, unchanged, applied, exhausted
};
struct Receipt {
    Session source;
    std::uint32_t sequence,revision;
    Result result;
};

// One small authoritative state per conflict domain. Resolve effects only
// from applied state. Serialize all access and do not reenter from reducers.
template<class State,class Intent,unsigned Depth>
class Edits {
    static_assert(Depth && Depth<=65535);
    static_assert(std::is_trivially_copyable_v<State> &&
                  std::is_trivially_copyable_v<Intent>);
    static_assert(std::is_trivially_copy_constructible_v<State> &&
                  std::is_trivially_copy_assignable_v<State> &&
                  std::is_nothrow_default_constructible_v<Intent> &&
                  std::is_trivially_copy_constructible_v<Intent> &&
                  std::is_trivially_copy_assignable_v<Intent>);
    struct Request {
        Peer* peer;
        Session source;
        std::uint32_t sequence,expected;
        Intent intent;
    };
    State current;
    std::uint32_t version=0;
    std::uint16_t head=0,count=0;
    Request fifo[Depth]{};
public:
    explicit Edits(const State& initial) noexcept :current(initial) {}
    Edits(const Edits&)=delete;
    Edits& operator=(const Edits&)=delete;
    const State& read() const noexcept { return current; }
    std::uint32_t revision() const noexcept { return version; }

    [[nodiscard]] Result submit(Peer& peer,Session source,std::uint32_t sequence,
                                std::uint32_t expected,const Intent& intent) noexcept {
        if (!peer.live(peer.endpoint,source)) return Result::offline;
        if (!sequence || (peer.generation==source.generation && sequence<=peer.last))
            return Result::duplicate;
        if (count==Depth) return Result::busy;
        unsigned tail=head+unsigned(count);
        if (tail>=Depth) tail-=Depth;
        fifo[tail]={&peer,source,sequence,expected,intent};
        peer.generation=source.generation;
        peer.last=sequence;
        ++count;
        return Result::queued;
    }

    // Use the same reducer for every step in this domain.
    // One FIFO request at its effective boundary. A pure reducer may
    // normalize the private candidate. False discards all its writes.
    template<bool (*Reduce)(State&,const Intent&) noexcept>
    [[nodiscard]] Receipt step() noexcept {
        // GCC 12 under UBSan can reject a direct function address comparison.
        using F=decltype(Reduce);
        static_assert(!std::is_same_v<std::integral_constant<F,Reduce>,
                                      std::integral_constant<F,nullptr>>,
                      "step requires a non-null reducer");
        static_assert(noexcept(std::as_const(current)==std::as_const(current)));
        if (!count) return {{},0,version,Result::idle};
        const auto& r=fifo[head];
        if (++head==Depth) head=0;
        --count;
        Result result;
        if (!r.peer->live(r.peer->endpoint,r.source)) result=Result::offline;
        else if (r.expected!=version) result=Result::stale;
        else if (version==UINT32_MAX) result=Result::exhausted;
        else {
            State candidate=current;
            if (!Reduce(candidate,r.intent)) result=Result::refused;
            else if (std::as_const(candidate)==std::as_const(current)) result=Result::unchanged;
            else {
                current=candidate;
                ++version;
                result=Result::applied;
            }
        }
        return {r.source,r.sequence,version,result};
    }
};

// Construct once per boot. Stop dispatch and quiesce devices before take.
// Only the first take transfers the working allocation back to its owner.
template<class Work>
class Startup {
    Work* work;
public:
    explicit Startup(Work& w) noexcept :work(&w) {}
    Startup(const Startup&)=delete;
    Startup& operator=(const Startup&)=delete;
    Work* get() const noexcept { return work; }
    [[nodiscard]] Work* take() noexcept { return std::exchange(work,nullptr); }
};
}
