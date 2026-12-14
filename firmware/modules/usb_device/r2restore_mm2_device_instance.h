#ifndef MM2_DEVICE_INSTANCE_H
#define MM2_DEVICE_INSTANCE_H

#include "mm2_diag.h"
#include <stddef.h>

/* Static storage only. Assembly must not inspect or mutate these fields. */
enum { MM2_REQUEST_BYTES = 19, MM2_REPLY_BYTES = 164 + 24 * MM2_ROWS };
/* Digested retained diagnostic, not wire or public ABI. Verify actual RP2040
   DWARF for each candidate before a separately authorized SRAM read. */
enum {
    MM2_R_UP = 1u, MM2_R_J = 2u, MM2_R_RESET = 4u, MM2_R_SETUP = 8u,
    MM2_R_QUEUE = 16u, MM2_R_IRQ = 32u, MM2_R_BUFFER = 64u
};
struct mm2_bus_sample {
    uint32_t sie_ctrl, sie_status, intr, ints, nvic_pending, flags;
};
enum mm2_reason {
    MM2_R_OTHER = 1, MM2_R_OFF_QUEUE, MM2_R_OFF_APPLY,
    MM2_R_UNQUALIFIED_QUEUE, MM2_R_UNQUALIFIED_APPLY, MM2_R_MOUNT,
    MM2_R_UMOUNT, MM2_R_DETACH, MM2_R_DIRTY_APP,
    MM2_R_LATE, MM2_R_CLOCK, MM2_R_PRE_SET, MM2_R_POST_SET,
    MM2_R_SET_FAILED, MM2_R_READBACK, MM2_R_NO_CONFIG
};
struct mm2_restore_record {
    uint64_t token, saved_us, off_us, attempt_us, returned_us, j_us, first_fault_us;
    uint64_t last_off_tick_us;
    struct mm2_bus_sample before, after;
    uint32_t magic, version, original_gen, owed, attempts, set_returned, readback;
    uint32_t timing_ok, boundary_bad, idle_j_seen;
    uint32_t ordinal, off_ordinal, attempt_ordinal, returned_ordinal;
    uint32_t first_fault, first_reason, first_state, first_ordinal;
    uint32_t off_posted, off_processed, before_posted, before_processed;
    uint32_t after_posted, after_processed;
    uint32_t controller_fault, controller_staged, controller_cancelled;
    uint32_t controller_mask, controller_rows;
};

#ifndef MM2_DEVICE_USE_NATIVE
enum { MM2_FAKE_PACKETS = 8, MM2_FAKE_RX_BYTES = 256,
       MM2_FAKE_TX_BYTES = 1024, MM2_FAKE_EDGES = 32 };
struct mm2_fake_io {
    uint8_t rx[MM2_FAKE_PACKETS][4], tx[MM2_FAKE_PACKETS][4];
    uint8_t cdc_rx[MM2_FAKE_RX_BYTES], cdc_tx[MM2_FAKE_TX_BYTES];
    uint8_t edge[MM2_FAKE_EDGES], rx_len, tx_len, edge_len;
    size_t cdc_rx_len, cdc_tx_len;
    uint64_t now;
    uint32_t pre_flags, post_flags, set_calls;
    bool pullup, wire, overflow, fail_set, false_readback, suppress_j;
};
#endif

struct mm2_device {
    mm2_links links;
    mm2_local local_copy;
    uint8_t request[MM2_REQUEST_BYTES - 1], reply[MM2_REPLY_BYTES];
    uint8_t request_len;
    uint16_t reply_len, reply_pos;
    bool ready, overlong, armed;
    uint32_t generation, music_rx, music_tx, request_bytes, cdc_discard;
    uint64_t off_us, on_us;

    /* Native IRQ only records events. Owner snapshots/transitions under
       the backend IRQ guard; no links callback is called under that guard. */
    volatile uint32_t state, fault, posted, processed;
    volatile bool life_bad, lost, bound, initial_mount;
    volatile uint32_t order, queued, applied, mounts, applied_at_mount;
    volatile uint32_t on_order, queue_order, apply_order, mount_order, admit_order;
    /* Existing Device stamps and controller local remain separately retained. */
    struct mm2_restore_record restore;
#ifndef MM2_DEVICE_USE_NATIVE
    struct mm2_fake_io fake;
#endif
};

#endif
