#ifndef MM2_DEVICE_BACKEND_H
#define MM2_DEVICE_BACKEND_H

#include "mm2_device_instance.h"

enum mm2_state {
    MM2_BOOT, MM2_LIVE_OLD, MM2_CUT_REQUEST, MM2_PULLUP_OFF,
    MM2_WAIT_FRESH, MM2_REBINDING, MM2_LIVE_FRESH
};
enum mm2_fault {
    MM2_F_EDGE = 1u, MM2_F_TIMEOUT = 2u, MM2_F_IO = 4u,
    MM2_F_LINK = 8u, MM2_F_LIMIT = 16u, MM2_F_CONTROLLER = 32u
};

/* Strictly backend observations; none calls assembly or opens its I/O. */
void mm2_edge_queued(mm2_device *);
void mm2_edge_applied(mm2_device *);
void mm2_edge_configured(mm2_device *);
void mm2_edge_loss(mm2_device *);
void mm2_fail(mm2_device *, enum mm2_fault);
void mm2_fail_lifecycle(mm2_device *, enum mm2_fault);

bool mm2_backend_init(mm2_device *);
void mm2_backend_pump(mm2_device *);
uint32_t mm2_backend_lock(void);
void mm2_backend_unlock(uint32_t);
uint64_t mm2_backend_now(mm2_device *);
bool mm2_backend_pullup(mm2_device *, bool connected);
/* Called with the sole owner's short IRQ guard; read only, no W1C. */
struct mm2_bus_sample mm2_backend_sample(mm2_device *);
bool mm2_backend_configured(mm2_device *);
bool mm2_backend_midi_pending(mm2_device *);
bool mm2_backend_read_midi(mm2_device *, uint8_t p[4]);
bool mm2_backend_send_midi(mm2_device *, const uint8_t p[4]);
bool mm2_backend_read_cdc(mm2_device *, uint8_t *);
size_t mm2_backend_write_cdc(mm2_device *, const uint8_t *, size_t);

/* Owner-context locked helpers shared by MIDI and CDC. */
bool mm2_online_locked(mm2_device *);
void mm2_add(mm2_device *, uint32_t *, uint32_t);
void mm2_cdc_discard(mm2_device *);
void mm2_cdc_service(mm2_device *);

#endif
