#ifndef MM_RUNTIME_BASE_USB_H
#define MM_RUNTIME_BASE_USB_H

#include "boot_base_usb.h"

/* Pass Boot's current state from a single foreground caller. Unless READY,
 * neither adapter is called. In READY, valid synchronous adapters use the
 * caller-owned ctx: Device runs once, then Router retries once after Device
 * returns. The step retains nothing and does not promise a time bound.
 * Do not call concurrently or recursively.
 */
void mm_runtime_base_usb_step(mm_boot_state state, void *ctx,
                              void (*service_device)(void *),
                              void (*retry_router)(void *));

#endif
