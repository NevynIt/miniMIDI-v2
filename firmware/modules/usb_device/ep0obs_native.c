#include "ep0obs_native.h"

#include "hardware/structs/usb.h"
#include "hardware/sync.h"
#include "pico/time.h"
#include "portable/raspberrypi/rp2040/rp2040_usb.h"

/* Kept in RAM for offline symbol inspection. No read endpoint or action. */
static struct ep0obs observation;

enum { EP0_BUFFERS = 3u };
#define E0_AVAIL_BOTH ((uint32_t)USB_BUF_CTRL_AVAIL | ((uint32_t)USB_BUF_CTRL_AVAIL << 16))
#define E0_IRQ_EDGES (USB_INTS_SETUP_REQ_BITS | USB_INTS_BUS_RESET_BITS)
#define E0_RAW_EDGES (USB_INTR_SETUP_REQ_BITS | USB_INTR_BUS_RESET_BITS)
#define E0_SIE_EDGES (USB_SIE_STATUS_SETUP_REC_BITS | USB_SIE_STATUS_BUS_RESET_BITS)

uint32_t ep0obs_native_lock(void) { return save_and_disable_interrupts(); }
void ep0obs_native_unlock(uint32_t key) { restore_interrupts(key); }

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

static bool idle(void)
{
    const uint32_t in = usb_dpram->ep_buf_ctrl[0].in;
    const uint32_t out = usb_dpram->ep_buf_ctrl[0].out;
    return ep0obs_dcd_idle() && !((in | out) & E0_AVAIL_BOTH) &&
           !(usb_hw->buf_status & EP0_BUFFERS);
}

void ep0obs_native_tick(void)
{
    const uint32_t key = ep0obs_native_lock();
    ep0obs_tick(&observation, time_us_64());
    ep0obs_native_unlock(key);
}

void ep0obs_native_edge(uint32_t ints, bool setup_held, bool old_ep0)
{
    const uint32_t raw = usb_hw->intr;
    const uint32_t sie = usb_hw->sie_status;
    const bool reset = (ints & USB_INTS_BUS_RESET_BITS) || (raw & USB_INTR_BUS_RESET_BITS) ||
                       (sie & USB_SIE_STATUS_BUS_RESET_BITS);
    const bool setup = setup_held || (raw & USB_INTR_SETUP_REQ_BITS) ||
                       (sie & USB_SIE_STATUS_SETUP_REC_BITS);
    if (setup || reset)
        ep0obs_edge(&observation, setup, reset, old_ep0 || (setup && !setup_held));
}

void ep0obs_native_bad_setup(void)
{
    observation.unsafe_history = true;
    ep0obs_break(&observation, E0_CROSSING);
}

void ep0obs_native_unfinished(void) { ep0obs_break(&observation, E0_SHAPE); }

uint32_t ep0obs_native_setup(const tusb_control_request_t *request)
{
    /* The current SETUP_REC has not been cleared by stock DCD yet. */
    const bool reset = (usb_hw->ints & USB_INTS_BUS_RESET_BITS) ||
                       (usb_hw->intr & USB_INTR_BUS_RESET_BITS) ||
                       (usb_hw->sie_status & USB_SIE_STATUS_BUS_RESET_BITS);
    if (reset) ep0obs_edge(&observation, false, true, true);
    return ep0obs_capture(&observation, request, time_us_64());
}

void ep0obs_native_publish(uint8_t addr, bool in_data, const volatile uint32_t *reg, uint32_t word)
{
    if ((addr & 0x7fu) != 0 || !(word & USB_BUF_CTRL_AVAIL)) return;
    if (observation.phase <= E0_IDLE || observation.phase >= E0_OBSERVED) return;
    const uint32_t required = USB_BUF_CTRL_AVAIL | USB_BUF_CTRL_FULL | USB_BUF_CTRL_DATA1_PID |
                              USB_BUF_CTRL_LAST | USB_BUF_CTRL_SEL;
    ep0obs_publish(&observation, addr == E0_EP0_IN && in_data && single_ep0() &&
                   reg == &usb_dpram->ep_buf_ctrl[0].in && word == required, edges_now());
}

uint32_t ep0obs_native_terminal(uint8_t addr, uint32_t bits, bool sole_active, uint32_t word)
{
    const bool bank_released = (word >> 16) == 0 &&
          !(word & (USB_BUF_CTRL_AVAIL | USB_BUF_CTRL_FULL | USB_BUF_CTRL_LEN_MASK | USB_BUF_CTRL_STALL));
    const bool valid = addr == E0_EP0_IN && (bits & EP0_BUFFERS) == 1u &&
                       (usb_hw->buf_status & EP0_BUFFERS) == 1u && sole_active && bank_released && single_ep0();
    return ep0obs_irq(&observation, valid, edges_now(), time_us_64());
}

bool ep0obs_native_completion_clean(void)
{
    if ((usb_hw->buf_status & EP0_BUFFERS) || edges_now()) {
        ep0obs_break(&observation, E0_CROSSING);
        return false;
    }
    return true;
}

static bool relevant(const dcd_event_t *e, enum ep0obs_event *k, uint32_t *tag, bool *shape)
{
    *tag = 0;
    *shape = false;
    switch (e->event_id) {
    case DCD_EVENT_SETUP_RECEIVED:
        *k = E0_EV_SETUP;
        *tag = e->ep0obs_tag;
        *shape = e->rhport == 0 && ep0obs_exact(&e->setup_received);
        return true;
    case DCD_EVENT_XFER_COMPLETE:
        if ((e->xfer_complete.ep_addr & 0x7f) != 0) return false;
        *k = E0_EV_TRANSFER;
        *tag = e->ep0obs_tag;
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

void ep0obs_native_queue(const dcd_event_t *event, bool in_isr, bool committed)
{
    enum ep0obs_event kind;
    uint32_t tag;
    bool shape;
    if (!relevant(event, &kind, &tag, &shape)) return;
    const uint32_t key = ep0obs_native_lock();
    if (kind == E0_EV_RESET || !in_isr) {
        ep0obs_break(&observation, E0_CROSSING);
        if (!in_isr) observation.unsafe_history = true;
    }
    ep0obs_enqueued(&observation, kind, committed, tag, shape);
    ep0obs_native_unlock(key);
}

bool ep0obs_native_pop(const dcd_event_t *event)
{
    enum ep0obs_event kind;
    uint32_t tag;
    bool shape;
    if (!relevant(event, &kind, &tag, &shape)) return false;
    const uint32_t key = ep0obs_native_lock();
    const bool matched = ep0obs_dequeued(&observation, kind, tag, shape);
    ep0obs_native_unlock(key);
    return matched;
}

void ep0obs_native_stage(const dcd_event_t *event, uint8_t cfg)
{
    const uint32_t key = ep0obs_native_lock();
    ep0obs_stage(&observation, event->ep0obs_tag, idle() && !edges_now(),
                 cfg, time_us_64());
    ep0obs_native_unlock(key);
}

void ep0obs_native_skip(void)
{
    const uint32_t key = ep0obs_native_lock();
    ep0obs_break(&observation, E0_ORDER);
    ep0obs_native_unlock(key);
}

/* The exact status scheduler holds its short IRQ bracket throughout submit. */
void ep0obs_native_begin(const tusb_control_request_t *request)
{
    (void)ep0obs_begin(&observation, request, idle() && !edges_now(), time_us_64());
}

void ep0obs_native_submit_return(bool ok)
{
    /* BUFF_STATUS may validly arrive for this bank before software returns. */
    ep0obs_submitted(&observation, ok, edges_now());
}

void ep0obs_native_context(const tusb_control_request_t *request, uint8_t ep, xfer_result_t result,
                           uint32_t len)
{
    const uint32_t key = ep0obs_native_lock();
    if (observation.phase == E0_CONSUME) {
        if (ep != E0_EP0_IN || result != XFER_RESULT_SUCCESS || len != 0 || edges_now())
            ep0obs_break(&observation, E0_CROSSING);
        else ep0obs_context(&observation, request);
    }
    ep0obs_native_unlock(key);
}

void ep0obs_native_finish(bool stack_ok, uint8_t cfg)
{
    const uint32_t key = ep0obs_native_lock();
    ep0obs_finish(&observation, stack_ok, idle() && !edges_now(), cfg, time_us_64());
    ep0obs_native_unlock(key);
}
