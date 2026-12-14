#ifndef MINIMIDI_BOOT_BASE_USB_H
#define MINIMIDI_BOOT_BASE_USB_H

#include "slice1.h"

typedef enum {
    MM_BOOT_NEW = 0,
    MM_BOOT_STARTING,
    MM_BOOT_SETUP_FAILED,
    MM_BOOT_USB_FAILED,
    MM_BOOT_READY
} mm_boot_state;

typedef struct {
    mm_boot_state state;
} mm_boot;

typedef struct {
    mm1_router *router;
    mm1_session *session;
    mm1_sink sink;
    mm1_rule rule;
    mm1_gate gate;
    void *usb_ctx;
    bool (*start_usb)(void *);
} mm_boot_usb_profile;

/* Call synchronously in the slice's foreground context with valid b and fresh,
   zero-initialized Boot/peer storage. Boot borrows profile for this call only;
   the caller keeps the peers and their retained callback contexts alive.
   Non-NEW calls return the existing state without touching profile or peers.
   Only READY admits service; it does not mean USB is configured. USB_FAILED
   may leave the route committed, but service must not run. */
mm_boot_state mm_boot_start_base_usb(mm_boot *b, const mm_boot_usb_profile *profile);

#endif
