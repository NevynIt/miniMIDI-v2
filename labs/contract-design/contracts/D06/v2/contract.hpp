#pragma once
#include <initializer_list>
#include <type_traits>
#include "../../D03R/final/contract.hpp"

namespace minimidi::timing {
using processing::Result;
using Cycles = std::uint32_t;

// Offline. Zero is unsupported. UINT32_MAX is reserved for timer saturation.
constexpr Cycles period(Cycles hz, Cycles rate) noexcept {
    const auto n=rate ? std::uint64_t(hz)*32/rate : 0;
    return n<UINT32_MAX ? Cycles(n) : 0;
}

// One typed operation on one stable mutable owner. The function includes
// binding and failure disposal. No copying ports or casting in the client.
class Entry {
    friend class Core;
    void* state;
    Result (*call)(void*,Block) noexcept;
    Cycles limit;

    // Check declared types before erasure. Invocability permits narrowing.
    template<class F,class T,class... A>
    static constexpr bool member =
        std::is_same_v<F,Result (T::*)(A...) noexcept> ||
        std::is_same_v<F,Result (T::*)(A...) const noexcept> ||
        std::is_same_v<F,Result (T::*)(A...) & noexcept> ||
        std::is_same_v<F,Result (T::*)(A...) const & noexcept>;
public:
    template<auto Run,class T>
    static constexpr Entry bind(T& object,Cycles inclusive) noexcept {
        using F=decltype(Run);
        if constexpr (std::is_member_function_pointer_v<F>) {
            static_assert(member<F,T> || member<F,T,Block>,
                          "bind a Result member taking () or (Block) noexcept on T");
        } else {
            static_assert(std::is_same_v<F,Result (*)(T&,Block) noexcept>,
                          "bind a Result function taking (T&, Block) noexcept");
        }
        static_assert(!std::is_same_v<std::integral_constant<F,Run>,
                                      std::integral_constant<F,nullptr>>,
                      "bind requires a non-null operation");
        return {&object, [](void* p,Block b) noexcept {
            auto& owner=*static_cast<T*>(p);
            if constexpr (!std::is_invocable_v<F,T&,Block>) return (owner.*Run)();
            else if constexpr (std::is_member_function_pointer_v<F>) return (owner.*Run)(b);
            else return Run(owner,b);
        },inclusive};
    }
private:
    constexpr Entry(void* p,Result (*f)(void*,Block) noexcept,Cycles n) noexcept
        :state(p),call(f),limit(n) {}
};

// Borrow fixed tables through quiescence. Empty list is {}.
class List {
    friend class Core;
    const Entry* data=nullptr;
    std::size_t count=0;
public:
    constexpr List()=default;
    template<std::size_t N>
    constexpr List(const Entry (&a)[N]) noexcept :data(a),count(N) {}

    // Offline RR check for one required turn, including one completion
    // block. Deferrals are the total per rotation, not per job.
    constexpr bool fitsLead(std::uint32_t deferrals,std::uint32_t delayFrames,
                            std::uint32_t leadFrames) const noexcept {
        if (!count || delayFrames>leadFrames) return false;
        const auto blocks=(leadFrames-delayFrames)/32;
        return deferrals<blocks && count<blocks-deferrals;
    }
};

struct Plan {
    Cycles hz,rate;
    Cycles pb,rr; // reserves, not observed averages
    Cycles service; // mandatory HAL, IRQ and residual contention allowance
    Cycles margin;  // dispatch, publication, timing uncertainty and guard
    List blocks,turns;
};

struct Report {
    const Entry* turn=nullptr; // actual RR call, including idle or failure
    Result rr=Result::idle;
    bool accepted=false, pbOver=false, deferred=false, rrOver=false;
    bool failed=false, late=false;
};

// Optional monitor for one required progress stream. Observe once at
// each block boundary, including deferrals. Idle need not mean progress.
// First deadline is inclusive. A late success reports the miss then rearms.
class Cadence {
    Block due;
    std::uint32_t gap;
public:
    constexpr Cadence(Block firstDue,std::uint32_t maxGap) noexcept
        :due(firstDue),gap(firstDue<=last_block ? maxGap : 0) {}
    [[nodiscard]] constexpr bool missed(Block block,bool progress) noexcept {
        if (!gap || block>last_block) return true;
        const bool loss=block>due || (block==due && !progress);
        if (progress) due=block+gap;
        return loss;
    }
};

// One serialized driver per core. Independent release clock, no shared
// cursor or implicit barrier. Prepare the complete group while stopped.
class Core {
    Block next=0;
    const Plan* plan=nullptr;
    std::size_t cursor=0;
    Cycles deadline=0;
    bool running=false;

    static bool valid(const Plan& p) noexcept {
        if (!period(p.hz,p.rate) ||
            std::uint64_t(p.pb)+p.rr+p.service+p.margin>period(p.hz,p.rate))
            return false;
        Cycles left=p.pb;
        for (auto list:{p.blocks,p.turns}) {
            if (list.count && !list.data) return false;
            for (std::size_t i=0;i<list.count;++i) {
                const auto& e=list.data[i];
                if (!e.limit) return false;
                for (std::size_t j=0;j<i;++j)
                    if (list.data[j].state==e.state) return false;
            }
        }
        for (std::size_t i=0;i<p.blocks.count;++i) {
            const auto cost=p.blocks.data[i].limit;
            if (cost>left) return false;
            left-=cost;
        }
        for (std::size_t i=0;i<p.turns.count;++i)
            if (p.turns.data[i].limit>p.rr) return false;
        return true;
    }
public:
    Core()=default;
    Core(const Core&)=delete;
    Core& operator=(const Core&)=delete;

    // Failure leaves all previous bindings intact. Plans must remain
    // immutable and live. Check aliases behind distinct contexts offline.
    template<std::size_t N>
    [[nodiscard]] static bool prepare(Core (&cores)[N],const Plan (&plans)[N],
                                       Block first=0) noexcept {
        if (first>last_block) return false;
        for (std::size_t i=0;i<N;++i) {
            const auto& p=plans[i];
            if (cores[i].running || p.rate!=plans[0].rate || !valid(p)) return false;
            for (std::size_t j=0;j<i;++j)
                for (auto a:{p.blocks,p.turns})
                    for (auto b:{plans[j].blocks,plans[j].turns})
                        for (std::size_t x=0;x<a.count;++x)
                            for (std::size_t y=0;y<b.count;++y)
                                if (a.data[x].state==b.data[y].state) return false;
        }
        for (std::size_t i=0;i<N;++i) {
            auto& c=cores[i];
            c.plan=&plans[i];
            c.deadline=period(plans[i].hz,plans[i].rate);
            c.next=first;
            c.cursor=0;
        }
        return true;
    }

    // elapsed() gives nondecreasing cycles from scheduled release, including
    // start lag. Saturate rather than wrapping. Measure again after all
    // external publication and service, even when there are no jobs.
    template<class Clock>
    [[nodiscard]] Report tick(Block block,Clock&& elapsed) noexcept {
        static_assert(std::is_same_v<decltype(elapsed()),Cycles>,
                      "clock must return saturated relative Cycles");
        Report r{};
        if (!plan || running || block!=next || block>last_block) return r;
        running=true;
        r.accepted=true;
        const auto& p=*plan;
        for (std::size_t i=0;i<p.blocks.count;++i) {
            const auto& e=p.blocks.data[i];
            const Cycles begin=elapsed();
            const auto status=e.call(e.state,block);
            const Cycles end=elapsed();
            if (end-begin>e.limit) r.pbOver=true;
            if (status!=Result::ok) r.failed=true;
        }
        if (p.turns.count) {
            const auto& e=p.turns.data[cursor];
            const Cycles begin=elapsed();
            if (r.pbOver || r.failed || begin>deadline-p.service-p.margin-e.limit) {
                r.deferred=true;
            } else {
                r.turn=&e;
                r.rr=e.call(e.state,block);
                r.rrOver=elapsed()-begin>e.limit;
                r.failed=r.rr!=Result::ok && r.rr!=Result::idle;
                if (++cursor==p.turns.count) cursor=0;
            }
        }
        ++next;
        r.late=elapsed()>deadline;
        running=false;
        return r;
    }
};
} // namespace minimidi::timing
