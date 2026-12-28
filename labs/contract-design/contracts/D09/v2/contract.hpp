#pragma once
#include "../../D04R/final/contract.hpp"
#include "../../D06/final/contract.hpp"
#include <utility>

namespace minimidi::scripting {
using timing::Cycles;
using processing::Result;

// One private Lua continuation. One serialized owner, no calls from IRQ.
// A provider returns ready only after a safe suspension. Waiting additionally
// needs a matching external completion. Both return with shared resources free.
enum class Phase : std::uint8_t { ready, running, waiting, done, failed, detached };

template<class Provider>
class Task {
    Provider* owner;
    Cycles cutoff=0;
    Phase state=Phase::ready;

    Result run() noexcept {
        if (state==Phase::running) return Result::invalid;
        if (state!=Phase::ready) return Result::idle;
        state=Phase::running;
        // Exact signature prevents a narrowing conversion of the timer limit.
        constexpr Phase (Provider::*resume)(Cycles) noexcept = &Provider::resume;
        switch ((owner->*resume)(cutoff)) {
        case Phase::ready:   state=Phase::ready;   break;
        case Phase::waiting: state=Phase::waiting; break;
        case Phase::done:    state=Phase::done;    break;
        default: state=Phase::failed; return Result::fault;
        }
        return Result::ok;
    }
public:
    explicit Task(Provider& provider) noexcept :owner(&provider) {}
    Task(const Task&)=delete;
    Task& operator=(const Task&)=delete;

    Phase phase() const noexcept { return state; }

    // Only on a stopped or independent offline host. Zero means no live
    // grant. A count hook alone qualifies only for this path.
    [[nodiscard]] Result offline() noexcept {
        return cutoff ? Result::invalid : run();
    }
    // D06 turn. Frozen tasks cost an idle dispatch if still scheduled.
    [[nodiscard]] Result rr() noexcept {
        return cutoff ? run() : Result::idle;
    }

    // Stopped setup. Evidence covers the entire RR entry on this build.
    // reserve includes all non-execution costs and worst expiry-to-return.
    // A numeric fit does not establish that safe suspension is possible.
    [[nodiscard]] bool arm(calls::Bound<&Task::rr> evidence,
                           std::uint32_t build,Cycles reserve) noexcept {
        if (cutoff || state!=Phase::ready || !reserve || reserve>=evidence.cycles ||
            evidence.path!=calls::Path::service ||
            !evidence.fits(build,calls::Path::service,1,UINT32_MAX-1))
            return false;
        cutoff=evidence.cycles-reserve;
        return true;
    }

    // Between calls only. No cancellation of a running continuation.
    [[nodiscard]] bool freeze() noexcept {
        if (state==Phase::running || !owner) return false;
        cutoff=0;
        return true;
    }

    // Owner has correlated the response and installed a private copy.
    [[nodiscard]] bool wake() noexcept {
        if (state!=Phase::waiting) return false;
        state=Phase::ready;
        return true;
    }

    // After freezing, revoking ingress and quiescing the backend. Transfer
    // responsibility for offline disposal once. Never close Lua from rr().
    [[nodiscard]] Provider* take() noexcept {
        if (cutoff || state==Phase::running) return nullptr;
        state=Phase::detached;
        return std::exchange(owner,nullptr);
    }
};
}
