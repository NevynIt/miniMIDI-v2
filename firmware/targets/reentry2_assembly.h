#ifndef MM2_TARGET_ASSEMBLY_H
#define MM2_TARGET_ASSEMBLY_H

#include "mm2_diag.h"
#include "mm2_device_instance.h"
#include "mm1_router_instance.h"
#include "mm1_session_instance.h"

typedef struct {
    mm1_router router;
    mm1_session session;
    mm2_device device;
    mm2_local local;
    mm1_event slot, audit;
    mm1_handle cause_source;
    uint32_t rx_gen, tx_gen;
    unsigned cause, sink_calls, sink_accepts;
} mm2_assembly;

/* Each instance starts as zeroed static storage. No tick after failed boot. */
bool mm2_boot(mm2_assembly *);
void mm2_tick(mm2_assembly *);
#endif
