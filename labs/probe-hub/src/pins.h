#pragma once
#include <stdint.h>
#include "ports.h"

typedef struct {
    uint8_t clk, dio, tx, rx, run, uart;
} Pins;
enum { UART_PIO = 2 };
#ifdef HUB_PIO1
#define FIRST_UART UART_PIO
#else
#define FIRST_UART 1
#endif
// TX goes to the target's RX. Port numbers do not select musical roles.
#if defined(HUB_FOUR)
#if defined(HUB_RUN) || defined(HUB_BENCH) || defined(HUB_SIDES) || defined(HUB_LED)
#error The four-port spare has no RUN, LED or installed harness
#endif
enum { SIGNAL_COUNT = 16 };
// Zero clockwise from GP0. Each cable is TX, RX, SWCLK, SWDIO plus true GND.
static const Pins pins[HUB_PORTS] = {
    {2, 3, 0, 1, UINT8_MAX, 0},
    {6, 7, 4, 5, UINT8_MAX, 1},
    {11, 12, 9, 10, UINT8_MAX, UART_PIO},
    {28, 29, 26, 27, UINT8_MAX, UART_PIO}};
#elif defined(HUB_SIDES) || defined(HUB_BENCH)
#ifdef HUB_RUN
#error The long-edge profiles have no RUN leads
#endif
enum { SIGNAL_COUNT = 12 };
#ifdef HUB_BENCH
// The installed harness puts A on the left. B's purple clock is above
// its blue data pin in GPIO number, so SWDIO is not always SWCLK + 1.
static const Pins pins[HUB_PORTS] = {
    {26, 27, 28, 29, UINT8_MAX, UART_PIO},
    {3, 2, 0, 1, UINT8_MAX, 0},
    {6, 7, 4, 5, UINT8_MAX, 1}};
#else
static const Pins pins[HUB_PORTS] = {
    {2, 3, 4, 5, UINT8_MAX, 1}, {6, 7, 0, 1, UINT8_MAX, 0}, {26, 27, 28, 29, UINT8_MAX, UART_PIO}};
#endif
#else
enum { SIGNAL_COUNT = 15 };
static const Pins pins[HUB_PORTS] = {
    {2, 3, 4, 5, 1, FIRST_UART}, {6, 7, 12, 13, 26, 0}, {10, 11, 8, 9, 27, UART_PIO}};
#endif
#ifdef HUB_RUN
#define RUN_MASK 7u
#else
#define RUN_MASK 0u
#endif
#define BIT_PIN(n) (1u << (n))
static inline uint32_t swd_mask(Pins p) { return BIT_PIN(p.clk) | BIT_PIN(p.dio); }
static inline uint32_t signal_mask(void) {
    uint32_t mask = 0;
    for (int i = 0; i < HUB_PORTS; ++i) {
        const Pins p = pins[i];
        mask |= swd_mask(p) | BIT_PIN(p.tx) | BIT_PIN(p.rx);
        if (p.run != UINT8_MAX)
            mask |= BIT_PIN(p.run);
    }
    return mask;
}
