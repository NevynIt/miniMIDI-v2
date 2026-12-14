#ifndef MINIMIDI_BOOT1_ASSEMBLY_H
#define MINIMIDI_BOOT1_ASSEMBLY_H

#include "boot_base_usb.h"
#include "mm1_device_instance.h"
#include "mm1_router_instance.h"
#include "mm1_session_instance.h"

typedef struct {
    mm_boot boot;
    mm1_router router;
    mm1_session session;
    mm1_device device;
    mm1_addr gate_addr;
    bool gate_enable, gate_result;
    unsigned gate_calls, usb_starts, usb_services, router_retries;
    mm_boot_state phase_at_start;
    mm1_state route_at_start;
} mm1_assembly;

mm1_rule mm1_base_main_rule(void);
mm_boot_state mm1_start(mm1_assembly *, mm1_rule);
void mm1_tick(mm1_assembly *);

#endif
