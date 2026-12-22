#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
// One foreground owner. Do not mount, read or detach from a callback.
// On failure discard the entire destination, even if partially overwritten.
void mount_sd(char *status, size_t capacity);
bool sd_ready(void);
bool read_sd(uint32_t lba, uint8_t *sector512);
void close_sd(void);
#ifdef __cplusplus
}
#endif
