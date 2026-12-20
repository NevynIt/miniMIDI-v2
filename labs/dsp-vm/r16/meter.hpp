#pragma once
#include "hardware/sync.h"
#include <cstdint>

extern "C" uint32_t __StackTop, __StackBottom, __end__;
extern "C" void *_sbrk(int);

inline unsigned heap() { return uintptr_t(_sbrk(0)) - uintptr_t(&__end__); }

// Seed only the unused space below the current MSP. Leave the guard and
// an extra 64 bytes below the current frame alone. Includes nested interrupts.
struct StackWatermark {
    static constexpr uint32_t mark = 0x7d36b24c;
    uintptr_t limit = 0;
    static constexpr unsigned margin = 64;
    static uintptr_t begin() { return uintptr_t(&__StackBottom) + margin; }
    __attribute__((noinline)) void paint() {
        auto irq = save_and_disable_interrupts();
        uintptr_t sp;
        __asm volatile("mrs %0, msp" : "=r"(sp));
        limit = sp - margin;
        for (auto p = begin(); p < limit; p += 4)
            *reinterpret_cast<volatile uint32_t *>(p) = mark;
        restore_interrupts(irq);
    }
    __attribute__((noinline)) unsigned peak() const {
        auto p = begin();
        while (p < limit && *reinterpret_cast<volatile uint32_t *>(p) == mark)
            p += 4;
        return uintptr_t(&__StackTop) - p;
    }
};
