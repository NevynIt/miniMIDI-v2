#include "core.h"

bool p1_platform_init(mm_pcm1 *d)
{
    d->fake_hw.stable = true;
    d->fake_clock = true;
    d->withdrawal.chip_id = UINT32_C(0x20002927);
    d->withdrawal.revision = 2;
    d->withdrawal.sys_khz = 125000;
    d->withdrawal.usb_khz = 48000;
    d->withdrawal.clock_us = 1;
    return true;
}
void p1_platform_task(mm_pcm1 *d) { (void)d; }
uint64_t p1_platform_us(mm_pcm1 *d) { return d->fake_us; }
uint32_t p1_platform_lock(void) { return 0; }
void p1_platform_unlock(uint32_t key) { (void)key; }
struct p1_hw p1_platform_hw(mm_pcm1 *d) { return d->fake_hw; }

bool p1_platform_clock_ok(const mm_pcm1 *d)
{
    return d->fake_clock && wd_matches_b2_clock(d->withdrawal.chip_id,
        d->withdrawal.revision, d->withdrawal.sys_khz, d->withdrawal.usb_khz);
}
