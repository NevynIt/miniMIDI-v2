#pragma once
#include <stdint.h>

typedef struct {
    uint8_t clk, dio, tx, rx, run, uart;
} Pins;
enum { UART_PIO = 2 };
#ifdef HUB_PIO1
#define FIRST_UART UART_PIO
#else
#define FIRST_UART 1
#endif
// Probe GPIO numbers. Each TX connects to target RX. The sides profile uses
// only the two long edges and reserves no RUN leads.
#ifdef HUB_SIDES
#ifdef HUB_RUN
#error The sides wiring has no RUN leads
#endif
enum { SIGNAL_COUNT = 12 };
static const Pins pins[3] = {
    {2, 3, 4, 5, UINT8_MAX, 1}, {6, 7, 0, 1, UINT8_MAX, 0}, {26, 27, 28, 29, UINT8_MAX, UART_PIO}};
#else
enum { SIGNAL_COUNT = 15 };
static const Pins pins[3] = {
    {2, 3, 4, 5, 1, FIRST_UART}, {6, 7, 12, 13, 26, 0}, {10, 11, 8, 9, 27, UART_PIO}};
#endif
#ifdef HUB_RUN
#define RUN_MASK 7u
#else
#define RUN_MASK 0u
#endif
#define BIT_PIN(n) (1u << (n))
static inline uint32_t signal_mask(void) {
    uint32_t mask = 0;
    for (int i = 0; i < 3; ++i) {
        const Pins p = pins[i];
        mask |= BIT_PIN(p.clk) | BIT_PIN(p.dio) | BIT_PIN(p.tx) | BIT_PIN(p.rx);
        if (p.run != UINT8_MAX)
            mask |= BIT_PIN(p.run);
    }
    return mask;
}
