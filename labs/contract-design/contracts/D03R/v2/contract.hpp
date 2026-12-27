#pragma once
#include "../../D02/final/contract.hpp"

namespace minimidi {
namespace processing {
using Sample = std::int16_t;
using Count = std::uint16_t;
enum class Result : std::uint32_t { ok=0, idle=1, invalid=2, stopped=3, fault=4 };

// Owner recovery for each exclusive failed PB destination, before any
// reader, transfer or clock advance. Does not discharge note obligations.
inline void discard(Pcm& output) noexcept { output=Pcm{}; }
inline void discard(MidiWindow& output) noexcept { output.clear(); }

// Offline dimensions per job. One MIDI port here means one D02 window,
// potentially carrying many local route IDs. Count every selected job.
enum class Entries : Byte { pb, rr, both };
struct Work {
    static constexpr unsigned frames=32;
    Count voices, audioIn, audioOut, midiIn, midiOut;
    Entries entries;
    unsigned rate=48000; // selected build profile, frames per second
    constexpr unsigned maxEvents() const { return midiIn * MidiWindow::capacity; }
};

namespace detail {
template<class P, Entries = P::work.entries>
struct PortType { using type = typename P::Ports; };
template<class P>
struct PortType<P,Entries::rr> { struct type {}; };
}

// Provider contract for typed and native calls. Serialize PB, RR and lifecycle.
// Setup is value-initializable and copy-assignable. Keep it small. Processor
// is value-initializable and assignable from a fresh value. prepare checks
// static valid(config), copies Setup and resets state while stopped. Pin
// referenced assets through stop. Never touch retired assets from old state.
// Supply constexpr Work work, process(setup,block,ports) for PB and
// step(setup) for RR. No throws. PB returns ok (including silence), invalid before
// any mutation, or fault after a possible partial update. RR may also return
// idle for no progress. Job returns stopped when inactive.
template<class Processor>
class Job {
public:
    using Setup = typename Processor::Setup;
    using Ports = typename detail::PortType<Processor>::type;
    static constexpr Work work = Processor::work;
    static_assert(work.rate && (work.entries==Entries::pb || work.entries==Entries::both ||
        (work.entries==Entries::rr && !work.audioIn && !work.audioOut &&
         !work.midiIn && !work.midiOut)), "invalid rate or entry dimensions");
    Job() = default;
    Job(const Job&) = delete;
    Job& operator=(const Job&) = delete;

    [[nodiscard]] Result prepare(const Setup& config) noexcept {
        if (active || !Processor::valid(config)) return Result::invalid;
        setup=config;
        state=Processor{};
        active=true;
        return Result::ok;
    }
    // Owner supplies one coherent block in order. Ports expire on return.
    // No rollback: on any non-ok PB result discard each exclusively owned
    // output before further use, including delayed taps, or suppress every
    // use through retirement. Never replay a faulted block. Clean up note
    // ownership and prepare afresh. Use separate storage if originals must
    // survive. In-place requires the last use of the original input.
    [[nodiscard]] Result pb(Block block, const Ports& ports) noexcept {
        if (!active) return Result::stopped;
        static_assert(work.entries!=Entries::rr, "no PB entry");
        if (block>last_block) return Result::invalid;
        const auto result=state.process(static_cast<const Setup&>(setup),block,ports);
        if (result==Result::fault) active=false;
        return result;
    }
    [[nodiscard]] Result rr() noexcept {
        if (!active) return Result::stopped;
        static_assert(work.entries!=Entries::pb, "no RR entry");
        const auto result=state.step(static_cast<const Setup&>(setup));
        if (result==Result::fault) active=false;
        return result;
    }
    // Quiesce first. Clears Setup, retains state storage until reset.
    // Resources may retire after stop. No reset/destructor may access them.
    void stop() noexcept { active=false; setup={}; }
private:
    Setup setup{};
    Processor state{};
    bool active=false;
};

// Native v1. The loader supplies an aligned live Job and matching schemas.
// Non-null pointers of the wrong type are outside this trusted ABI.
extern "C" {
    typedef std::uint32_t Prepare(void*,const void*);
    typedef std::uint32_t Process(void*,std::uint64_t,const void*);
    typedef std::uint32_t Service(void*);
    typedef void Stop(void*);
}

// Emit once in a provider translation unit, passing a concrete Job alias.
// Mode is the lowercase token pb, rr or both. An rr-only provider needs
// neither Ports nor process. The selected entry set must match Work.
// Separate symbols avoid a selector or extra dispatch on the PB path.
#define MINIMIDI_JOB_V1(name, Type, mode) \
static_assert(Type::work.entries==minimidi::processing::Entries::mode, "entry mismatch"); \
extern "C" std::uint32_t name##_prepare(void* j,const void* s) { \
    if (!j || !s) return std::uint32_t(minimidi::processing::Result::invalid); \
    return std::uint32_t(static_cast<Type*>(j)->prepare(*static_cast<const Type::Setup*>(s))); \
} \
extern "C" void name##_stop(void* j) { if (j) static_cast<Type*>(j)->stop(); } \
MINIMIDI_DETAIL_##mode(name, Type)

#define MINIMIDI_DETAIL_pb(name, Type) \
extern "C" std::uint32_t name##_pb(void* j,std::uint64_t b,const void* p) { \
    if (!j || !p) return std::uint32_t(minimidi::processing::Result::invalid); \
    return std::uint32_t(static_cast<Type*>(j)->pb(b,*static_cast<const Type::Ports*>(p))); \
}

#define MINIMIDI_DETAIL_rr(name, Type) \
extern "C" std::uint32_t name##_rr(void* j) { \
    if (!j) return std::uint32_t(minimidi::processing::Result::invalid); \
    return std::uint32_t(static_cast<Type*>(j)->rr()); \
}

#define MINIMIDI_DETAIL_both(name, Type) \
MINIMIDI_DETAIL_pb(name, Type) \
MINIMIDI_DETAIL_rr(name, Type)

// Optional stable slots. Keep kernels and note ownership outside this index.
// Ranks are dense from 1 (oldest) to used. Zero means vacant. No age wrap.
template<Count N>
class Voices {
    static_assert(N>0, "empty voice bank");
    Count order[N]{};
    Count used=0;
public:
    static constexpr Count none=N;
    constexpr Count rank(Count i) const noexcept { return i<N ? order[i] : 0; }

    // Use vacancy first unless the caller directs a particular slot.
    constexpr Count vacant() const noexcept {
        for (Count i=0;i<N;++i) if (!order[i]) return i;
        return none;
    }
    // A non-mutating predicate selects eligible victims, e.g. tails.
    template<class Eligible>
    constexpr Count oldest(Eligible eligible) const noexcept {
        Count best=none;
        for (Count i=0;i<N;++i)
            if (order[i] && (best==none || order[i]<order[best]) && eligible(i))
                best=i;
        return best;
    }
    [[nodiscard]] constexpr bool finish(Count i) noexcept {
        const Count old=rank(i);
        if (!old) return false;
        for (auto& r:order) if (r>old) --r;
        order[i]=0;
        --used;
        return true;
    }
    // Start, explicitly replace, or refresh age on a transition.
    // Caller resolves ownership before replacement. Never moves DSP state.
    [[nodiscard]] constexpr bool start(Count i) noexcept {
        if (i>=N) return false;
        if (order[i]) (void)finish(i);
        order[i]=++used;
        return true;
    }
};
} // namespace processing
} // namespace minimidi
