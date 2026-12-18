// Fixture for an ordinary RP2040 target. No target USB endpoint required.
#include "pico/stdlib.h"
#include "pico/unique_id.h"
#include "hardware/structs/watchdog.h"
#include "hardware/structs/vreg_and_chip_reset.h"
#include "hardware/uart.h"
#include <string.h>

struct State {
    uint32_t magic, boots, heartbeat, rx, tx, last, errors, reason;
    uint8_t uid[8];
    char build[48];
};
extern "C" {
volatile State __scratch_x("witness") witness;
__attribute__((noinline)) void tick() { ++witness.heartbeat; }
}
uint16_t crc(const uint8_t *buf, unsigned n) {
    uint16_t x = 0xffff;
    while (n--) {
        x ^= *buf++ << 8;
        for (unsigned k = 0; k < 8; ++k)
            x = x & 0x8000 ? (x << 1) ^ 0x1021 : x << 1;
    }
    return x;
}
int main() {
    pico_unique_board_id_t id;
    pico_get_unique_board_id(&id);
    State init{};
    init.boots = ++watchdog_hw->scratch[2];
    init.reason = vreg_and_chip_reset_hw->chip_reset;
    memcpy(init.uid, id.id, 8);
    strcpy(init.build, "target-" HUB_REV);
    memcpy((void *)&witness, &init, sizeof init);
    uart_init(uart0, 115200);
    gpio_set_function(0, GPIO_FUNC_UART);
    gpio_set_function(1, GPIO_FUNC_UART);
    uart_set_fifo_enabled(uart0, true);
    witness.magic = 0x48554231;
    uint8_t frame[32];
    unsigned n = 0;
    for (;;) {
        tick();
        if (!uart_is_readable(uart0))
            continue;
        uint8_t ch = uart_getc(uart0);
        ++witness.rx;
        if (!n && ch != 0xa5)
            continue;
        frame[n++] = ch;
        if (n < sizeof frame)
            continue;
        n = 0;
        if (crc(frame, 30) != (frame[30] | frame[31] << 8)) {
            ++witness.errors;
            continue;
        }
        uint32_t seq;
        memcpy(&seq, frame + 2, 4);
        witness.last = seq;
        frame[0] = 0x5a;
        memcpy(frame + 6, id.id, 8);
        uint16_t sum = crc(frame, 30);
        memcpy(frame + 30, &sum, 2);
        uart_write_blocking(uart0, frame, sizeof frame);
        witness.tx += sizeof frame;
    }
}
