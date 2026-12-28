#pragma once
#include <cstdint>
#include <cstddef>
#include <type_traits>

/// This namespace groups the miniMIDI library interfaces, including audio windows.
namespace minimidi {
/// Store 32 frames of pulse-code modulation (PCM) audio for one channel. Each sample is a signed 16-bit value. Value initialization produces silence. Reserve one Pcm per slot and keep the array alive while the track uses it.
struct Pcm {
    /// The array holds samples in playback order. Use indices 0 through 31.
    std::int16_t sample[32];
    // Explicit saturating mix. As for indexing, frame must be below 32.
    /// Add a signal to one writable sample. The mixer limits the sum to the range −32768 through 32767. You must check the frame index first. This operation neither checks bounds nor allocates memory.
    /// @param frame Zero-based frame from 0 through 31.
    /// @param signal Signed amplitude to add to the existing sample.
    void add(unsigned frame, std::int16_t signal) noexcept {
        const auto sum = std::int32_t(sample[frame]) + signal;
        sample[frame] = sum > 32767 ? 32767 : sum < -32768 ? -32768 : sum;
    }
};
/// A PCM block occupies exactly 64 bytes. Adjacent array elements start 64 bytes apart.
static_assert(sizeof(Pcm) == 64);

/// This index identifies a block within one performance. Divide the absolute frame number by 32 and discard the remainder.
using Block = std::uint64_t; // absolute frame / 32 within one performance
/// This is the largest block index a 64-bit frame clock can reach. The current block must leave room for Future blocks up to and including this limit.
constexpr Block last_block = UINT64_MAX >> 5;

// One owner calls all methods. External agents receive only data and
// echo a ticket. Local views expire before advance or transfer submission.
// Window{} must represent a silent/empty interval.
/// Keep recent blocks available while you prepare future blocks in the same array. The caller owns the array. One owner must call all methods. Prepare the track once. Obtain each local view once per job per port and finish using it before advancing or submitting a transfer. Synchronize both handoff and completion outside the track. Wait for every callback, including duplicates, before reusing the track address.
/// @tparam Window The type stores one interval. It must be trivial and copy-assignable, and its size must be a multiple of 64 bytes. Value initialization must produce an empty or silent interval.
/// @tparam Slots Supply this many live windows. The count must be a power of two from 1 through INT32_MAX.
/// @tparam Future Reserve this many blocks ahead of the current block. Choose zero through Slots minus one.
template<class Window, std::size_t Slots, std::size_t Future>
class Track {
    /// A nonzero power of two permits masked indexing. Reserving fewer than all slots for lookahead leaves a current block.
    static_assert(Slots && !(Slots & (Slots-1)) && Future < Slots);
    /// The slot count cannot exceed INT32_MAX. A window size divisible by 64 does not guarantee that the array starts on a 64-byte boundary.
    static_assert(Slots <= INT32_MAX && sizeof(Window)%64 == 0);
    /// Clearing a slot assigns a value-initialized window. The type must be trivial and copy assignable.
    static_assert(std::is_trivial_v<Window> && std::is_copy_assignable_v<Window>);
    /// Absolute current block. Starts at zero and changes only on successful preparation or advancement.
    Block now = 0;
    /// Last issued transfer number. Never wrap or reuse a ticket within this track.
    Block serial = 0;
    /// This pointer stays null until preparation, then points to the first element of the caller’s array.
    Window* base = nullptr;
    /// Slot held by the outstanding transfer, or null while idle.
    Window* busy = nullptr;
    /// True while an external writer has exclusive access to the busy slot.
    bool receiving = false;

    /// Use the low bits of the block index to select a slot in the prepared array. The caller checks availability.
    /// @param b Absolute block, possibly wrapped for pre-roll.
    /// @return Non-owning slot pointer for immediate internal use.
    Window* cell(Block b) const noexcept { return base + (b & (Slots-1)); }
    /// Find the slot at a relative offset without checking for transfer conflicts. Unsigned arithmetic wraps positions before block zero into the ring.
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
    /// This many slots remain for past blocks after reserving the current block and lookahead.
    static constexpr std::int64_t history = Slots-1-Future;
    /// Create an idle track with no array attached. Call prepare before accessing any slot.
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
    /// Attach the array once and clear every slot. The owner may then fill the history before the first block to provide audio for pre-roll. Keep the array alive and reserved exclusively for this track until the track and all transfers have finished.
    /// @param storage Live array of Slots windows, never freed by the track.
    /// @param start Initial absolute block through last_block minus Future.
    /// @return True on success. If the track is already prepared or start exceeds the limit, the call returns false and leaves the array unchanged.
    [[nodiscard]] bool prepare(Window (&storage)[Slots], Block start = 0) noexcept {
        if (base || start > last_block-Future) return false;
        for (auto& w : storage) w = Window{};
        base = storage;
        now = start;
        return true;
    }
    /// Read the current block number without advancing. A result of zero can also mean that the track has yet to be prepared.
    /// @return Absolute block, initially zero.
    Block current() const noexcept { return now; }
    // Resolve once per job per port. Null means unavailable.
    /// Read one window. You can still read a window while an external reader borrows it. Finish using the view before advancing or submitting a transfer.
    /// @param delta Offset in blocks from −history through +future, default zero.
    /// @return Non-owning read view or null before setup, outside the range or during replacement of this slot.
    const Window* read(std::int64_t delta = 0) const noexcept {
        auto p = locate(delta);
        return receiving && p == busy ? nullptr : p;
    }
    /// Mix an echo or otherwise change a window in place. Finish using the view before advancing or submitting a transfer.
    /// @param delta Offset in blocks from −history through +future, default zero.
    /// @return Writable view or null before setup, outside the range or while a reader or writer holds this slot through a transfer.
    Window* edit(std::int64_t delta = 0) noexcept {
        auto p = locate(delta);
        return p == busy ? nullptr : p;
    }
    // Reconcile to a clock snapshot. Failure leaves all slots intact.
    /// Bring the track up to the requested block. Finish using local views first. The track clears each newly exposed slot once, up to Slots clears. If a transfer prevents reuse, skip the affected work. Once the agent stops, complete the transfer and retry with an updated clock reading.
    /// @param target Absolute block from current through last_block minus Future. An unchanged target clears nothing.
    /// @return False if the track is unprepared, the target is out of range or a transfer holds a slot needed for reuse. Failure leaves the track unchanged. Otherwise the call returns true.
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

    /// This ticket identifies one transfer. Return it unchanged after the external agent stops accessing the slot. Never invent a ticket to signal completion.
    struct Ticket {
        /// Track address used to reject foreign tickets.
        const Track* owner;
        /// Nonzero sequence number for a successful reservation. Zero marks failure.
        Block id;
    };
    /// A transfer pairs a temporary pointer with a ticket. Check data before sending work to an external agent. Return the ticket unchanged.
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
    /// Lend one block to an external reader. Local reads may continue. Send the data pointer and ticket together. Allow time for the reader to finish and return the ticket. Complete the transfer before another submission, conflicting access or an advance to the borrowed block plus history plus one.
    /// @param delta Offset in blocks from −history through +future.
    /// @return Read-only transfer valid until the reader stops. Null data means unavailable, busy or out of ticket numbers. Submit nothing in that case.
    Transfer<const Window> borrow(std::int64_t delta) noexcept {
        auto p = begin(delta,false);
        return {p,{this,p ? serial : 0}};
    }
    // Exclusive replacement. Retire before first read. Success requires
    // every logical field valid (pad short PCM with silence, set event
    // counts) or report failure. No initial clear. Use edit for overlays.
    /// Give one writer exclusive access to replace a window. The track leaves the previous contents in place. The writer must fill every logical field, padding short audio with silence, or report failure. To mix with existing audio, use edit. Synchronize and complete the transfer before reading the replacement.
    /// @param delta Offset in blocks from −history through +future.
    /// @return Writable transfer until the writer stops. Null data means unavailable, busy or out of ticket numbers. Submit nothing in that case.
    Transfer<Window> receive(std::int64_t delta) noexcept {
        auto p = begin(delta,true);
        return {p,{this,p ? serial : 0}};
    }
    // Only after confirmed quiescence, even on cancellation. Returns
    // ticket acceptance regardless of success. Failed input becomes empty.
    /// Complete a matching transfer only after synchronization confirms that the agent has stopped accessing the slot, even if you cancelled the operation. A failed receive clears the slot. A failed borrow preserves it.
    /// @param t Unmodified ticket echoed to the owner.
    /// @param success True only when the external operation succeeded.
    /// @return True when the track accepts the ticket, even if the operation failed. If the track is idle or the ticket belongs to another track or an earlier transfer, the call returns false without changing anything.
    [[nodiscard]] bool complete(Ticket t, bool success) noexcept {
        if (!busy || t.owner != this || t.id != serial) return false;
        if (receiving && !success) *busy = Window{};
        busy = nullptr;
        receiving = false;
        return true;
    }
private:
    /// Reserve a slot and increment the sequence number only on success. Each track allows one active transfer at a time, even when requests use different slots.
    /// @param delta Offset in blocks from −history through +future.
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
