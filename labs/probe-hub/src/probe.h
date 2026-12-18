#pragma once
#include <stdint.h>
#include <stdbool.h>
#ifdef __cplusplus
extern "C" {
#endif
void probe_set_swclk_freq(unsigned khz);
void probe_write_bits(unsigned n, uint32_t data);
uint32_t probe_read_bits(unsigned n);
void probe_hiz_clocks(unsigned n);
void probe_read_mode(void);
void probe_write_mode(void);
void probe_init(void);
void probe_deinit(void);
void probe_assert_reset(bool release);
int probe_reset_level(void);
bool swd_expired(void);
void swd_setup(void);
void swd_start(unsigned slot);
void swd_release(void);
bool swd_reset(unsigned slot, bool run);
unsigned swd_command(const uint8_t *request, uint8_t *response);
#ifdef __cplusplus
}
#endif
