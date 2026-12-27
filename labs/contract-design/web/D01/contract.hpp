#pragma once
#include <cstdint>
#include <cstddef>
#include <type_traits>

namespace minimidi {
struct Pcm {
    std::int16_t sample[32];
    // Explicit saturating mix. As for indexing, frame must be below 32.
    void add(unsigned frame, std::int16_t signal) noexcept {
        const auto sum = std::int32_t(sample[frame]) + signal;
        sample[frame] = sum > 32767 ? 32767 : sum < -32768 ? -32768 : sum;
    }
};
static_assert(sizeof(Pcm) == 64);

using Block = std::uint64_t; // absolute frame / 32 within one performance
constexpr Block last_block = UINT64_MAX >> 5;

// One owner calls all methods. External agents receive only data and
// echo a ticket. Local views expire before advance or transfer submission.
// Window{} must represent a silent/empty interval.
template<class Window, std::size_t Slots, std::size_t Future>
class Track {
    static_assert(Slots && !(Slots & (Slots-1)) && Future < Slots);
    static_assert(Slots <= INT32_MAX && sizeof(Window)%64 == 0);
    static_assert(std::is_trivial_v<Window> && std::is_copy_assignable_v<Window>);
    Block now = 0;
    Block serial = 0;
    Window* base = nullptr;
    Window* busy = nullptr;
    bool receiving = false;

    Window* cell(Block b) const noexcept { return base + (b & (Slots-1)); }
    Window* locate(std::int64_t delta) const noexcept {
        if (!base || delta < -history || delta > std::int64_t(Future)) return nullptr;
        return cell(now + Block(delta));
    }
public:
    static constexpr std::size_t slots = Slots, future = Future;
    static constexpr std::int64_t history = Slots-1-Future;
    Track() = default;
    Track(const Track&) = delete;
    Track& operator=(const Track&) = delete;

    // Setup once with exclusively reserved live storage. Before epoch,
    // negative history is silent padding, also available for pre-roll.
    [[nodiscard]] bool prepare(Window (&storage)[Slots], Block start = 0) noexcept {
        if (base || start > last_block-Future) return false;
        for (auto& w : storage) w = Window{};
        base = storage;
        now = start;
        return true;
    }
    Block current() const noexcept { return now; }
    // Resolve once per job per port. Null means unavailable.
    const Window* read(std::int64_t delta = 0) const noexcept {
        auto p = locate(delta);
        return receiving && p == busy ? nullptr : p;
    }
    Window* edit(std::int64_t delta = 0) noexcept {
        auto p = locate(delta);
        return p == busy ? nullptr : p;
    }
    // Reconcile to a clock snapshot. Failure leaves all slots intact.
    [[nodiscard]] bool advance(Block target) noexcept {
        if (!base || target < now || target > last_block-Future) return false;
        const Block elapsed = target-now;
        const Block count = elapsed < Slots ? elapsed : Slots;
        if (busy) {
            const auto first = (now+Future+1) & (Slots-1);
            const auto distance = (std::size_t(busy-base)-first) & (Slots-1);
            if (distance < count) return false;
        }
        for (Block i=0; i<count; ++i) *cell(now+Future+1+i) = Window{};
        now = target;
        return true;
    }

    struct Ticket { const Track* owner; Block id; };
    template<class T> struct Transfer { T* data; Ticket ticket; };
    // At most one transfer per track, even for disjoint slots. Null data
    // means no submission. Borrow permits concurrent reads only.
    // Plan retirement (including service and return publication) before
    // the next submission, conflicting access or advance to borrowed
    // block + history + 1. On a miss skip affected work and catch up later.
    // Synchronize publication in both directions. Echo tickets unchanged.
    // Drain every callback including duplicates before track address reuse.
    Transfer<const Window> borrow(std::int64_t delta) noexcept {
        auto p = begin(delta,false);
        return {p,{this,p ? serial : 0}};
    }
    // Exclusive replacement. Retire before first read. Success requires
    // every logical field valid (pad short PCM with silence, set event
    // counts) or report failure. No initial clear. Use edit for overlays.
    Transfer<Window> receive(std::int64_t delta) noexcept {
        auto p = begin(delta,true);
        return {p,{this,p ? serial : 0}};
    }
    // Only after confirmed quiescence, even on cancellation. Returns
    // ticket acceptance regardless of success. Failed input becomes empty.
    [[nodiscard]] bool complete(Ticket t, bool success) noexcept {
        if (!busy || t.owner != this || t.id != serial) return false;
        if (receiving && !success) *busy = Window{};
        busy = nullptr;
        receiving = false;
        return true;
    }
private:
    Window* begin(std::int64_t delta, bool input) noexcept {
        if (busy || serial == UINT64_MAX) return nullptr;
        busy = locate(delta);
        if (busy) {
            ++serial;
            receiving = input;
        }
        return busy;
    }
};
} // namespace minimidi
