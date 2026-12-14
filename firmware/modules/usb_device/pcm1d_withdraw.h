#ifndef PCM1D_WITHDRAW_H
#define PCM1D_WITHDRAW_H

#include <stdbool.h>
#include <stdint.h>

enum {
    WD_EP81 = 0x81, WD_ABORT_MASK = 4, WD_BYTES = 96,
    WD_HELD_BUDGET_US = 250, WD_MAX_POLLS = 128
};
enum wd_stage { WD_NONE, WD_REQUESTED, WD_HELD, WD_BUFFER_CLEARED, WD_RELEASED, WD_BLOCKED };
enum wd_fault {
    WD_OK, WD_CHIP_CLOCK, WD_STALE, WD_OWNER, WD_CROSSING, WD_TIMEOUT,
    WD_WITHDRAW, WD_CLASS, WD_RELEASE, WD_EXHAUSTED
};
enum {
    WD_DCD_LIVE=1u, WD_DCD_IDLE=2u, WD_Q_EMPTY=4u, WD_USBD_BUSY=8u,
    WD_USBD_CLAIM=16u, WD_USBD_STALL=32u, WD_BUS_QUIET=64u, WD_CLOCK_OK=128u
};
#define WD_EP_ENABLE UINT32_C(0x80000000)
#define WD_EP_DOUBLE UINT32_C(0x40000000)
#define WD_BUFF_AVAIL UINT32_C(0x0400)
#define WD_BUFF_FULL UINT32_C(0x8000)
#define WD_BUFF_LEN UINT32_C(0x03ff)

struct wd_owner {
    uint32_t ticket, epoch, packet, setup, reset, mount;
};
struct wd_sample {
    uint32_t abort_req, abort_done, ep_ctrl, bank_ctrl, buf_status;
    uint32_t intr, ints, sie_status, nvic_pending, config, setup, flags;
    uint64_t us;
};
struct wd_record {
    uint32_t magic, version, chip_id, revision, sys_khz, usb_khz;
    uint64_t clock_us, request_us;
    /* Measured source/divider/lock signature. Size and masks in platform code. */
    uint32_t clock_signature[20];
    uint32_t fc0_sys[3], fc0_usb[3]; /* actual source, terminal status, raw result */
    uint32_t phase, fault, attempts, order, polls, class_seen, verified_withdrawals;
    uint32_t requested_ord, held_ord, cleared_ord, class_ord, released_ord;
    uint32_t audio_observed, audio_alt, audio_ep_in, audio_ep_as, audio_fifo;
    uint32_t status_attempted, status_submitted;
    struct wd_owner old;
    struct wd_sample before, held, cleared, released, blocked;
    uint8_t before_data[WD_BYTES], held_data[WD_BYTES];
};
struct wd_io {
    void *ctx;
    struct wd_sample (*sample)(void *);
    bool (*data)(void *, uint8_t out[WD_BYTES]);
    void (*request)(void *);
    bool (*clear_held)(void *, uint32_t old_ep, uint32_t old_bank);
    bool (*release_held)(void *);
    bool (*owner)(void *, struct wd_owner);
};

bool wd_matches_b2_clock(uint32_t chip, uint32_t rev, uint32_t sys_khz, uint32_t usb_khz);
void wd_fail(struct wd_record *, enum wd_fault, struct wd_sample);
bool wd_begin(struct wd_record *, const struct wd_io *, struct wd_owner);
bool wd_class_closed(struct wd_record *, const struct wd_io *);

#endif
