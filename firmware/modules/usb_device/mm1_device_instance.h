#ifndef MM1_DEVICE_INSTANCE_H
#define MM1_DEVICE_INSTANCE_H

#include "slice1.h"

/* Storage only: assembly must not access these fields. No SDK types. */
enum { MM1_CDC_REQUEST_BYTES = 11, MM1_CDC_REPLY_BYTES = 67 };
#ifndef MM1_DEVICE_USE_NATIVE
enum { MM1_FAKE_MIDI_CAP = 8, MM1_FAKE_CDC_CAP = 128, MM1_FAKE_EDGE_CAP = 16 };
struct mm1_device_fake_storage {
    uint8_t rx[MM1_FAKE_MIDI_CAP][4], tx[MM1_FAKE_MIDI_CAP][4];
    uint8_t cdc_rx[MM1_FAKE_CDC_CAP], cdc_tx[MM1_FAKE_CDC_CAP];
    bool edges[MM1_FAKE_EDGE_CAP];
    uint8_t rx_len, tx_len, edge_len, cdc_rx_len, cdc_tx_len;
    bool configured, blocked, failed;
    uint64_t clock_us;
};
#endif

struct mm1_device {
    mm1_device_links links;
    uint32_t generation, rx_count, tx_count, fault_count;
    bool ready, configured, online;
    uint8_t request[MM1_CDC_REQUEST_BYTES], reply[MM1_CDC_REPLY_BYTES];
    uint8_t request_len, reply_pos;
    bool discard_line, reply_pending;
#ifndef MM1_DEVICE_USE_NATIVE
    struct mm1_device_fake_storage fake;
#endif
};

#endif
