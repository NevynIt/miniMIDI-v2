#include "mm_runtime_base_usb.h"

void mm_runtime_base_usb_step(mm_boot_state state, void *ctx,
                              void (*service_device)(void *),
                              void (*retry_router)(void *))
{
    if (state != MM_BOOT_READY) {
        return;
    }
    service_device(ctx);
    retry_router(ctx);
}
