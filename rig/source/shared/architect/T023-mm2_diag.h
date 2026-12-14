#ifndef MM2_DIAG_H
#define MM2_DIAG_H
/* T023 v1 derivative-only ABI. Include frozen T006 slice1.h. Not a wire layout. */
#include "slice1.h"
enum { MM2_ROWS = 32 };
enum { MM2_P_IDLE=0, MM2_P_ARMED=1, MM2_P_EDITED=2, MM2_P_READY=3,
       MM2_P_CUT=4, MM2_P_REBOUND=5, MM2_P_DONE=6, MM2_P_FAIL=255 };
enum { MM2_RX=1, MM2_X_OK, MM2_TX_OK, MM2_REDEFINE, MM2_STAGE, MM2_CANCEL,
       MM2_DETACH, MM2_ATTACH, MM2_STALE, MM2_B_BEFORE_OFF };
/* w[0..5] = opcode, p, g, q, j, v; see golden JSON and contract. */
typedef struct { uint32_t w[6]; } mm2_row;
typedef struct {
    uint64_t token, saved_us, replay_us;
    uint32_t phase, old_gen, wire_router_calls, sticky_fault, x_mask;
    uint32_t staged, cancelled, injected, slot_full, stale_sink_calls, nrow;
    mm2_row rows[MM2_ROWS];
} mm2_local;
typedef struct {
    mm1_device_links io;
    /* use io.ctx. Never retain an out pointer or call back into Device service. */
    bool (*arm)(void *, uint64_t token, uint32_t live_gen);
    bool (*cut_pending)(void *); /* checked directly after every io.ingest returns */
    void (*cut)(void *); /* gated; cancel owned marker once, preserve immutable copy */
    void (*rebound)(void *, uint32_t fresh_gen); /* after actual binds, before fresh I/O */
    void (*snapshot)(void *, mm2_local *out); /* by value, no effects */
} mm2_links;
typedef struct mm2_device mm2_device; /* separate module-owned mm2_device_instance.h */
bool mm2_device_init(mm2_device *, mm2_links);
void mm2_device_service(mm2_device *);
mm1_send mm2_device_send(mm2_device *, mm1_handle, mm1_note);
/* Exact native-only strong symbol; linked call only from patched foreground
   BUS_RESET branch after class reset returns. Not called by fake/native assembly. */
void mm2_native_bus_reset_applied(uint8_t rhport);
#endif
