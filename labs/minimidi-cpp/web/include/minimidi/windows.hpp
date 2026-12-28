#pragma once
#include <cstdint>
#include <cstddef>
#include <type_traits>

/// Audio windows and the other miniMIDI library interfaces share this namespace.
namespace minimidi {
/// Store one channel of signed 16-bit audio for a 32-frame interval. Value initialization produces silence. Use one Pcm per slot and keep the backing array alive while the track uses it.
struct Pcm {
    /// Samples in playback order. Only indices 0 through 31 are valid.
    std::int16_t sample[32];
    // Explicit saturating mix. As for indexing, frame must be below 32.
    /// Mix into a writable sample, clipping the sum to −32768 through 32767. The caller must check the index before calling. No bounds check or allocation occurs.
    /// @param frame Zero-based frame from 0 through 31.
    /// @param signal Signed amplitude to add to the existing sample.
    void add(unsigned frame, std::int16_t signal) noexcept {
        const auto sum = std::int32_t(sample[frame]) + signal;
        sample[frame] = sum > 32767 ? 32767 : sum < -32768 ? -32768 : sum;
    }
};
/// A PCM block occupies exactly 64 bytes so successive blocks have a fixed byte stride.
static_assert(sizeof(Pcm) == 64);

/// Absolute block index within one performance. Divide the absolute frame number by 32 and discard the remainder.
using Block = std::uint64_t; // absolute frame / 32 within one performance
/// Largest block index representable by a 64-bit frame clock. Reserve space below it for all future slots.
constexpr Block last_block = UINT64_MAX >> 5;

// One owner calls all methods. External agents receive only data and
// echo a ticket. Local views expire before advance or transfer submission.
// Window{} must represent a silent/empty interval.
/// Keep a moving range of windows in caller-owned storage. One owner runs all methods. Prepare once, resolve views per job and drop them before advancing or submitting a transfer. Synchronize handoff and completion externally. Drain even duplicate callbacks before reusing the track address.
/// @tparam Window Trivial, copy-assignable interval whose size is a multiple of 64 bytes. Value initialization must mean empty or silent.
/// @tparam Slots Power of two from 1 through INT32_MAX. Supply this many live windows.
/// @tparam Future Number of writable lookahead blocks, from zero through Slots minus one.
template<class Window, std::size_t Slots, std::size_t Future>
class Track {
    /// A nonzero power of two permits masked indexing. Reserving fewer than all slots for lookahead leaves a current block.
    static_assert(Slots && !(Slots & (Slots-1)) && Future < Slots);
    /// Bound the slot count for signed offsets and keep each window stride a multiple of 64 bytes. This does not guarantee base alignment.
    static_assert(Slots <= INT32_MAX && sizeof(Window)%64 == 0);
    /// Clearing a slot assigns a value-initialized window. The type must be trivial and copy assignable.
    static_assert(std::is_trivial_v<Window> && std::is_copy_assignable_v<Window>);
    /// Absolute current block. Starts at zero and changes only on successful preparation or advancement.
    Block now = 0;
    /// Last issued transfer number. Never wrap or reuse a ticket within this track.
    Block serial = 0;
    /// First borrowed array element, null until preparation. The owner retains the storage.
    Window* base = nullptr;
    /// Slot held by the outstanding transfer, or null while idle.
    Window* busy = nullptr;
    /// True while an external writer has exclusive access to the busy slot.
    bool receiving = false;

    /// Map an absolute index to prepared storage by masking its low bits. The caller checks availability.
    /// @param b Absolute block, possibly wrapped for pre-roll.
    /// @return Non-owning slot pointer for immediate internal use.
    Window* cell(Block b) const noexcept { return base + (b & (Slots-1)); }
    /// Resolve a relative offset without checking transfer conflicts. Unsigned wrap maps pre-roll into the ring.
    /// @param delta Signed blocks from the current position.
    /// @return Internal slot pointer or null before preparation or outside the inclusive range from minus history through future.
    Window* locate(std::int64_t delta) const noexcept {
        if (!base || delta < -history || delta > std::int64_t(Future)) return nullptr;
        return cell(now + Block(delta));
    }
public:
    /// Total number of slots including the current block.
    static constexpr std::size_t slots = Slots,
        /// Maximum positive offset in blocks.
        future = Future;
    /// Number of readable past positions, after reserving the current block and lookahead.
    static constexpr std::int64_t history = Slots-1-Future;
    /// Construct an idle track without storage. Call prepare before accessing any slot.
    Track() = default;
    /// Copy construction is deleted. A second owner cannot share the same transfer identity.
    /// The unnamed parameter would be the source track.
    Track(const Track&) = delete;
    /// Assignment is deleted to protect outstanding tickets and storage bindings.
    /// The unnamed parameter would be the source track.
    /// @return No result is available because this operation is deleted.
    Track& operator=(const Track&) = delete;

    // Setup once with exclusively reserved live storage. Before epoch,
    // negative history is silent padding, also available for pre-roll.
    /// Bind once and clear every slot, including history before the first block. The owner may fill that history for pre-roll. Keep the array exclusively reserved until the track and all transfers have finished.
    /// @param storage Live array of Slots windows, never freed by the track.
    /// @param start Initial absolute block through last_block minus Future.
    /// @return True on success. A repeated call or excessive start returns false without modifying storage.
    [[nodiscard]] bool prepare(Window (&storage)[Slots], Block start = 0) noexcept {
        if (base || start > last_block-Future) return false;
        for (auto& w : storage) w = Window{};
        base = storage;
        now = start;
        return true;
    }
    /// Inspect the owner clock without changing it. Zero alone does not establish readiness.
    /// @return Absolute block, initially zero.
    Block current() const noexcept { return now; }
    // Resolve once per job per port. Null means unavailable.
    /// Read one slot. A concurrent outgoing borrow permits reads. Drop the view before advance or transfer submission.
    /// @param delta Block offset from minus history through future, default zero.
    /// @return Non-owning read view or null before setup, outside the range or during replacement of this slot.
    const Window* read(std::int64_t delta = 0) const noexcept {
        auto p = locate(delta);
        return receiving && p == busy ? nullptr : p;
    }
    /// Modify a slot in place, for example to mix an echo. Drop the view before advance or transfer submission.
    /// @param delta Block offset from minus history through future, default zero.
    /// @return Writable view or null before setup, outside the range or while either transfer holds this slot.
    Window* edit(std::int64_t delta = 0) noexcept {
        auto p = locate(delta);
        return p == busy ? nullptr : p;
    }
    // Reconcile to a clock snapshot. Failure leaves all slots intact.
    /// Move the owner clock forward. Clear each newly exposed slot once, at most Slots clears. Drop views first. If recycling conflicts with a transfer, skip affected work, retire it and retry with a fresh clock snapshot.
    /// @param target Absolute block from current through last_block minus Future. An unchanged target clears nothing.
    /// @return False without mutation before setup, outside that range or if a busy slot would be reused. Otherwise true.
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

    /// Return this identity unchanged after the external agent stops accessing the slot. Never manufacture a completion.
    struct Ticket {
        /// Track address used to reject foreign tickets.
        const Track* owner;
        /// Nonzero sequence number for a successful reservation. Zero marks failure.
        Block id;
    };
    /// Pair temporary access with the identity needed to retire it. Check data before dispatch and echo the ticket unchanged.
    /// @tparam T Qualified window type, const for a reader and mutable for a writer.
    template<class T> struct Transfer {
        /// Temporary pointer, null when no transfer started.
        T* data;
        /// Identity to echo after all access ends.
        Ticket ticket;
    };
    // At most one transfer per track, even for disjoint slots. Null data
    // means no submission. Borrow permits concurrent reads only.
    // Plan retirement (including service and return publication) before
    // the next submission, conflicting access or advance to borrowed
    // block + history + 1. On a miss skip affected work and catch up later.
    // Synchronize publication in both directions. Echo tickets unchanged.
    // Drain every callback including duplicates before track address reuse.
    /// Lend one block for external reading. Local reads may continue. Publish data and the ticket together. Retire before conflicting work or before advancing to the borrowed block plus history plus one.
    /// @param delta Block offset from minus history through future.
    /// @return Read-only transfer valid until the reader stops. Null data means unavailable, busy or out of ticket numbers. Submit nothing in that case.
    Transfer<const Window> borrow(std::int64_t delta) noexcept {
        auto p = begin(delta,false);
        return {p,{this,p ? serial : 0}};
    }
    // Exclusive replacement. Retire before first read. Success requires
    // every logical field valid (pad short PCM with silence, set event
    // counts) or report failure. No initial clear. Use edit for overlays.
    /// Reserve exclusive replacement without clearing first. The writer must fill every logical field, padding short audio with silence, or report failure. Use edit for overlays. Synchronize and retire before reading.
    /// @param delta Block offset from minus history through future.
    /// @return Writable transfer until the writer stops. Null data means unavailable, busy or out of ticket numbers. Submit nothing in that case.
    Transfer<Window> receive(std::int64_t delta) noexcept {
        auto p = begin(delta,true);
        return {p,{this,p ? serial : 0}};
    }
    // Only after confirmed quiescence, even on cancellation. Returns
    // ticket acceptance regardless of success. Failed input becomes empty.
    /// Retire a matching transfer only after synchronized quiescence, even on cancellation. Failed replacement clears the slot. A failed borrow preserves it.
    /// @param t Unmodified ticket echoed to the owner.
    /// @param success True only when the external operation succeeded.
    /// @return True if the ticket was accepted regardless of success. Idle, foreign or stale tickets return false without changes.
    [[nodiscard]] bool complete(Ticket t, bool success) noexcept {
        if (!busy || t.owner != this || t.id != serial) return false;
        if (receiving && !success) *busy = Window{};
        busy = nullptr;
        receiving = false;
        return true;
    }
private:
    /// Reserve one slot and increment the serial only on success. Only one transfer may be active even across distinct slots.
    /// @param delta Relative block from minus history through future.
    /// @param input True for exclusive replacement, false for reading.
    /// @return Reserved slot until completion, or null if unprepared, out of range, busy or serial numbers are exhausted.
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
