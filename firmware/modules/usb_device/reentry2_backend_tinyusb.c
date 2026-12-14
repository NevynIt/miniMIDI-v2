#include "device_backend.h"

#include "device/dcd.h"
#include "hardware/sync.h"
#include "pico/time.h"
#include "tusb.h"

static mm2_device *owner;

void tud_event_hook_cb(uint8_t rhport, uint32_t eventid, bool in_isr)
{
    (void)in_isr;
    if (owner && rhport == 0 && eventid == DCD_EVENT_BUS_RESET)
        mm2_edge_queued(owner);
}

/* Only caller: the derivative TinyUSB BUS_RESET foreground case, after
   usbd_reset and speed assignment. Keep the linked call auditable. */
__attribute__((noinline, used, externally_visible))
void mm2_native_bus_reset_applied(uint8_t rhport)
{
    if (owner && rhport == 0) mm2_edge_applied(owner);
}

void tud_mount_cb(void)
{
    if (owner) mm2_edge_configured(owner);
}

void tud_umount_cb(void)
{
    if (owner) mm2_edge_loss(owner);
}

bool mm2_backend_init(mm2_device *d)
{
    if (owner) return false;
    const tusb_rhport_init_t init = {.role = TUSB_ROLE_DEVICE, .speed = TUSB_SPEED_FULL};
    owner = d;
    if (tusb_init(0, &init)) return true;
    owner = NULL;
    return false;
}

void mm2_backend_pump(mm2_device *d)
{
    (void)d;
    tud_task_ext(0, false);
}

uint32_t mm2_backend_lock(void) { return save_and_disable_interrupts(); }
void mm2_backend_unlock(uint32_t key) { restore_interrupts(key); }
uint64_t mm2_backend_now(mm2_device *d) { (void)d; return time_us_64(); }

bool mm2_backend_pullup(mm2_device *d, bool connected)
{
    return d == owner && (connected ? tud_connect() : tud_disconnect());
}

bool mm2_backend_configured(mm2_device *d)
{
    return d == owner && tud_mounted();
}

bool mm2_backend_midi_pending(mm2_device *d)
{
    return d == owner && tud_midi_available() != 0;
}

bool mm2_backend_read_midi(mm2_device *d, uint8_t p[4])
{
    return d == owner && tud_midi_packet_read(p);
}

bool mm2_backend_send_midi(mm2_device *d, const uint8_t p[4])
{
    /* Serialized 0.18.0 MIDI packet path: room check + four-byte copy. */
    return d == owner && tud_midi_packet_write(p);
}

bool mm2_backend_read_cdc(mm2_device *d, uint8_t *p)
{
    return d == owner && tud_cdc_connected() && tud_cdc_read(p, 1) == 1;
}

size_t mm2_backend_write_cdc(mm2_device *d, const uint8_t *p, size_t n)
{
    if (d != owner || !tud_cdc_connected()) return 0;
    const size_t room = tud_cdc_write_available();
    if (n > room) n = room;
    if (!n) return 0;
    const size_t done = tud_cdc_write(p, (uint32_t)n);
    tud_cdc_write_flush();
    return done;
}
