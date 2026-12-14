#include "ep0obs_trace.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", label, __LINE__, #x); exit(1); } } while (0)
static const uint8_t specimen[8] = {0x40,0x5e,0x4f,0x53,0x00,0x02,0,0};
static struct ep0obs prior_bus_reset(void) {
    struct ep0obs s = {0};
    ep0obs_edge(&s, false, true, false);
    ep0obs_enqueued(&s, E0_EV_RESET, true, 0, false);
    (void)ep0obs_dequeued(&s, E0_EV_RESET, 0, false);
    return s;
}
static struct ep0obs armed(const char *label) {
    struct ep0obs s = prior_bus_reset();
    ep0obs_edge(&s, true, false, false);
    uint32_t t = ep0obs_capture(&s, specimen, 200);
    CHECK(t != 0);
    ep0obs_enqueued(&s, E0_EV_SETUP, true, t, true);
    CHECK(ep0obs_dequeued(&s, E0_EV_SETUP, t, true));
    ep0obs_stage(&s, t, true, 1, 201);
    CHECK(ep0obs_begin(&s, specimen, true, 202));
    ep0obs_publish(&s, true, false);
    ep0obs_submitted(&s, true, false);
    CHECK(s.phase == E0_ARMED);
    return s;
}
int main(void) {
    const char *label = "single-bit malformed SETUP";
    for (unsigned i=0; i<64; i++) {
        struct ep0obs s = prior_bus_reset();
        uint8_t data[8];
        memcpy(data, specimen, sizeof data);
        data[i / 8] ^= (uint8_t)(1U << (i % 8));
        ep0obs_edge(&s, true, false, false);
        CHECK(!ep0obs_exact(data));
        CHECK(ep0obs_capture(&s, data, 200) == 0 && s.phase == E0_IDLE);
    }
    label = "native-normalized co-pending SETUP+RESET";
    struct ep0obs s = prior_bus_reset();
    ep0obs_edge(&s, true, true, true);
    CHECK(ep0obs_capture(&s, specimen, 200) == 0 && s.phase == E0_FAILED);
    label = "wrong queue kind despite matching tag and shape";
    s = armed(label);
    uint32_t t = ep0obs_irq(&s, true, false, 203);
    CHECK(t != 0);
    ep0obs_enqueued(&s, E0_EV_SETUP, true, t, true);
    CHECK(s.phase == E0_FAILED && s.fault == E0_ORDER);
    label = "co-pending completion path and later correct events";
    s = armed(label);
    CHECK(ep0obs_irq(&s, true, true, 203) == 0 && s.phase == E0_FAILED);
    ep0obs_enqueued(&s, E0_EV_TRANSFER, true, s.tag, true);
    CHECK(!ep0obs_dequeued(&s, E0_EV_TRANSFER, s.tag, true));
    ep0obs_context(&s, specimen);
    ep0obs_finish(&s, true, true, 1, 204);
    CHECK(s.phase == E0_FAILED && s.fault == E0_CROSSING);
    label = "malformed direct model co-pending without native dirty bit";
    s = prior_bus_reset();
    ep0obs_edge(&s, true, true, false);
    CHECK(ep0obs_capture(&s, specimen, 200) == 0 && s.phase == E0_FAILED);
    puts("PASS: 64 SETUP mutations and 4 independent cause/order negatives");
    return 0;
}
