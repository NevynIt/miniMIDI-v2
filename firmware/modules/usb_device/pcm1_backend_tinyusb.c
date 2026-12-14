#include "core.h"
#include "pcm1_native_hooks.h"

#include "device/dcd.h"
#include "hardware/structs/usb.h"
#include "hardware/sync.h"
#include "pico/time.h"
#include "pico/unique_id.h"
#include "tusb.h"

static mm_pcm1 *owner;

_Static_assert((int)P1_REQ_STALL == (int)PCM1_TRACE_STALL &&
               (int)P1_REQ_ACK == (int)PCM1_TRACE_ACK &&
               (int)P1_REQ_CLASS == (int)PCM1_TRACE_CLASS, "overlay request actions");

bool p1_platform_init(mm_pcm1 *d)
{
    if (owner) return false;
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
    return owner && p1_submit_allowed(owner, len, mps, active);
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
void p1_native_irq_begin(void)
{
    if (owner) p1_irq(owner, p1_platform_hw(owner));
}
void p1_native_irq_incomplete(void) { if (owner) p1_note_fault(owner, P1_F_PACKET); }
void p1_native_queue(bool enqueued, bool success, uint32_t len)
{
    if (owner) p1_queue_result(owner, enqueued, success, len);
}
bool p1_native_consume_begin(bool success, uint32_t len)
{
    return owner && p1_consume_begin(owner, success, len);
}
void p1_native_consume_end(bool class_ok)
{
    if (!owner) return;
    if (!class_ok) p1_note_fault(owner, P1_F_PACKET);
    p1_consume_end(owner);
}
void p1_native_bus_reset(void) { if (owner) p1_reset(owner); }

void tud_event_hook_cb(uint8_t rhport, uint32_t id, bool in_isr)
{
    (void)in_isr;
    if (owner && rhport == 0 && (id == DCD_EVENT_BUS_RESET || id == DCD_EVENT_UNPLUGGED)) {
        const uint32_t key = p1_platform_lock();
        if (owner->words[P1_W_EPOCH]) owner->words[P1_W_FAULT] |= P1_F_RESET;
        p1_platform_unlock(key);
    }
}
void tud_mount_cb(void) { if (owner) p1_mount(owner, true); }
void tud_umount_cb(void) { if (owner) p1_mount(owner, false); }

unsigned p1_native_set_prepare(uint8_t bm, uint16_t value, uint16_t index, uint16_t length)
{
    return owner ? (unsigned)p1_set_begin(owner, bm, value, index, length) : PCM1_TRACE_STALL;
}
void p1_native_set_finished(bool ok) { if (owner) p1_set_done(owner, ok); }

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

bool tud_vendor_control_xfer_cb(uint8_t rhport, uint8_t stage,
                                tusb_control_request_t const *request)
{
    if (!owner || rhport != 0) return false;
    if (stage != CONTROL_STAGE_SETUP) return true;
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
    case 2: s = "MiniMIDI V2 PCM IN YD p1v1"; break;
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
