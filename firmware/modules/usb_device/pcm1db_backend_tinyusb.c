#include "core.h"
#include "pcm1d_native_hooks.h"

#include "device/dcd.h"
#include "hardware/structs/usb.h"
#include "hardware/structs/rosc.h"
#include "hardware/structs/nvic.h"
#include "hardware/regs/intctrl.h"
#include "hardware/sync.h"
#include "pico/time.h"
#include "pico/stdlib.h"
#include "pico/unique_id.h"
#include "tusb.h"

static mm_pcm1 *owner;
bool p1d_clock_init(mm_pcm1 *);

_Static_assert(sizeof(dcd_event_t) == 16 && offsetof(dcd_event_t, pcm1d_tag) == 4,
               "private aligned RP2040 event ABI");
_Static_assert(USB_EP_ABORT_EP1_IN_BITS == WD_ABORT_MASK &&
               USB_EP_ABORT_DONE_EP1_IN_BITS == WD_ABORT_MASK, "only the fixed EP81");

_Static_assert((int)P1_REQ_STALL == (int)PCM1D_STALL &&
               (int)P1_REQ_ACK == (int)PCM1D_ACK &&
               (int)P1_REQ_CLASS == (int)PCM1D_CLASS, "overlay request actions");

/* Same bounded read-only ROSC sampler as T065. Separate BSS, never exposed
   via USB. Strong corroboration across samples, not guaranteed unique. */
static volatile uint64_t p1d2_boot_cookie;
enum { COOKIE_BITS = 64, COOKIE_MAX_PAIRS = 1024 };

static bool publish_boot_cookie(void)
{
    const uint32_t ready = ROSC_STATUS_ENABLED_BITS | ROSC_STATUS_STABLE_BITS;
    if ((rosc_hw->status & ready) != ready) return false;
    unsigned width = 0, ones = 0;
    uint64_t candidate = 0;
    for (unsigned pair = 0; pair < COOKIE_MAX_PAIRS && width < COOKIE_BITS; ++pair) {
        busy_wait_at_least_cycles(173u + (pair & 63u));
        const uint32_t a = rosc_hw->randombit & 1u;
        busy_wait_at_least_cycles(269u + (pair & 31u));
        const uint32_t b = rosc_hw->randombit & 1u;
        if (a == b) continue;
        candidate = (candidate << 1) | a;
        ones += a;
        ++width;
    }
    /* Reject incomplete/skewed streams and identical 32-bit halves.
       This is a health gate, not a min-entropy estimate. No fallback token. */
    if ((rosc_hw->status & ready) != ready || width != COOKIE_BITS || ones < 16 || ones > 48 ||
        (uint32_t)candidate == (uint32_t)(candidate >> 32)) return false;
    p1d2_boot_cookie = candidate;
    return true;
}

bool p1_platform_init(mm_pcm1 *d)
{
    if (owner) return false;
    if (!p1d_clock_init(d)) {
        wd_fail(&d->withdrawal, WD_CHIP_CLOCK, (struct wd_sample){.us=time_us_64()});
        return false;
    }
    if (!publish_boot_cookie()) return false; /* nonzero witness or no USB; no retry */
    const tusb_rhport_init_t init = {.role=TUSB_ROLE_DEVICE, .speed=TUSB_SPEED_FULL};
    owner = d;
    if (tusb_init(0, &init)) return true;
    owner = NULL;
    return false;
}

void p1_platform_task(mm_pcm1 *d) { (void)d; tud_task_ext(0, false); }
uint64_t p1_platform_us(mm_pcm1 *d) { (void)d; return time_us_64(); }
uint32_t p1_platform_lock(void) { return save_and_disable_interrupts(); }
void p1_platform_unlock(uint32_t key) { restore_interrupts(key); }

enum { PCM_EP_NUM = P1_EP_IN & 0x0f, PCM_STATUS = 1u << (2 * PCM_EP_NUM) };

static uint8_t ep_flags(uint32_t ctrl)
{
    /* RP2040 EP_CTRL: enable bit 31, double-buffer bit 30. */
    return (uint8_t)(((ctrl >> 31) & 1u) | ((ctrl >> 29) & 2u));
}

struct p1_hw p1_platform_hw(mm_pcm1 *d)
{
    (void)d;
    const uint32_t first_ctl = usb_dpram->ep_ctrl[PCM_EP_NUM - 1].in;
    const uint32_t first_buf = usb_dpram->ep_buf_ctrl[PCM_EP_NUM].in;
    const bool first_pending = (usb_hw->buf_status & PCM_STATUS) != 0;
    const uint32_t ctl = usb_dpram->ep_ctrl[PCM_EP_NUM - 1].in;
    const uint32_t buf = usb_dpram->ep_buf_ctrl[PCM_EP_NUM].in;
    const bool pending = (usb_hw->buf_status & PCM_STATUS) != 0;
    return (struct p1_hw){buf, ep_flags(ctl), pending,
        ctl == first_ctl && buf == first_buf && pending == first_pending,
        ((ctl >> 26) & 3u) == TUSB_XFER_ISOCHRONOUS};
}

uint32_t p1d_native_guard_begin(void) { return p1_platform_lock(); }
void p1d_native_guard_end(uint32_t key) { p1_platform_unlock(key); }
bool p1d_native_submit(uint16_t len, uint16_t mps, bool active)
{
    return owner && !(usb_hw->abort & WD_ABORT_MASK) && !(usb_hw->abort_done & WD_ABORT_MASK) &&
           p1_submit_allowed(owner, len, mps, active);
}
void p1d_native_bank_published(uint32_t ctl, uint32_t ctrl, uint16_t first)
{
    if (owner) p1_arm(owner, ctrl, ep_flags(ctl), first);
}
bool p1d_native_publish_ok(void)
{
    if (!owner) return false;
    if (owner->live.ticket && !owner->prepared && !owner->words[P1_W_FAULT]) return true;
    p1_note_fault(owner, P1_F_PACKET);
    return false;
}
bool p1d_hw_quiet(void)
{
    return !usb_hw->buf_status &&
           !(usb_hw->intr & (USB_INTR_BUS_RESET_BITS | USB_INTR_SETUP_REQ_BITS | USB_INTR_BUFF_STATUS_BITS)) &&
           !(usb_hw->ints & (USB_INTS_BUS_RESET_BITS | USB_INTS_SETUP_REQ_BITS | USB_INTS_BUFF_STATUS_BITS)) &&
           !(usb_hw->sie_status & (USB_SIE_STATUS_BUS_RESET_BITS | USB_SIE_STATUS_SETUP_REC_BITS)) &&
           !(nvic_hw->ispr & (UINT32_C(1) << USBCTRL_IRQ));
}

static struct wd_sample sample(void *ctx)
{
    mm_pcm1 *d = ctx;
    struct wd_sample s = {0};
    s.abort_req = usb_hw->abort;
    s.abort_done = usb_hw->abort_done;
    s.ep_ctrl = usb_dpram->ep_ctrl[0].in;
    s.bank_ctrl = usb_dpram->ep_buf_ctrl[1].in;
    s.buf_status = usb_hw->buf_status;
    s.intr = usb_hw->intr;
    s.ints = usb_hw->ints;
    s.sie_status = usb_hw->sie_status;
    s.nvic_pending = nvic_hw->ispr & (UINT32_C(1) << USBCTRL_IRQ);
    s.flags = p1d_dcd_owner_flags();
    p1d_usbd_sample(&s);
    if (p1d_hw_quiet()) s.flags |= WD_BUS_QUIET;
    if (p1_platform_clock_ok(d)) s.flags |= WD_CLOCK_OK;
    s.us = time_us_64();
    return s;
}

static bool wd_data(void *ctx, uint8_t out[WD_BYTES])
{
    (void)ctx;
    return p1d_dcd_read_p0(out);
}

static void wd_request(void *ctx)
{
    (void)ctx;
    hw_set_bits(&usb_hw->abort, WD_ABORT_MASK);
}

static bool wd_clear(void *ctx, uint32_t ep, uint32_t buf)
{
    return p1_platform_clock_ok(ctx) && p1d_dcd_clear_held(ep, buf);
}

static bool wd_release(void *ctx)
{
    if (!p1_platform_clock_ok(ctx) || !p1d_hw_quiet() ||
        usb_hw->abort != WD_ABORT_MASK || usb_hw->abort_done != WD_ABORT_MASK ||
        usb_dpram->ep_buf_ctrl[1].in || (usb_dpram->ep_ctrl[0].in & WD_EP_ENABLE) ||
        p1d_dcd_owner_flags() != WD_DCD_IDLE) return false;
    /* EP_ABORT_DONE is write-one-clear on its normal register. Never touch
       another endpoint and never do a second acknowledgement/try. */
    usb_hw->abort_done = WD_ABORT_MASK;
    hw_clear_bits(&usb_hw->abort, WD_ABORT_MASK);
    return true;
}

bool p1d_native_retire_guard(void)
{
    return owner && owner->withdrawal.phase == WD_BUFFER_CLEARED &&
           p1_withdraw_owner(owner, owner->withdrawal.old) &&
           p1_platform_clock_ok(owner) && p1d_hw_quiet() &&
           usb_hw->abort == WD_ABORT_MASK && usb_hw->abort_done == WD_ABORT_MASK &&
           !usb_dpram->ep_buf_ctrl[1].in && !(usb_dpram->ep_ctrl[0].in & WD_EP_ENABLE) &&
           p1d_dcd_owner_flags() == WD_DCD_IDLE;
}

static bool wd_owner(void *ctx, struct wd_owner old) { return p1_withdraw_owner(ctx, old); }

static struct wd_io wd_io_for(mm_pcm1 *d)
{
    return (struct wd_io){d, sample, wd_data, wd_request, wd_clear, wd_release, wd_owner};
}

bool p1d_native_pre_bank(void)
{
    return owner && owner->withdrawal.phase != WD_BLOCKED &&
           owner->words[P1_W_ALT] == 1 && p1_platform_clock_ok(owner) &&
           !usb_hw->abort && !usb_hw->abort_done &&
           (owner->words[P1_W_N_ARM] != 0 || p1d_hw_quiet());
}

static void block(mm_pcm1 *d, enum wd_fault why)
{
    wd_fail(&d->withdrawal, why, sample(d));
    d->words[P1_W_FAULT] |= P1_F_WITHDRAW;
    if (d->words[P1_W_STOP] != P1_NEVER) d->words[P1_W_STOP] = P1_RETIRE_BLOCKED;
}

uint32_t p1d_native_irq_begin(void)
{
    return owner ? p1_irq(owner, p1_platform_hw(owner)) : 0;
}
void p1d_native_irq_unclear(void)
{
    if (owner) block(owner, WD_CROSSING);
}
void p1d_native_queue(const dcd_event_t *e, bool in_isr, bool committed)
{
    if (!owner) return;
    if (e->event_id == DCD_EVENT_XFER_COMPLETE && e->xfer_complete.ep_addr == WD_EP81)
        p1_queue_result(owner, committed, in_isr && e->rhport == 0 &&
                        e->xfer_complete.result == XFER_RESULT_SUCCESS,
                        e->xfer_complete.len, e->pcm1d_tag);
    if (!committed) block(owner, WD_CROSSING);
}
bool p1d_native_consume_begin(const dcd_event_t *e)
{
    return owner && p1_consume_begin(owner, e->rhport == 0 &&
        e->xfer_complete.result == XFER_RESULT_SUCCESS, e->xfer_complete.len, e->pcm1d_tag);
}
void p1d_native_consume_end(bool class_ok)
{
    if (!owner) return;
    if (!class_ok) p1_note_fault(owner, P1_F_PACKET);
    p1_consume_end(owner);
}
void p1d_native_bus_reset(void) { if (owner) p1_reset(owner); }

uint32_t p1d_native_setup(bool coherent)
{
    if (!owner) return 0;
    if (owner->setup_seq == UINT32_MAX) { block(owner, WD_CROSSING); return 0; }
    ++owner->setup_seq;
    if (!coherent) block(owner, WD_CROSSING);
    return coherent ? owner->setup_seq : 0;
}

void tud_event_hook_cb(uint8_t rhport, uint32_t id, bool in_isr)
{
    (void)in_isr;
    if (owner && rhport == 0 && (id == DCD_EVENT_BUS_RESET || id == DCD_EVENT_UNPLUGGED)) {
        const uint32_t key = p1_platform_lock();
        if (owner->words[P1_W_EPOCH]) {
            owner->words[P1_W_FAULT] |= P1_F_RESET;
            if (owner->withdrawal.phase >= WD_REQUESTED && owner->withdrawal.phase < WD_RELEASED)
                block(owner, WD_CROSSING);
        }
        p1_platform_unlock(key);
    }
}
void tud_mount_cb(void) { if (owner) p1_mount(owner, true); }
void tud_umount_cb(void) { if (owner) p1_mount(owner, false); }

unsigned p1d_native_set_prepare(const tusb_control_request_t *r, uint32_t tag, uint8_t cfg)
{
    if (!owner) return PCM1D_STALL;
    if (r->bmRequestType != 0x01 || r->wIndex != PCM1D_AS || r->wLength || r->wValue > 1)
        return PCM1D_STALL;
    mm_pcm1 *d = owner;
    const uint32_t key = p1_platform_lock();
    if (!tag || tag != d->setup_seq || cfg != 1 || d->withdrawal.phase == WD_BLOCKED ||
        !p1_platform_clock_ok(d)) {
        if (cfg == 1 && d->withdrawal.phase != WD_BLOCKED)
            block(d, p1_platform_clock_ok(d) ? WD_CROSSING : WD_CHIP_CLOCK);
        p1_platform_unlock(key);
        return PCM1D_STALL;
    }
    if (r->wValue == 1 && (!p1d_hw_quiet() || usb_hw->abort || usb_hw->abort_done)) {
        block(d, WD_CROSSING);
        p1_platform_unlock(key);
        return PCM1D_STALL;
    }
    const enum p1_request action = p1_set_begin(d,r->bmRequestType,r->wValue,r->wIndex,r->wLength);
    /* Gate software first. Only the exact untouched p0 case may request an
       interlock; later tickets use the ordinary positive-completion fence. */
    if (action == P1_REQ_CLASS && !r->wValue && d->live.ticket && !d->live.packet &&
        d->words[P1_W_N_ARM] == 1 && !d->words[P1_W_N_HW] && !d->words[P1_W_N_SW]) {
        d->stop_setup_seq = tag;
        const struct wd_owner old = {d->live.ticket,d->live.epoch,d->live.packet,tag,
                                     d->words[P1_W_RESET],d->words[P1_W_MOUNT]};
        const struct wd_io io = wd_io_for(d);
        if (!wd_begin(&d->withdrawal, &io, old) || !p1d_usbd_retire_owner(tag)) {
            block(d, WD_WITHDRAW);
            p1_set_done(d, false);
            p1_platform_unlock(key);
            return PCM1D_STALL;
        }
    }
    p1_platform_unlock(key);
    return (unsigned)action;
}

static bool old_stop_callback(const mm_pcm1 *d, const tusb_control_request_t *r)
{
    return d->pending_alt && d->next_alt == 0 && !r->wValue && !r->wLength &&
           r->bmRequestType == 0x01 && r->wIndex == PCM1D_AS &&
           d->withdrawal.old.setup && d->stop_setup_seq == d->withdrawal.old.setup &&
           d->withdrawal.old.epoch == d->words[P1_W_EPOCH];
}

bool p1d_native_audio_final(const tusb_control_request_t *r, uint8_t alt, uint8_t ep_in,
                            uint8_t ep_in_as, uint16_t fifo_count)
{
    if (!owner) return false;
    mm_pcm1 *d = owner;
    const uint32_t key = p1_platform_lock();
    bool ok = d->pending_alt && d->next_alt == r->wValue && alt == r->wValue &&
              !d->words[P1_W_FAULT] &&
              d->withdrawal.phase != WD_BLOCKED && p1_platform_clock_ok(d);
    if (old_stop_callback(d,r)) {
        d->withdrawal.audio_observed = 1;
        d->withdrawal.audio_alt = alt;
        d->withdrawal.audio_ep_in = ep_in;
        d->withdrawal.audio_ep_as = ep_in_as;
        d->withdrawal.audio_fifo = fifo_count;
    }
    if (d->withdrawal.phase == WD_BUFFER_CLEARED) {
        const struct wd_io io = wd_io_for(d);
        ok = ok && r->bmRequestType == 0x01 && r->wIndex == PCM1D_AS && !r->wLength &&
             !r->wValue && !alt && !ep_in && !ep_in_as && !fifo_count &&
             wd_class_closed(&d->withdrawal, &io) && p1_commit_withdraw(d);
        if (!ok) block(d, WD_CLASS);
    }
    p1_platform_unlock(key);
    return ok;
}

void p1d_native_audio_status(const tusb_control_request_t *r, bool submitted)
{
    if (!owner) return;
    const uint32_t key = p1_platform_lock();
    if (old_stop_callback(owner,r)) {
        owner->withdrawal.status_attempted = 1;
        owner->withdrawal.status_submitted = submitted ? 1u : 0u;
    }
    p1_platform_unlock(key);
}

void p1d_native_set_finished(bool ok)
{
    if (!owner) return;
    const uint32_t key = p1_platform_lock();
    if (!ok || (owner->withdrawal.phase >= WD_REQUESTED &&
                owner->withdrawal.phase < WD_RELEASED)) block(owner, WD_CLASS);
    p1_set_done(owner, ok);
    p1_platform_unlock(key);
}

bool tud_audio_tx_done_pre_load_cb(uint8_t rhport, uint8_t func_id,
                                  uint8_t ep_in, uint8_t alt)
{
    uint8_t packet[P1_PACKET];
    if (!owner || rhport != 0 || func_id != 0 || ep_in != P1_EP_IN || alt != 1) {
        if (owner) p1_note_fault(owner, P1_F_PACKET);
        return false;
    }
    if (!p1_preload(owner, packet)) return false;
    if (tud_audio_write(packet, sizeof(packet)) == sizeof(packet)) return true;
    p1_note_fault(owner, P1_F_PACKET);
    return false;
}

bool tud_audio_get_req_entity_cb(uint8_t rhport, tusb_control_request_t const *request)
{
    uint8_t bytes[14];
    const size_t n = p1_clock_read(request->bmRequestType, request->bRequest,
                                   request->wValue, request->wIndex, request->wLength, bytes);
    if (n == SIZE_MAX) return false;
    return tud_audio_buffer_and_schedule_control_xfer(rhport, request, bytes, (uint16_t)n);
}

const uint8_t *tud_descriptor_device_cb(void) { return p1_device_descriptor; }
const uint8_t *tud_descriptor_configuration_cb(uint8_t index)
{
    return index == 0 ? p1_config_descriptor : NULL;
}

const uint16_t *tud_descriptor_string_cb(uint8_t index, uint16_t langid)
{
    (void)langid;
    static uint16_t descriptor[64];
    if (index == 0) {
        descriptor[0] = (uint16_t)((TUSB_DESC_STRING << 8) | 4u);
        descriptor[1] = 0x0409;
        return descriptor;
    }
    const char *s;
    char serial[2 * PICO_UNIQUE_BOARD_ID_SIZE_BYTES + 1];
    switch (index) {
    case 1: s = "MiniMIDI"; break;
    case 2: s = "MiniMIDI V2 PCM IN YD p1d2"; break;
    case 3: pico_get_unique_board_id_string(serial, sizeof(serial)); s = serial; break;
    case 4: s = "PCM diagnostic"; break;
    case 5: s = "Mono S16 capture"; break;
    default: return NULL;
    }
    unsigned n = 0;
    while (n < 63 && s[n]) {
        uint8_t c = (uint8_t)s[n];
        if (index == 3 && c >= 'a' && c <= 'f') c = (uint8_t)(c - 'a' + 'A');
        descriptor[1 + n++] = c;
    }
    descriptor[0] = (uint16_t)((TUSB_DESC_STRING << 8) | (2u * n + 2u));
    return descriptor;
}
