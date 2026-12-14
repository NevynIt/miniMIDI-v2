#include "core.h"
#include "pcm1g_native_hooks.h"

#include "hardware/structs/rosc.h"
#include "pico/stdlib.h"

#include "device/dcd.h"
#include "hardware/structs/usb.h"
#include "hardware/sync.h"
#include "pico/time.h"
#include "pico/unique_id.h"
#include "tusb.h"

mm_pcm1 *p1g_native_owner;
#define owner p1g_native_owner

enum { COOKIE_BITS = 64, COOKIE_MAX_PAIRS = 1024 };

static bool publish_boot_cookie(mm_pcm1 *d)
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
    *(volatile uint64_t *)&d->gate.cookie = candidate;
    return true;
}


_Static_assert((int)P1_REQ_STALL == (int)PCM1_TRACE_STALL &&
               (int)P1_REQ_ACK == (int)PCM1_TRACE_ACK &&
               (int)P1_REQ_CLASS == (int)PCM1_TRACE_CLASS, "overlay request actions");

bool p1_platform_init(mm_pcm1 *d)
{
    if (owner || !publish_boot_cookie(d)) return false;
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

uint32_t p1_native_guard_begin(void) { return p1_platform_lock(); }
void p1_native_guard_end(uint32_t key) { p1_platform_unlock(key); }
bool p1_native_submit(uint16_t len, uint16_t mps, bool active)
{
    if (!owner || !p1g_native_first_prime()) return false;
    return p1_submit_allowed(owner, len, mps, active);
}
void p1_native_bank_published(uint32_t ctl, uint32_t ctrl, uint16_t first)
{
    if (owner) p1_arm(owner, ctrl, ep_flags(ctl), first);
}
bool p1_native_publish_ok(void)
{
    if (!owner) return false;
    if (owner->live.ticket && !owner->prepared && !owner->words[P1_W_FAULT]) return true;
    p1_note_fault(owner, P1_F_PACKET);
    return false;
}
bool p1_native_pre_bank(void) { return p1g_native_first_prime(); }
uint32_t p1_native_irq_begin(void)
{
    return owner ? p1_irq(owner, p1_platform_hw(owner)) : 0;
}
void p1_native_irq_incomplete(void) { if (owner) p1_note_fault(owner, P1_F_PACKET); }
bool p1_native_consume_begin(bool success, uint32_t len, uint32_t ticket)
{
    return owner && p1_consume_begin(owner, success, len, ticket);
}
void p1_native_consume_end(bool class_ok)
{
    if (!owner) return;
    if (!class_ok) p1_note_fault(owner, P1_F_PACKET);
    p1_consume_end(owner);
}
void p1_native_bus_reset(void)
{
    if (!owner) return;
    const uint32_t key = p1_platform_lock();
    p1g_lifecycle(owner);
    p1_reset(owner);
    p1_platform_unlock(key);
}

void tud_event_hook_cb(uint8_t rhport, uint32_t id, bool in_isr)
{
    (void)in_isr;
    if (owner && rhport == 0 && (id == DCD_EVENT_BUS_RESET || id == DCD_EVENT_UNPLUGGED)) {
        const uint32_t key = p1_platform_lock();
        p1g_lifecycle(owner);
        if (owner->words[P1_W_EPOCH]) owner->words[P1_W_FAULT] |= P1_F_RESET;
        p1_platform_unlock(key);
    }
}
static void mounted(bool up)
{
    if (!owner) return;
    const uint32_t key = p1_platform_lock();
    p1g_lifecycle(owner);
    p1_mount(owner, up);
    p1_platform_unlock(key);
}
void tud_mount_cb(void) { mounted(true); }
void tud_umount_cb(void) { mounted(false); }

unsigned p1_native_set_prepare(const tusb_control_request_t *r, uint8_t cfg)
{
    if (!owner) return PCM1_TRACE_STALL;
    if (!p1g_next(r))
        return (unsigned)p1_set_begin(owner, r->bmRequestType, r->wValue, r->wIndex, r->wLength);
    const uint32_t key = p1_platform_lock();
    enum p1_request action = P1_REQ_STALL;
    const bool idle = p1g_native_ep_idle();
    if (p1g_spend(owner, r, idle, cfg, time_us_64())) {
        action = p1_set_begin(owner, r->bmRequestType, r->wValue, r->wIndex, r->wLength);
        if (action != P1_REQ_CLASS) p1g_class_result(owner, false);
    }
    p1_platform_unlock(key);
    return (unsigned)action;
}

bool p1_native_iso_enter(void)
{
    const uint32_t key = p1_platform_lock();
    const bool ok = p1g_native_first_prime();
    p1_platform_unlock(key);
    return ok;
}

bool p1_native_set_enter(const tusb_control_request_t *r)
{
    return !p1g_next(r) || p1_native_iso_enter();
}

void p1_native_set_finished(bool ok, bool activation)
{
    if (!owner) return;
    const uint32_t key = p1_platform_lock();
    if (activation) p1g_class_result(owner, ok);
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
    const uint32_t key = p1_platform_lock();
    const bool permit = p1g_native_first_prime();
    p1_platform_unlock(key);
    if (!permit || !p1_preload(owner, packet)) return false;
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

bool tud_vendor_control_xfer_cb(uint8_t rhport, uint8_t stage,
                                tusb_control_request_t const *request)
{
    if (!owner || rhport != 0) return false;
    if (stage != CONTROL_STAGE_SETUP) return true;
    if (p1g_reserved(request)) {
        const uint32_t key = p1_platform_lock();
        const bool ok = owner->gate.gate == G_TRACKING && owner->gate.ep.phase == E0_STAGE &&
                        ep0obs_matches(&owner->gate.ep, request);
        p1_platform_unlock(key);
        return ok && tud_control_status(rhport, request);
    }
    if (p1g_read_shape(request)) {
        const uint32_t key = p1_platform_lock();
        const bool ok = p1g_snapshot(owner, request, p1g_native_ep_idle(),
                                    tud_mounted() ? 1u : 0u, time_us_64());
        p1_platform_unlock(key);
        return ok && tud_control_xfer(rhport, request, owner->gate.reply, sizeof owner->gate.reply);
    }
    if (!p1_snapshot(owner, request->bmRequestType, request->bRequest,
                     request->wValue, request->wIndex, request->wLength)) return false;
    return tud_control_xfer(rhport, request, owner->reply, sizeof(owner->reply));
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
    case 2: s = "MiniMIDI V2 PCM IN YD p1g1"; break;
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
