#pragma once
#include "verified.hpp"

namespace atlas {
// One setup owner. All mutations run between render calls. Shared pages 0 and
// 1 stay put for the life of this bank. Page numbers never identify programs.
constexpr unsigned None = 255;
struct Slot {
    unsigned used = 0;
    uint8_t object = None, voices = 0;
};
struct Library {
    r35::Layout layout{};
    Slot slots[r35::Pages]{};
    Stage stage{};
    r35::Fix imports[2]{};
    unsigned current = None, next = None, object = None, after = 0, stamp = 0;
    unsigned loads = 0, hits = 0, evictions = 0, swaps = 0, links = 0, lastEvicted = None;
    bool ready = false, rendering = false, muted = false;
    unsigned serial = 0;
    struct Ticket {
        unsigned number, id;
    };
    Ticket inFlight{0, None};
    uint8_t *addr(unsigned i) const { return r35::arena + layout.run[i].start * r35::Page; }
    unsigned program(unsigned i) const { return i == None ? None : slots[i].object - 2; }
    bool pending() const { return object != None; }
    unsigned find(unsigned id) const {
        for (unsigned i = 0; i < r35::Pages; i++)
            if (slots[i].object == id)
                return i;
        return None;
    }
    Status cancel(Status reason = Status::Cancelled) {
        if (rendering)
            return Status::Busy;
        if (!ready && next != None) {
            layout.run[next] = {};
            slots[next] = {};
        }
        ready = false;
        object = next = None;
        return reason;
    }
    // Boundary only. Warm selections need no media or relocation.
    Status request(unsigned id, unsigned earliest) {
        if (rendering || pending())
            return Status::Busy;
        if (muted)
            return Status::Muted;
        if (id >= Programs)
            return Status::Format;
        ++serial;
        object = id + 2;
        after = earliest;
        next = find(object);
        ready = next != None;
        if (ready)
            ++hits;
        return Status::Ok;
    }
    bool commit(unsigned tick) {
        if (rendering || muted || !ready || int32_t(tick - after) < 0)
            return false;
        current = next;
        slots[current].used = ++stamp;
        ++swaps;
        cancel(Status::Ok);
        return true;
    }
    unsigned victim() const {
        unsigned best = None, occupied = 0;
        for (auto run : layout.run)
            occupied += run.pages;
        for (unsigned i = 2; i < r35::Pages; i++) {
            if (!layout.run[i].pages && occupied < r35::Pages)
                return i;
            // A run without an object belongs to a different R35 client.
            if (i == current || slots[i].object == None || slots[i].voices)
                continue;
            if (best == None || slots[i].used < slots[best].used)
                best = i;
        }
        return best;
    }
    unsigned wanted() const {
        if (!pending() || ready)
            return None;
        if (next == None)
            return object;
        return slots[Table].object == None ? Table : Shape;
    }
    // The setup owner can hand a single ticket and exclusive access to
    // stage to a worker. Queue transfer/completion must establish memory
    // visibility. No other thread touches that media or Stage until return.
    Ticket begin() {
        if (rendering || inFlight.id != None || wanted() == None)
            return {0, None};
        inFlight = {serial, wanted()};
        return inFlight;
    }
    template <class Media> Status service(Media &media) {
        if (rendering || inFlight.id != None)
            return Status::Busy;
        if (!pending() || ready)
            return Status::Ok;
        auto ticket = begin();
        return finish(ticket, stage.get(media, ticket.id));
    }
    Status finish(Ticket ticket, Status rc) {
        if (rendering)
            return Status::Busy;
        if (ticket.id == None || ticket.number != inFlight.number || ticket.id != inFlight.id)
            return Status::Cancelled;
        inFlight = {0, None};
        const auto id = ticket.id;
        if (serial != ticket.number || id != wanted())
            return Status::Cancelled;
        if (rc != Status::Ok)
            return cancel(rc);
        if (stage.row.id != id)
            return cancel(Status::Integrity);
        const bool root = id > Shape;
        const unsigned i = root ? victim() : id;
        if (i == None)
            return cancel(Status::NoRoom);
        if (layout.run[i].pages) {
            lastEvicted = program(i);
            ++evictions;
        } else if (layout.place(i, 1) != r35::Ok)
            return cancel(Status::NoRoom);
        std::memcpy(addr(i), stage.bytes, stage.row.bytes);
        ++loads;
        slots[i] = {};
        if (root) {
            next = i;
            for (unsigned j = 0; j < 2; j++)
                imports[j] = stage.fix(j);
        } else
            slots[i].object = id;
        if (slots[Table].object == None || slots[Shape].object == None)
            return Status::Ok;
        for (auto f : imports) {
            uint32_t dest = uint32_t(reinterpret_cast<uintptr_t>(addr(f.target) + f.add));
            std::memcpy(addr(next) + f.at, &dest, 4);
            ++links;
        }
#if defined(__arm__)
        __asm volatile("dsb sy\n isb sy" ::: "memory");
#endif
        slots[next].object = object;
        slots[next].used = ++stamp;
        ready = true;
        return Status::Ok;
    }
};
} // namespace atlas
