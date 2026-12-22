#pragma once
#include "hardware/sync.h"
#include "phrase.hpp"
// One timestamp for the actual USB transaction. A grouped transfer gives
// each event in that transaction the same timestamp. Snapshot the counters
// after draining the take, never wait on the controller from the interrupt.
struct Marks {
    volatile unsigned length{}, bad{}, when[duet::limit]{};
    void add(unsigned bytes, unsigned t) {
        if (bytes % 4 || bytes > 64 || length + bytes / 4 > duet::limit) {
            ++bad;
            return;
        }
        for (unsigned i = 0; i < bytes / 4; ++i) {
            when[length] = t;
            ++length;
        }
    }
    void clear() {
        auto flags = save_and_disable_interrupts();
        length = 0;
        bad = 0;
        restore_interrupts(flags);
    }
};
static Marks marks;
