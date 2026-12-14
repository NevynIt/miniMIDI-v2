#ifndef MM1_TARGET_ASSEMBLY_H
#define MM1_TARGET_ASSEMBLY_H
#include "mm1_device_instance.h"
#include "mm1_router_instance.h"
#include "mm1_session_instance.h"

typedef struct {
    mm1_router router;
    mm1_session session;
    mm1_device device;
} mm1_assembly;

/* Call once on zeroed static storage; tick only on successful boot. */
bool mm1_boot(mm1_assembly *);
void mm1_tick(mm1_assembly *);
#endif
