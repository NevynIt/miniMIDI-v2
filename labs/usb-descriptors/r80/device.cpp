#include "board.hpp"
#include "device.hpp"
#include "audio.hpp"
#include "protocol.hpp"
#include "hardware/uart.h"
#include "pico/unique_id.h"
#include "tusb.h"

extern "C" const char weact_identity[] __attribute__((used, section(".r80_identity"))) =
    "miniMIDI-R80-WeAct-RP2350B/v1";
namespace r80 {
namespace {
constexpr unsigned slot = R80_OFFSET == base(1);
static_assert(base(slot) == R80_OFFSET);
static_assert(PICO_DEFAULT_UART == 0 && PICO_DEFAULT_UART_TX_PIN == 32 && PICO_DEFAULT_UART_RX_PIN == 33);
void protect() {
    Flash flash;
    armGuard(!Banks<Flash>{flash}.confirmed(slot));
}
PICO_RUNTIME_INIT_FUNC(protect, "00080");

Flash flash;
char uid[2 * PICO_UNIQUE_BOARD_ID_SIZE_BYTES + 1];
Receiver<Flash> rx{{flash}, slot, uid};
Line usbLine, uartLine;
// R43 saw service pauses longer than a full PL011 FIFO. At 115200 8N1
// this adds 44 ms of slack. Flash erases only start after a complete line.
mm::Ring<Byte, 512> serialRx;
void uartIrq() {
    static bool overflow;
    while (uart_is_readable(uart0)) {
        const auto dr = uart_get_hw(uart0)->dr;
        // A dropped byte or any UART framing/error bit poisons the frame.
        const Byte value = overflow || dr > 255 ? 0 : Byte(dr);
        overflow = !serialRx.push(&value, 1);
    }
}
BootHealth health;
uint32_t millis() {
    return to_ms_since_boot(get_absolute_time());
}

void process(unsigned port, Line& line, int c, void (*command)(const char*), void (*quiet)()) {
    uint32_t now = millis();
    if (!line.push(c, now))
        return;
    bool idle = !rx.owner;
    const char* reply = rx.dispatch(port, line, now);
    if (idle && rx.owner)
        quiet();
    if (!reply && command)
        command(line.used < 768 ? line.text : "");
    line.clear();
    if (port == usbPort) {
        if (reply)
            tud_cdc_write_str(reply);
        tud_cdc_write_flush();
    } else if (reply) {
        uart_write_blocking(uart0, reinterpret_cast<const uint8_t*>(reply), strlen(reply));
    }
    if (rx.restart != Restart::none) {
        if (port == uartPort)
            uart_tx_wait_blocking(uart0);
        auto until = make_timeout_time_ms(100);
        while (!time_reached(until))
            tud_task_ext(0, false);
        reset(rx.restart == Restart::bootsel);
    }
}
} // namespace
void init() {
    pico_get_unique_board_id_string(uid, sizeof uid);
    gpio_pull_up(33);
    gpio_set_function(33, GPIO_FUNC_UART);
    uart_init(uart0, 115200);
    uart_set_format(uart0, 8, 1, UART_PARITY_NONE);
    uart_set_hw_flow(uart0, false, false);
    gpio_set_function(32, GPIO_FUNC_UART);
    irq_set_exclusive_handler(UART0_IRQ, uartIrq);
    irq_set_enabled(UART0_IRQ, true);
    uart_set_irqs_enabled(uart0, true, false);
    auto now = millis();
    health = {!rx.banks.confirmed(slot), now, now};
}
bool busy() {
    return rx.owner != 0;
}
void disconnect() {
    usbLine.clear();
    rx.drop(usbPort);
}
void incoming(int c, void (*command)(const char*), void (*quiet)()) {
    process(usbPort, usbLine, c, command, quiet);
}
void poll(bool ready, uint32_t pulse, void (*quiet)()) {
    uint32_t now = millis();
    rx.expire(now);
    // USB enumeration is optional on a board powered by a UART-side fixture.
    // The device stack itself and both cores must be running.
    auto action = health.tick(now, time_us_32() - pulse, ready && tud_inited() && uart_is_enabled(uart0));
    if (action == Health::confirm) {
        if (!rx.banks.mark(slot, 2 * page, healthy))
            reset(false);
        health.trialBoot = false;
        armGuard(false);
    } else if (action == Health::feed)
        feed();
    Byte c;
    for (unsigned n = 0; n < 128 && serialRx.pop(&c, 1); ++n)
        process(uartPort, uartLine, c, nullptr, quiet);
}
} // namespace r80
