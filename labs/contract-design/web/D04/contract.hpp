#pragma once
#include "../../D03/final/contract.hpp"

namespace minimidi::calls {
using processing::Clip;

// ok is complete. accepted transfers a request. busy takes nothing.
// No exceptions, allocation, waits or implicit scheduler entries.
// Serialize each mutable object on its owner, including all reads.
enum class Status : std::uint32_t {
    ok, accepted, busy, pending, idle, invalid, stale, failed, exhausted, absent, late
};

// Local unipolar Q1.15 trim. Sample once for a whole Gain block.
// Cross-owner control arrives as an ordered action before that snapshot.
class Trim {
    processing::Sample value=0;
public:
    processing::Sample get() const noexcept { return value; }
    [[nodiscard]] Status set(std::int32_t q15) noexcept {
        if (q15<0 || q15>32767) return Status::invalid;
        value=processing::Sample(q15);
        return Status::ok;
    }
};

// Optional native export. Resolve per target and schema, pass a live Trim.
// No other operation pays for an import slot.
// Define MINIMIDI_EXPORT_TRIM_V1 before inclusion in one provider TU.
extern "C" std::uint32_t minimidi_trim_set_v1(void*,std::int32_t) noexcept;
#ifdef MINIMIDI_EXPORT_TRIM_V1
extern "C" std::uint32_t minimidi_trim_set_v1(void* context,std::int32_t q15) noexcept {
    return std::uint32_t(context ? static_cast<Trim*>(context)->set(q15) : Status::invalid);
}
#endif

// Exactly one D01 mono block to signed little-endian 24-bit PCM.
// Separate, nonoverlapping objects. Keep all 16 significant bits.
struct Packed24 { Byte bytes[32*3]; };
inline void pack(const Pcm& source, Packed24& dest) noexcept {
    Byte* p=dest.bytes;
    for (auto sample:source.sample) {
        const auto word=std::uint16_t(sample);
        *p++=0;
        *p++=Byte(word);
        *p++=Byte(word>>8);
    }
}

// One index selects a complete, already admitted wiring plan. Start at 0.
// Request during a tick. Engine calls boundary once before the next tick's
// readers. No MIDI injection, ramp, validation of graphs or note tracking.
template<unsigned Choices>
class Routes {
    static_assert(Choices>0 && Choices<=256);
    Byte selected=0, next=0;
    bool waiting=false;
public:
    Byte current() const noexcept { return selected; }
    [[nodiscard]] Status request(unsigned choice) noexcept {
        if (choice>=Choices) return Status::invalid;
        if (waiting) return Status::busy;
        if (choice==selected) return Status::ok;
        next=Byte(choice);
        waiting=true;
        return Status::accepted;
    }
    Byte boundary() noexcept {
        if (waiting) { selected=next; waiting=false; }
        return selected;
    }
};

// Stable index in a prepared, pinned D03 bank. No file or name search.
// An explicit zero-length entry is musical silence. Invalid leaves out alone.
[[nodiscard]] inline Status lookup(const processing::Kit& bank,unsigned key,Clip& out) noexcept {
    if (!bank.clips || bank.count>128 || key>=bank.count) return Status::invalid;
    const auto c=bank.clips[key];
    if (c.frames && !c.data) return Status::invalid;
    out=c;
    return c.frames ? Status::ok : Status::absent;
}

// Small fixed descriptor pool. Single serialized owner ONLY. A worker gets
// a copied request and ticket via a separate synchronized handoff. It never
// touches this object. Caller pins any referenced resources until quiescent
// completion and consumption. No ticket may survive its queue lifetime.
// Use small value records, never copy payload ranges through this API.
template<class Request,class Reply,unsigned N>
class Queue {
    static_assert(N>0 && N<=65535);
    template<class T> static constexpr bool record=std::is_trivial_v<T> &&
        std::is_copy_assignable_v<T>;
    static_assert(record<Request> && record<Reply>);
    enum class Phase : Byte { free, queued, active, ready, error };
    struct Slot {
        Reply output;
        std::uint32_t sequence;
        Request input;
        Phase phase;
    };
    Slot slots[N]{};
    std::uint32_t serial=0;
public:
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

// A load key is a local Kit index in one immutable catalog generation.
// Resolve stable identities and validate the original wide key against
// bank.count before narrowing to Byte. Keep PCM pinned through D03 stop
// and the last use by every reader and transfer, even after consumption.
template<unsigned N>
using Loads=Queue<Byte,Clip,N>;

// Use a fresh candidate. Unlike poll, atHit clears out on every error,
// including stale. Malformed terminal replies are consumed as invalid.
// One decision at the prepared hit boundary. Never replay a missed hit.
// Pending work stays pinned. Drain it later via poll. Only a separate
// future hit may use that result. Prepare a fresh Kit before D03 playback.
template<unsigned N>
[[nodiscard]] Status atHit(Loads<N>& loads,typename Loads<N>::Ticket ticket,
                           Clip& out) noexcept {
    const auto status=loads.poll(ticket,out);
    if (status==Status::ok && (!out.frames || out.data))
        return out.frames ? Status::ok : Status::absent;
    out={};
    if (status==Status::pending) return Status::late;
    return status==Status::ok ? Status::invalid : status;
}
}
