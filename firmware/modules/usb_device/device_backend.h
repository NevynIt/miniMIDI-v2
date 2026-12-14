#ifndef MM1_DEVICE_BACKEND_H
#define MM1_DEVICE_BACKEND_H

#include "mm1_device_instance.h"
#include <stddef.h>

/* Owner-context notifications, after the backend has fenced any retired I/O. */
void mm1_device_configured(mm1_device *);
void mm1_device_lost(mm1_device *);

bool mm1_backend_init(mm1_device *);
void mm1_backend_pump(mm1_device *);
bool mm1_backend_read_midi(mm1_device *, uint8_t packet[4], uint64_t *at_us);
mm1_send mm1_backend_send_midi(mm1_device *, const uint8_t packet[4]);
bool mm1_backend_read_cdc(mm1_device *, uint8_t *byte);
size_t mm1_backend_write_cdc(mm1_device *, const uint8_t *, size_t);

#endif
