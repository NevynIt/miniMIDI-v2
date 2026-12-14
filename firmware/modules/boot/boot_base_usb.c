#include "boot_base_usb.h"

static bool enabled_main(mm1_state state)
{
    return state.addr.node == MM1_BASE && state.addr.route == MM1_MAIN &&
           state.intent == 1 && state.rev == 1 && state.enabled;
}

mm_boot_state mm_boot_start_base_usb(mm_boot *b, const mm_boot_usb_profile *profile)
{
    if (b->state != MM_BOOT_NEW)
        return b->state;
    b->state = MM_BOOT_STARTING;

    if (!profile || !profile->router || !profile->session ||
        !profile->sink.send || !profile->gate.apply || !profile->start_usb)
        return b->state = MM_BOOT_SETUP_FAILED;

    mm1_router_init(profile->router, profile->sink);
    if (!mm1_router_define(profile->router, profile->rule))
        return b->state = MM_BOOT_SETUP_FAILED;

    mm1_session_init(profile->session, profile->gate);
    const mm1_edit edit = { { MM1_BASE, MM1_MAIN }, 1, 0, true };
    const mm1_result result = mm1_session_edit(profile->session, edit);
    if (result.code != MM1_APPLIED || result.request_intent != edit.intent ||
        !enabled_main(result.committed) ||
        !enabled_main(mm1_session_read(profile->session)))
        return b->state = MM_BOOT_SETUP_FAILED;

    b->state = profile->start_usb(profile->usb_ctx) ? MM_BOOT_READY : MM_BOOT_USB_FAILED;
    return b->state;
}
