#pragma once
#include <cstdint>
#include <cstddef>
#include <type_traits>

/// Use the minimidi namespace for the audio blocks, track and other library types.
namespace minimidi {
/// Store 32 frames of pulse-code modulation (PCM) audio for one channel. Each sample is a signed 16-bit value. Create a silent block with Pcm{}. When using a track, reserve one Pcm per slot and keep the array alive while the track uses it.
struct Pcm {
    /// The array holds samples in playback order. Reject indices outside 0 through 31 before accessing the array.
    std::int16_t sample[32];
    /// Add a signal to one writable sample. The mixer limits the sum to the range −32768 through 32767. Reject frame indices outside 0 through 31 before calling add. Limiting the signal cannot protect an invalid index. This operation neither checks bounds nor allocates memory.
    /// @param frame Zero-based frame from 0 through 31.
    /// @param signal Signed amplitude to add to the existing sample.
    void add(unsigned frame, std::int16_t signal) noexcept {
        const auto sum = std::int32_t(sample[frame]) + signal;
        sample[frame] = sum > 32767 ? 32767 : sum < -32768 ? -32768 : sum;
    }
};
/// A PCM block occupies exactly 64 bytes. Adjacent array elements start 64 bytes apart.
static_assert(sizeof(Pcm) == 64);

/// Count blocks from zero at the start of each performance. Divide the absolute frame number by 32 and discard the remainder.
using Block = std::uint64_t; // absolute frame / 32 within one performance
/// This is the largest block index a 64-bit frame clock can reach. The current block must leave room for Future blocks up to and including this limit.
constexpr Block last_block = UINT64_MAX >> 5;

/// Keep a previous hit available for a delay while you write the next hit into the same array. The caller owns the array. One owner must make all calls on the track. Begin processing only after prepare succeeds. For each processing job, get one pointer per input or output. Stop using those pointers before moving the track or sharing a block. Synchronize both handoff and completion outside the track. Wait for every callback, including duplicates, before reusing the track address.
/// @tparam Window Choose the data for one block, such as Pcm for one channel of audio. It must be trivial and copy-assignable, and its size must be a multiple of 64 bytes. Value initialization must produce an empty or silent interval.
/// @tparam Slots This is the number of windows in the array you supply. The count must be a power of two from 1 through INT32_MAX.
/// @tparam Future Reserve this many blocks ahead of the current block. Choose zero through Slots minus one.
template<class Window, std::size_t Slots, std::size_t Future>
class Track {
    /// With a nonzero power of two, the low bits of the block number select the slot. Reserving fewer than all slots for lookahead leaves a current block.
    static_assert(Slots && !(Slots & (Slots-1)) && Future < Slots);
    /// The slot count cannot exceed INT32_MAX. A window size divisible by 64 does not guarantee that the array starts on a 64-byte boundary.
    static_assert(Slots <= INT32_MAX && sizeof(Window)%64 == 0);
    /// Clearing a slot assigns a value-initialized window. The type must be trivial and copy assignable.
    static_assert(std::is_trivial_v<Window> && std::is_copy_assignable_v<Window>);
    /// The current block number starts at zero. Only a successful prepare or advance can change it.
    Block now = 0;
    /// This counter holds the last transfer number issued. Once it reaches its limit, the track cannot issue another ticket.
    Block serial = 0;
    /// Before prepare this pointer is null. After successful preparation it points to the first window in the caller’s array.
    Window* base = nullptr;
    /// Slot held by the outstanding transfer, or null while idle.
    Window* busy = nullptr;
    /// True while an external writer has exclusive access to the busy slot.
    bool receiving = false;

    /// Use the low bits of the block index to select a slot in the prepared array. This private calculation ignores transfer conflicts. Use read or edit to check availability.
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
        /// The future constant counts blocks reserved ahead. Zero means no block ahead is available.
        future = Future;
    /// This many slots remain for past blocks after reserving the current block and lookahead.
    static constexpr std::int64_t history = Slots-1-Future;
    /// Create an idle track with no array attached. Call prepare before accessing any slot.
    Track() = default;
    /// You cannot copy a track. A ticket identifies the particular track that issued it.
    /// The unnamed parameter would be the source track.
    Track(const Track&) = delete;
    /// You cannot assign another track over this one. Doing so could invalidate its storage and outstanding tickets.
    /// The unnamed parameter would be the source track.
    Track& operator=(const Track&) = delete;

    /// The first successful prepare will attach the array and fill every slot with silence or empty data. To play a lead-in, write it into the earlier slots after preparation. Keep the array alive and reserved exclusively for this track until the track and all transfers have finished. Even after cancellation, wait for the worker to stop accessing the data and for the owner to complete the transfer.
    /// @param storage The array must contain Slots windows. The caller keeps it alive and the track never frees it.
    /// @param start Choose the first block from zero through last_block minus Future.
    /// @return True on success. If the track is already prepared or start exceeds the limit, the call returns false and leaves the array unchanged. If the first start was too large, correct it and retry. A successful binding cannot be replaced.
    [[nodiscard]] bool prepare(Window (&storage)[Slots], Block start = 0) noexcept {
        if (base || start > last_block-Future) return false;
        for (auto& w : storage) w = Window{};
        base = storage;
        now = start;
        return true;
    }
    /// Read the current block number without advancing. Check the result of prepare to distinguish a track at block zero from one that has no storage yet.
    /// @return Absolute block, initially zero.
    Block current() const noexcept { return now; }
    /// Use read() for the current block or read(-1) for the previous block if the track has history. You can still read a block while an external reader borrows it. Check the pointer before using it. If it is null, skip this access. Check whether prepare succeeded, whether the offset fits and whether a transfer holds the block. Request a fresh pointer when the block is available. Finish using any local pointer before advancing or submitting a transfer.
    /// @param delta Count blocks from the current position. Zero selects the current block by default. The range is −history through +future.
    /// @return A pointer to the block for reading. A null pointer means the track is unprepared, the offset is out of range or a writer is replacing this block.
    const Window* read(std::int64_t delta = 0) const noexcept {
        auto p = locate(delta);
        return receiving && p == busy ? nullptr : p;
    }
    /// Change a block in place, for example to mix in an echo. Check the pointer before using it. If it is null, skip this access. Check whether prepare succeeded, whether the offset fits and whether a transfer holds the block. Request a fresh pointer when the block is available. Finish using any local pointer before advancing or submitting a transfer.
    /// @param delta Count blocks from the current position. Zero selects the current block by default. The range is −history through +future.
    /// @return A pointer to the block for writing. You get null before setup, outside the range or while a transfer holds that slot.
    Window* edit(std::int64_t delta = 0) noexcept {
        auto p = locate(delta);
        return p == busy ? nullptr : p;
    }
    /// Move to an absolute block number. Finish using local pointers before calling advance. If the move fails, check preparation and correct any target outside the permitted range before retrying. The track clears each slot that comes into range once, even if the jump spans the entire array. If a transfer prevents reuse, skip the affected work. After the reader or writer stops, have the owner confirm that complete accepted the ticket and retry with an updated clock reading.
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

    /// This ticket identifies one transfer. After the last access the worker returns it unchanged with the outcome to the owner. Only the owner calls track methods. Never invent a ticket to signal completion.
    struct Ticket {
        /// The track checks this address to reject tickets issued by another track. It identifies the track and gives the worker no permission to call methods.
        const Track* owner;
        /// Nonzero sequence number for a successful reservation. Zero marks failure.
        Block id;
    };
    /// Use data to access one block temporarily. If data is null, send nothing. The worker returns the original ticket and outcome after its last access. Only the owner calls complete.
    /// @tparam T The window type is const for a reader. A writer can change the window.
    template<class T> struct Transfer {
        /// Temporary pointer, null when no transfer started.
        T* data;
        /// After the last read or write the worker sends the unchanged ticket and outcome to the owner.
        Ticket ticket;
    };
    /// Lend one block to an external reader. Local reads may continue. Send the data pointer and ticket together. Allow time for the reader to finish and return the ticket. Synchronize both handoffs outside the track. After the last read, the reader returns the original ticket and outcome. Only the owner calls complete. Check that the track accepted the ticket before submitting another request, allowing conflicting access or advancing to or beyond the borrowed block plus history plus one. With five past blocks, a loan of block 0 must end before a move to 6 or later.
    /// @param delta Offset in blocks from −history through +future.
    /// @return A read-only pointer and a ticket. Stop using the pointer when the reader finishes. If data is null, submit nothing. Check preparation, the offset, any active transfer and whether the track has exhausted its ticket numbers. Only one transfer can run per track. After UINT64_MAX successful reservations the track refuses further requests because the ticket counter cannot wrap. Before replacing the track, finish all transfers and wait for every callback, including duplicates.
    Transfer<const Window> borrow(std::int64_t delta) noexcept {
        auto p = begin(delta,false);
        return {p,{this,p ? serial : 0}};
    }
    /// Give one writer exclusive access to replace a window. The track leaves the previous contents in place. The writer must fill every logical field or report failure. Pad short audio with silence and set event counts when the window holds events. To mix with existing audio, use edit. Synchronize both handoffs outside the track. After the writer stops, it returns the original ticket and outcome. The owner must confirm that complete accepted the ticket before reading the replacement or reusing the slot.
    /// @param delta Offset in blocks from −history through +future.
    /// @return A writable pointer and a ticket. Stop using the pointer when the writer finishes. If data is null, submit nothing. Check preparation, the offset, any active transfer and whether the track has exhausted its ticket numbers. Only one transfer can run per track. After UINT64_MAX successful reservations the track refuses further requests because the ticket counter cannot wrap. Before replacing the track, finish all transfers and wait for every callback, including duplicates.
    Transfer<Window> receive(std::int64_t delta) noexcept {
        auto p = begin(delta,true);
        return {p,{this,p ? serial : 0}};
    }
    /// Only the owner calls complete. Even after cancellation, synchronize with the reader or writer and confirm it has stopped using the slot first. Keep the slot reserved until the matching ticket is accepted. When the ticket matches and success is false, the track clears the slot for a failed receive and keeps its contents for a failed borrow.
    /// @param t The original ticket returned to the owner.
    /// @param success True only when the external operation succeeded.
    /// @return True when the track accepts the ticket, even if the operation failed. If the track is idle or the track address or sequence number differs, the call returns false without changing anything. A false result does not release a slot. If a request is still active, wait for its matching report.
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
