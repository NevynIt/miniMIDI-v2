// Both slot images use this resident ABI. No USB, storage, GPIO or SDK calls.
#include <stdint.h>
typedef unsigned (*Service)(unsigned, unsigned, unsigned);
__attribute__((section(".entry"),noreturn))
void run(Service service, unsigned stalled) {
    // Execute the same note mapping at boot and during service.
    extern const uint16_t pitch[128][14];
    unsigned test = pitch[60][7];
    if (stalled || test != TEST) for (;;) __asm volatile("nop");
    unsigned key = 60;
    for (;;) {
        key = service(VERSION, key, pitch[key][7]) & 127;
    }
}
const uint16_t pitch[128][14] = {
#include "pitch.inc"
};
