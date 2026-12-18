#pragma once
#include "core.hpp"
#include "tusb.h"

#ifndef HUB_RESCUE
void dap_init();
void dap_release();
bool dap_reset(unsigned slot, bool run);
unsigned dap_execute(hub::Hub &, hub::Packet &, uint8_t *);
void bridge_init(hub::Hub &);
bool bridge_enable(unsigned slot, bool on);
void bridge_poll();
void bridge_coding(unsigned slot, cdc_line_coding_t const &);
#else
inline void dap_init() {}
inline void dap_release() {}
inline bool dap_reset(unsigned, bool) { return false; }
inline unsigned dap_execute(hub::Hub &, hub::Packet &, uint8_t *dst) {
    dst[0] = 0xff;
    return 1;
}
inline void bridge_init(hub::Hub &) {}
inline bool bridge_enable(unsigned, bool) { return false; }
inline void bridge_poll() {}
inline void bridge_coding(unsigned, cdc_line_coding_t const &) {}
#endif
