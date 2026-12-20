// Only one host for the lifetime of a boot. Root 0 is the on-chip controller.
// Root 1 is the PIO controller. TinyUSB owns a single shared host stack.
#include "tusb.h"
#include "host/hcd.h"
#define BOTH(ret, name, args, call)                                                                          \
    ret pio_##name args;                                                                                     \
    ret native_##name args;                                                                                  \
    ret hcd_##name args {                                                                                    \
        if (p == 1)                                                                                          \
            return pio_##name call;                                                                          \
        return native_##name call;                                                                           \
    }

BOTH(bool, init, (uint8_t p, const tusb_rhport_init_t* init), (p, init))
BOTH(void, port_reset, (uint8_t p), (p))
BOTH(void, port_reset_end, (uint8_t p), (p))
BOTH(bool, port_connect_status, (uint8_t p), (p))
BOTH(tusb_speed_t, port_speed_get, (uint8_t p), (p))
BOTH(void, device_close, (uint8_t p, uint8_t a), (p, a))
BOTH(uint32_t, frame_number, (uint8_t p), (p))
BOTH(void, int_enable, (uint8_t p), (p))
BOTH(void, int_disable, (uint8_t p), (p))
BOTH(bool, edpt_open, (uint8_t p, uint8_t a, const tusb_desc_endpoint_t* ep), (p, a, ep))
BOTH(bool, edpt_close, (uint8_t p, uint8_t a, uint8_t ep), (p, a, ep))
BOTH(bool, edpt_abort_xfer, (uint8_t p, uint8_t a, uint8_t ep), (p, a, ep))
BOTH(bool, edpt_xfer, (uint8_t p, uint8_t a, uint8_t ep, uint8_t* b, uint16_t n), (p, a, ep, b, n))
BOTH(bool, setup_send, (uint8_t p, uint8_t a, const uint8_t s[8]), (p, a, s))
BOTH(bool, edpt_clear_stall, (uint8_t p, uint8_t a, uint8_t ep), (p, a, ep))
bool pio_configure(uint8_t, uint32_t, const void*);
bool hcd_configure(uint8_t p, uint32_t id, const void* cfg) {
    return p == 1 && pio_configure(p, id, cfg);
}
bool native_deinit(uint8_t);
bool hcd_deinit(uint8_t p) {
    return p == 0 && native_deinit(p);
}
