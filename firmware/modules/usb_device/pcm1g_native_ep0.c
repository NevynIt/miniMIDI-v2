#include "core.h"
#include "pcm1g_native_hooks.h"

#include "hardware/structs/usb.h"
#include "pico/time.h"
#include "portable/raspberrypi/rp2040/rp2040_usb.h"

extern mm_pcm1 *p1g_native_owner;
_Static_assert(sizeof(dcd_event_t) == 16 && offsetof(dcd_event_t, pcm1g_tag) == 4,
               "merged RP2040 TinyUSB queue item");

enum { EP0_BUFFERS = 3u };
#define E0_AVAIL_BOTH ((uint32_t)USB_BUF_CTRL_AVAIL | ((uint32_t)USB_BUF_CTRL_AVAIL << 16))
#define E0_IRQ_EDGES (USB_INTS_SETUP_REQ_BITS | USB_INTS_BUS_RESET_BITS)
#define E0_RAW_EDGES (USB_INTR_SETUP_REQ_BITS | USB_INTR_BUS_RESET_BITS)
#define E0_SIE_EDGES (USB_SIE_STATUS_SETUP_REC_BITS | USB_SIE_STATUS_BUS_RESET_BITS)

uint32_t p1g_native_lock(void) { return p1_platform_lock(); }
void p1g_native_unlock(uint32_t key) { p1_platform_unlock(key); }

static bool edges_now(void)
{
    return (usb_hw->ints & E0_IRQ_EDGES) || (usb_hw->intr & E0_RAW_EDGES) ||
           (usb_hw->sie_status & E0_SIE_EDGES);
}

static bool single_ep0(void)
{
    const uint32_t sie = usb_hw->sie_ctrl;
    return (sie & USB_SIE_CTRL_EP0_INT_1BUF_BITS) && !(sie & USB_SIE_CTRL_EP0_DOUBLE_BUF_BITS);
}

bool p1g_native_ep_idle(void)
{
    const uint32_t in = usb_dpram->ep_buf_ctrl[0].in, out = usb_dpram->ep_buf_ctrl[0].out;
    return p1g_dcd_ep0_idle() && !((in | out) & E0_AVAIL_BOTH) &&
           !(usb_hw->buf_status & EP0_BUFFERS) && !edges_now();
}

/* Single DCD IRQ. Sample before stock pre-clear/sync/setup processing.
   Raw-only SETUP is ambiguity, not a second sequenced event. */
void p1g_native_edge(uint32_t ints, bool setup_held, bool old_ep0)
{
    mm_pcm1 *d = p1g_native_owner;
    if (!d) return;
    const uint32_t raw = usb_hw->intr, sie = usb_hw->sie_status;
    const bool reset = (ints & USB_INTS_BUS_RESET_BITS) || (raw & USB_INTR_BUS_RESET_BITS) ||
                       (sie & USB_SIE_STATUS_BUS_RESET_BITS);
    const bool unseen = !setup_held && ((raw & USB_INTR_SETUP_REQ_BITS) ||
                                       (sie & USB_SIE_STATUS_SETUP_REC_BITS));
    if (setup_held || reset || unseen) p1g_edge(d, setup_held, reset, old_ep0, unseen, time_us_64());
}

uint32_t p1g_native_setup(const tusb_control_request_t *r, const uint8_t *before, bool coherent)
{
    mm_pcm1 *d = p1g_native_owner;
    if (!d) return 0;
    /* Current SETUP_REC has not been cleared by stock DCD yet. */
    const bool reset = (usb_hw->ints & USB_INTS_BUS_RESET_BITS) ||
                       (usb_hw->intr & USB_INTR_BUS_RESET_BITS) ||
                       (usb_hw->sie_status & USB_SIE_STATUS_BUS_RESET_BITS);
    if (reset) p1g_edge(d, false, true, true, true, time_us_64());
    if (!coherent && p1g_reserved(before) && !p1g_reserved(r))
        p1g_fail(d, G_EP0_UNATTRIBUTED); /* attempted namespace lost mid-read */
    return p1g_capture(d, r, coherent && !reset, time_us_64());
}

void p1g_native_publish(uint8_t addr, bool in_data, const volatile uint32_t *reg, uint32_t word)
{
    mm_pcm1 *d = p1g_native_owner;
    if (!d || d->gate.gate != G_TRACKING || (addr & 0x7fu) != 0 ||
        !(word & USB_BUF_CTRL_AVAIL)) return;
    const uint32_t required = USB_BUF_CTRL_AVAIL | USB_BUF_CTRL_FULL | USB_BUF_CTRL_DATA1_PID |
                              USB_BUF_CTRL_LAST | USB_BUF_CTRL_SEL;
    p1g_status_bank(d, addr == E0_EP0_IN && in_data && single_ep0() &&
                    reg == &usb_dpram->ep_buf_ctrl[0].in && word == required, edges_now());
}

uint32_t p1g_native_terminal(uint8_t addr, uint32_t bits, bool sole_active, uint32_t word)
{
    mm_pcm1 *d = p1g_native_owner;
    if (!d || d->gate.gate != G_TRACKING) return 0;
    const bool bank_released = (word >> 16) == 0 &&
          !(word & (USB_BUF_CTRL_AVAIL | USB_BUF_CTRL_FULL | USB_BUF_CTRL_LEN_MASK | USB_BUF_CTRL_STALL));
    const bool valid = addr == E0_EP0_IN && (bits & EP0_BUFFERS) == 1u &&
                       (usb_hw->buf_status & EP0_BUFFERS) == 1u && sole_active && bank_released && single_ep0();
    return p1g_status_irq(d, valid, edges_now(), time_us_64());
}

bool p1g_native_ep_done(uint32_t tag, bool success)
{
    return p1g_native_owner && p1g_status_done(p1g_native_owner, tag, success,
           (usb_hw->buf_status & EP0_BUFFERS) || edges_now());
}

static bool relevant(const dcd_event_t *e, enum ep0obs_event *k, const void **setup, bool *shape)
{
    *setup = NULL;
    *shape = false;
    switch (e->event_id) {
    case DCD_EVENT_SETUP_RECEIVED:
        *k = E0_EV_SETUP;
        *setup = &e->setup_received;
        *shape = e->rhport == 0;
        return true;
    case DCD_EVENT_XFER_COMPLETE:
        if ((e->xfer_complete.ep_addr & 0x7f) != 0) return false;
        *k = E0_EV_TRANSFER;
        *shape = e->rhport == 0 && e->xfer_complete.ep_addr == E0_EP0_IN &&
                 e->xfer_complete.result == XFER_RESULT_SUCCESS && e->xfer_complete.len == 0;
        return true;
    case DCD_EVENT_BUS_RESET:
    case DCD_EVENT_UNPLUGGED:
        *k = E0_EV_RESET;
        return true;
    default:
        return false;
    }
}

void p1g_native_queue(const dcd_event_t *e, bool in_isr, bool committed)
{
    mm_pcm1 *d = p1g_native_owner;
    if (!d) return;
    const uint32_t key = p1g_native_lock();
    if (!committed) {
        d->gate.ep.unsafe_history = true;
        if (d->gate.gate == G_TRACKING || d->gate.gate == G_ELIGIBLE || d->gate.priming)
            p1g_fail(d, G_EP0_UNATTRIBUTED);
    }
    if (e->event_id == DCD_EVENT_XFER_COMPLETE && e->xfer_complete.ep_addr == PCM1_TRACE_EP) {
        p1_queue_result(d, committed, in_isr && e->rhport == 0 &&
                        e->xfer_complete.result == XFER_RESULT_SUCCESS,
                        e->xfer_complete.len, e->pcm1g_tag);
        p1g_native_unlock(key);
        return;
    }
    enum ep0obs_event kind;
    const void *setup;
    bool shape;
    if (!relevant(e, &kind, &setup, &shape)) { p1g_native_unlock(key); return; }
    if (!in_isr) {
        d->gate.ep.unsafe_history = true;
        if (d->gate.gate == G_TRACKING || d->gate.gate == G_ELIGIBLE || d->gate.priming)
            p1g_fail(d, G_EP0_UNATTRIBUTED);
    }
    p1g_queue(d, kind, committed, e->pcm1g_tag, setup, shape && in_isr);
    p1g_native_unlock(key);
}

bool p1g_native_pop(const dcd_event_t *e)
{
    mm_pcm1 *d = p1g_native_owner;
    if (!d) return false;
    enum ep0obs_event kind;
    const void *setup;
    bool shape;
    if (!relevant(e, &kind, &setup, &shape)) return false;
    const uint32_t key = p1g_native_lock();
    const bool matched = p1g_pop(d, kind, e->pcm1g_tag, setup, shape);
    p1g_native_unlock(key);
    return matched;
}

void p1g_native_skip(uint32_t tag)
{
    const uint32_t key = p1g_native_lock();
    if (p1g_native_owner) p1g_skip(p1g_native_owner, tag);
    p1g_native_unlock(key);
}

void p1g_native_dispatch(const dcd_event_t *e, uint8_t cfg)
{
    const uint32_t key = p1g_native_lock();
    const bool idle = p1g_native_ep_idle();
    if (p1g_native_owner) p1g_dispatch(p1g_native_owner, e->pcm1g_tag, &e->setup_received,
                                       idle, cfg, time_us_64());
    p1g_native_unlock(key);
}

void p1g_native_dispatch_end(bool handled)
{
    const uint32_t key = p1g_native_lock();
    if (p1g_native_owner) p1g_dispatch_end(p1g_native_owner, handled);
    p1g_native_unlock(key);
}

bool p1g_native_status_shape(const tusb_control_request_t *r) { return ep0obs_exact(r); }

/* Called only by the actual status ZLP bracket in USBD control. */
void p1g_native_begin(const tusb_control_request_t *r)
{
    const bool idle = p1g_native_ep_idle();
    if (p1g_native_owner) p1g_status_begin(p1g_native_owner, r, idle, time_us_64());
}

void p1g_native_submit_return(bool ok)
{
    if (p1g_native_owner) p1g_status_submitted(p1g_native_owner, ok, edges_now());
}

void p1g_native_context(const tusb_control_request_t *r, uint8_t ep, xfer_result_t result, uint32_t len)
{
    const uint32_t key = p1g_native_lock();
    if (p1g_native_owner) p1g_status_context(p1g_native_owner, r, ep == E0_EP0_IN &&
        result == XFER_RESULT_SUCCESS && !len && !edges_now());
    p1g_native_unlock(key);
}

void p1g_native_finish(bool stack_ok, uint8_t cfg)
{
    const uint32_t key = p1g_native_lock();
    const bool idle = p1g_native_ep_idle();
    if (p1g_native_owner) p1g_status_finish(p1g_native_owner, stack_ok, idle,
                                           cfg, time_us_64());
    p1g_native_unlock(key);
}

/* Caller holds the short IRQ exclusion. Unlike status submit, class activation
   and preload cannot wait for setup/reset; any edge sampled here wins. */
bool p1g_native_first_prime(void)
{
    const bool edge = edges_now() || (usb_hw->buf_status & EP0_BUFFERS);
    return p1g_native_owner && p1g_prime(p1g_native_owner, edge, time_us_64());
}
