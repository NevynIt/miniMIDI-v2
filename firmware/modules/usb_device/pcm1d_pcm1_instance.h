#ifndef MM_PCM1_INSTANCE_H
#define MM_PCM1_INSTANCE_H

#include "pcm1.h"
#include "withdraw.h"

struct p1_hw {
    uint32_t ctrl;     /* RP2040 full two-bank buffer-control register */
    uint8_t flags;     /* bit0 enabled, bit1 double buffered */
    bool pending, stable, iso;
};

struct p1_owner {
    uint32_t ticket, epoch, packet, irq_order;
    uint16_t len;
};

struct mm_pcm1 {
    uint32_t words[64];
    struct wd_record withdrawal;
    uint32_t setup_seq, stop_setup_seq;
    uint32_t next_ticket;
    struct p1_owner live, irq, dispatch, pending[4];
    uint8_t q_read, q_count;
    bool ready, prepared, pending_alt, quiet_at_stop;
    uint8_t next_alt;
    uint16_t prepared_first;
    uint64_t stop_us;
#ifndef PCM1_USE_NATIVE
    uint64_t fake_us;
    struct p1_hw fake_hw;
    bool fake_clock;
#endif
};

#endif
