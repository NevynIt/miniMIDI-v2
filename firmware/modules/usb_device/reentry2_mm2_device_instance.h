#ifndef MM2_DEVICE_INSTANCE_H
#define MM2_DEVICE_INSTANCE_H

#include "mm2_diag.h"
#include <stddef.h>

/* Static storage only. Assembly must not inspect or mutate these fields. */
enum { MM2_REQUEST_BYTES = 19, MM2_REPLY_BYTES = 164 + 24 * MM2_ROWS };
#ifndef MM2_DEVICE_USE_NATIVE
enum { MM2_FAKE_PACKETS = 8, MM2_FAKE_RX_BYTES = 256,
       MM2_FAKE_TX_BYTES = 1024, MM2_FAKE_EDGES = 32 };
struct mm2_fake_io {
    uint8_t rx[MM2_FAKE_PACKETS][4], tx[MM2_FAKE_PACKETS][4];
    uint8_t cdc_rx[MM2_FAKE_RX_BYTES], cdc_tx[MM2_FAKE_TX_BYTES];
    uint8_t edge[MM2_FAKE_EDGES], rx_len, tx_len, edge_len;
    size_t cdc_rx_len, cdc_tx_len;
    uint64_t now;
    bool pullup, wire, overflow;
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
#ifndef MM2_DEVICE_USE_NATIVE
    struct mm2_fake_io fake;
#endif
};

#endif
