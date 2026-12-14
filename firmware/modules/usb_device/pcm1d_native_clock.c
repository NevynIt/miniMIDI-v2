#include "core.h"

#include "hardware/clocks.h"
#include "hardware/structs/clocks.h"
#include "hardware/structs/pll.h"
#include "hardware/structs/sysinfo.h"
#include "hardware/structs/xosc.h"
#include "pico/stdlib.h"
#include "pico/time.h"

#include <string.h>

enum { WD_FC_LIMIT = 5000, WD_FC_POLLS = 100000, WD_REF_KHZ = 12000 };

static void clocks_actual(uint32_t a[20])
{
    unsigned i=0;
    const unsigned order[] = {clk_ref,clk_sys,clk_usb};
    for (unsigned j=0; j<3; ++j) {
        const unsigned k=(unsigned)order[j];
        a[i++]=clocks_hw->clk[k].ctrl;
        a[i++]=clocks_hw->clk[k].div;
        a[i++]=clocks_hw->clk[k].selected;
    }
    a[9]=pll_sys_hw->cs; a[10]=pll_sys_hw->pwr;
    a[11]=pll_sys_hw->fbdiv_int; a[12]=pll_sys_hw->prim;
    a[13]=pll_usb_hw->cs; a[14]=pll_usb_hw->pwr;
    a[15]=pll_usb_hw->fbdiv_int; a[16]=pll_usb_hw->prim;
    a[17]=xosc_hw->ctrl; a[18]=xosc_hw->status;
    a[19]=sysinfo_hw->chip_id;
}

static bool source_ok(const uint32_t a[20])
{
    return (a[0] & CLOCKS_CLK_REF_CTRL_SRC_BITS) == CLOCKS_CLK_REF_CTRL_SRC_VALUE_XOSC_CLKSRC &&
           a[1] == (1u << CLOCKS_CLK_REF_DIV_INT_LSB) &&
           a[2] == (1u << CLOCKS_CLK_REF_CTRL_SRC_VALUE_XOSC_CLKSRC) &&
           (a[3] & CLOCKS_CLK_SYS_CTRL_SRC_BITS) == CLOCKS_CLK_SYS_CTRL_SRC_VALUE_CLKSRC_CLK_SYS_AUX &&
           (a[3] & CLOCKS_CLK_SYS_CTRL_AUXSRC_BITS) ==
               (CLOCKS_CLK_SYS_CTRL_AUXSRC_VALUE_CLKSRC_PLL_SYS << CLOCKS_CLK_SYS_CTRL_AUXSRC_LSB) &&
           a[4] == (1u << CLOCKS_CLK_SYS_DIV_INT_LSB) &&
           a[5] == (1u << CLOCKS_CLK_SYS_CTRL_SRC_VALUE_CLKSRC_CLK_SYS_AUX) &&
           (a[6] & (CLOCKS_CLK_USB_CTRL_ENABLE_BITS|CLOCKS_CLK_USB_CTRL_KILL_BITS)) ==
               CLOCKS_CLK_USB_CTRL_ENABLE_BITS &&
           (a[6] & CLOCKS_CLK_USB_CTRL_AUXSRC_BITS) ==
               (CLOCKS_CLK_USB_CTRL_AUXSRC_VALUE_CLKSRC_PLL_USB << CLOCKS_CLK_USB_CTRL_AUXSRC_LSB) &&
           a[7] == (1u << CLOCKS_CLK_USB_DIV_INT_LSB) &&
           (a[9] & PLL_CS_LOCK_BITS) && (a[13] & PLL_CS_LOCK_BITS) &&
           (a[18] & XOSC_STATUS_STABLE_BITS) && a[19] == UINT32_C(0x20002927);
}

/* Exclusive, one-shot use of FC0 before USB. Its control registers are
   measurement inputs, not clock source, divider, PLL or host controls. */
static bool measure(uint32_t source, uint32_t *khz, uint32_t raw[3])
{
    const uint32_t active = CLOCKS_FC0_STATUS_RUNNING_BITS | CLOCKS_FC0_STATUS_WAITING_BITS;
    if (clocks_hw->fc0.status & active) return false;
    clocks_hw->fc0.ref_khz = WD_REF_KHZ; /* pinned YD XOSC, direct REF mux confirmed */
    clocks_hw->fc0.min_khz = 0;
    clocks_hw->fc0.max_khz = CLOCKS_FC0_MAX_KHZ_BITS;
    clocks_hw->fc0.interval = 10;
    const uint64_t start = time_us_64();
    clocks_hw->fc0.src = source;
    bool started = false;
    uint64_t last = start;
    for (unsigned i=0; i<WD_FC_POLLS; ++i) {
        const uint32_t s=clocks_hw->fc0.status;
        const uint64_t now=time_us_64();
        if (now < last || now - start >= WD_FC_LIMIT) return false;
        last=now;
        if (s & CLOCKS_FC0_STATUS_RUNNING_BITS) started=true;
        if (started && (s & CLOCKS_FC0_STATUS_DONE_BITS) && !(s & active)) {
            raw[0]=clocks_hw->fc0.src; raw[1]=s; raw[2]=clocks_hw->fc0.result;
            const uint32_t bad=CLOCKS_FC0_STATUS_FAIL_BITS|CLOCKS_FC0_STATUS_DIED_BITS|
                               CLOCKS_FC0_STATUS_FAST_BITS|CLOCKS_FC0_STATUS_SLOW_BITS;
            if (!(s & CLOCKS_FC0_STATUS_PASS_BITS) || (s & bad) || raw[0]!=source ||
                clocks_hw->fc0.status!=s) return false;
            *khz=(raw[2] & CLOCKS_FC0_RESULT_KHZ_BITS) >> CLOCKS_FC0_RESULT_KHZ_LSB;
            return *khz != 0;
        }
    }
    return false;
}

bool p1d_clock_init(mm_pcm1 *d)
{
    struct wd_record *r=&d->withdrawal;
    r->chip_id=sysinfo_hw->chip_id;
    r->revision=rp2040_chip_version();
    clocks_actual(r->clock_signature);
    uint32_t seen[20];
    if (r->chip_id != UINT32_C(0x20002927) || r->revision != 2u ||
        !source_ok(r->clock_signature) || clocks_hw->fc0.src != 0) return false;
    if (!measure(CLOCKS_FC0_SRC_VALUE_CLK_SYS,&r->sys_khz,r->fc0_sys)) return false;
    clocks_actual(seen);
    if (memcmp(r->clock_signature,seen,sizeof seen) != 0 ||
        !measure(CLOCKS_FC0_SRC_VALUE_CLK_USB,&r->usb_khz,r->fc0_usb)) return false;
    clocks_actual(seen);
    if (memcmp(r->clock_signature,seen,sizeof seen) != 0 ||
        !wd_matches_b2_clock(r->chip_id,r->revision,r->sys_khz,r->usb_khz)) return false;
    r->clock_us=time_us_64();
    return r->clock_us != 0;
}

bool p1_platform_clock_ok(const mm_pcm1 *d)
{
    const struct wd_record *r=&d->withdrawal;
    uint32_t actual[20];
    if (!r->clock_us || !wd_matches_b2_clock(r->chip_id,r->revision,r->sys_khz,r->usb_khz)) return false;
    clocks_actual(actual);
    return source_ok(actual) && memcmp(r->clock_signature,actual,sizeof actual) == 0;
}
