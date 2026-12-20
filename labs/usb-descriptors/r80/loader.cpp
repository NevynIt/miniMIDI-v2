// Fixed first stage. No GPIO, USB class drivers or second core here.
// Like Stack Boot R41, enter the selected image through its SDK vectors.
// RP2350 Arm vectors are at offset 0. No address translation is needed.
#include "board.hpp"
namespace {
void protect() {
    r80::armGuard(false);
}
PICO_RUNTIME_INIT_FUNC(protect, "00080");

[[noreturn]] void launch(const uint8_t* image) {
    auto vectors = reinterpret_cast<const uint32_t*>(image);
    unsigned sp = vectors[0], pc = vectors[1];
    (void)save_and_disable_interrupts();
    *reinterpret_cast<volatile uint32_t*>(0xe000e010u) = 0; // SysTick
    for (unsigned i = 0; i < 2; ++i) {
        reinterpret_cast<volatile uint32_t*>(0xe000e180u)[i] = ~0u;
        reinterpret_cast<volatile uint32_t*>(0xe000e280u)[i] = ~0u;
    }
    *reinterpret_cast<volatile uint32_t*>(0xe000ed94u) = 0;
    *reinterpret_cast<volatile uint32_t*>(0xe000ed08u) = uintptr_t(image);
    __asm volatile("msr msplim, %2\n msr msp, %0\n dsb\n isb\n cpsie i\n bx %1" ::"r"(sp), "r"(pc), "r"(0u)
                   : "memory");
    __builtin_unreachable();
}
} // namespace
int main() {
    r80::Flash flash;
    r80::Banks<r80::Flash> banks{flash};
    int slot = banks.choose();
    if (slot < 0)
        r80::reset(true);
    r80::armGuard(!banks.confirmed(slot));
    launch(flash.at(r80::base(slot)));
}
