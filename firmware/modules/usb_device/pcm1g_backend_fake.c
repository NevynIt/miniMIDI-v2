#include "core.h"

bool p1_platform_init(mm_pcm1 *d)
{
    d->fake_hw.stable = true;
    d->gate.cookie = UINT64_C(0xb92f57d014213875);
    return true;
}
void p1_platform_task(mm_pcm1 *d) { (void)d; }
uint64_t p1_platform_us(mm_pcm1 *d) { return d->fake_us; }
uint32_t p1_platform_lock(void) { return 0; }
void p1_platform_unlock(uint32_t key) { (void)key; }
struct p1_hw p1_platform_hw(mm_pcm1 *d) { return d->fake_hw; }
