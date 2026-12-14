#include "device_backend.h"

#include "device/dcd.h"
#include "hardware/sync.h"
#include "pico/time.h"
#include "tusb.h"

static mm1_device *owner;
static volatile bool irq_loss;
static bool umount_loss;

/* The hook can run in USB IRQ context. It records only the queued edge. */
void tud_event_hook_cb(uint8_t rhport, uint32_t eventid, bool in_isr)
{
    (void)rhport;
    (void)in_isr;
    if (eventid == DCD_EVENT_BUS_RESET || eventid == DCD_EVENT_UNPLUGGED)
        irq_loss = true;
}

void tud_umount_cb(void)
{
    umount_loss = true;
}

bool mm1_backend_init(mm1_device *d)
{
    if (owner) return false;
    const tusb_rhport_init_t config = {
        .role = TUSB_ROLE_DEVICE,
        .speed = TUSB_SPEED_FULL
    };
    if (!tusb_init(0, &config)) return false;
    owner = d;
    return true;
}

static bool take_irq_loss(void)
{
    const uint32_t saved = save_and_disable_interrupts();
    const bool lost = irq_loss;
    irq_loss = false;
    restore_interrupts(saved);
    return lost;
}

void mm1_backend_pump(mm1_device *d)
{
    const bool loss_at_entry = take_irq_loss();
    tud_task_ext(0, false);
    /* If a new edge appeared during this pump, do not attach until another
       pump can drain the reset/reconfigure events. Killing a pull-up or
       observing suspend alone is not evidence that class FIFOs were reset. */
    const bool more_loss = irq_loss;
    if (loss_at_entry || more_loss || umount_loss || !tud_mounted())
        mm1_device_lost(d);
    umount_loss = false;

    if (!more_loss && !tud_task_event_ready() && !irq_loss && tud_mounted())
        mm1_device_configured(d);
}

static bool available(const mm1_device *d)
{
    return d == owner && !irq_loss && !umount_loss && tud_mounted();
}

bool mm1_backend_read_midi(mm1_device *d, uint8_t packet[4], uint64_t *at_us)
{
    const uint32_t saved = save_and_disable_interrupts();
    const bool got = available(d) && tud_midi_packet_read(packet);
    if (got) *at_us = time_us_64();
    restore_interrupts(saved);
    return got;
}

mm1_send mm1_backend_send_midi(mm1_device *d, const uint8_t packet[4])
{
    const uint32_t saved = save_and_disable_interrupts();
    mm1_send result = MM1_OFFLINE;
    if (available(d)) {
        /* Pinned TinyUSB packet path checks room for all 4 bytes, then
           copies to a non-overwriting FIFO. This is the only producer. */
        result = tud_midi_packet_write(packet) ? MM1_ACCEPTED : MM1_FULL;
    }
    restore_interrupts(saved);
    return result;
}

bool mm1_backend_read_cdc(mm1_device *d, uint8_t *byte)
{
    const uint32_t saved = save_and_disable_interrupts();
    const bool got = available(d) && tud_cdc_connected() && tud_cdc_read(byte, 1) == 1;
    restore_interrupts(saved);
    return got;
}

size_t mm1_backend_write_cdc(mm1_device *d, const uint8_t *p, size_t count)
{
    size_t written = 0;
    const uint32_t saved = save_and_disable_interrupts();
    if (available(d) && tud_cdc_connected()) {
        const size_t room = tud_cdc_write_available();
        if (count > room) count = room;
        if (count) {
            written = tud_cdc_write(p, (uint32_t)count);
            tud_cdc_write_flush();
        }
    }
    restore_interrupts(saved);
    return written;
}
