#pragma once
#include "player.hpp"

// Proposed 8 MiB secondary cache, exercised on the host. One instance per
// verified palette, invalidated on rebind. PCM is copied into internal pages
// before publication. No external pointer or hash lookup in the audio path.
namespace palette {
using namespace samples;
struct Store {
    static constexpr unsigned Slots = 4032, Buckets = 4096;
    static constexpr uint16_t None = 0xffff;
    struct Slot {
        Request key;
        uint16_t link, newer, older;
        uint8_t bytes[PageBytes];
    };
    Slot slots[Slots];
    uint16_t buckets[Buckets], oldest, newest, count, pinned;

    void clear() {
        std::fill_n(buckets, Buckets, None);
        oldest = newest = None;
        count = pinned = 0;
    }
    static unsigned bucket(Request q) {
        return ((q.offset >> 10) ^ (q.offset >> 21) ^ (q.file * 2654435761u)) & (Buckets - 1);
    }
    void remove(uint16_t i) {
        auto &s = slots[i];
        if (s.older == None)
            oldest = s.newer;
        else
            slots[s.older].newer = s.newer;
        if (s.newer == None)
            newest = s.older;
        else
            slots[s.newer].older = s.older;
    }
    void touch(uint16_t i) {
        auto &s = slots[i];
        s.newer = None;
        s.older = newest;
        if (newest != None)
            slots[newest].newer = i;
        else
            oldest = i;
        newest = i;
    }
    const uint8_t *get(Request q) {
        for (auto i = buckets[bucket(q)]; i != None; i = slots[i].link) {
            auto &k = slots[i].key;
            if (k.file == q.file && k.offset == q.offset && k.size == q.size) {
                if (i >= pinned && i != newest) {
                    remove(i);
                    touch(i);
                }
                return slots[i].bytes;
            }
        }
        return nullptr;
    }
    // Insert only after a completed, bounded fill. Pinned pages are a fixed
    // prefix set at arm time. Never spend the last stream slot on a pin.
    bool put(Request q, const uint8_t *src, unsigned n, bool pin = false) {
        if (!src || !n || n != q.size || n > PageBytes ||
            (pin && (pinned != count || count + 1u >= Slots)))
            return false;
        if (get(q))
            return true;
        uint16_t i;
        if (count == Slots) {
            i = oldest;
            remove(i);
            auto *link = &buckets[bucket(slots[i].key)];
            while (*link != i)
                link = &slots[*link].link;
            *link = slots[i].link;
        } else
            i = count++;
        auto &s = slots[i];
        s.key = q;
        memcpy(s.bytes, src, n);
        auto &head = buckets[bucket(q)];
        s.link = head;
        head = i;
        if (pin)
            ++pinned;
        else
            touch(i);
        return true;
    }
};
static_assert(sizeof(Store) <= 8u * 1024 * 1024);
} // namespace palette
