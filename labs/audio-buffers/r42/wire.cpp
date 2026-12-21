#include "wire.hpp"
#include "hardware/dma.h"
#include "hardware/pio.h"
#include "hardware/watchdog.h"
#include "pico/stdlib.h"
#include "transport.pio.h"
#include <cstdio>
#include <initializer_list>

// Exclusive maintenance mode. SM0 drives the assigned lane. SM1 receives
// A's stream everywhere. During receipt clocks A also samples SM2 and SM3.
namespace update42 {
namespace {
constexpr unsigned Capacity = MaxWords + Words;
constexpr uint32_t Ready = (1u << 5) | (1u << 6);
PIO const p = pio1;
unsigned role, tx, rx, dma[4], lastWords;
uint32_t lastEdge;
uint32_t outbound[MaxWords], observed[Capacity], replies[2][ReceiptWords];
uint8_t incoming[MaxBytes], answers[2][ReceiptBytes];
char captured[38];
bool servicing;
Handler handler;
Fault scheduled;

void park() {
    // Drop the output mux before changing SM configuration or sideset.
    for (unsigned pin : {4u, 5u, 6u, 8u, 9u}) {
        gpio_init(pin);
        gpio_pull_down(pin);
    }
    pio_set_sm_mask_enabled(p, 15, false);
    for (unsigned i = 0; i < 4; i++) {
        dma_channel_abort(dma[i]);
        pio_sm_clear_fifos(p, i);
    }
    pio_sm_set_consecutive_pindirs(p, 0, 4, 6, false);
    pio_sm_set_pins_with_mask(p, 0, 0, (3u << 8) | (7u << 4));
    p->fdebug = 0xffffffff;
}
void listen(unsigned sm, uint32_t *buffer, unsigned words) {
    auto cfg = listen_program_get_default_config(rx);
    sm_config_set_in_pins(&cfg, 3 + sm);
    sm_config_set_in_shift(&cfg, false, true, 32);
    sm_config_set_fifo_join(&cfg, PIO_FIFO_JOIN_RX);
    pio_sm_init(p, sm, rx, &cfg);
    auto c = dma_channel_get_default_config(dma[sm]);
    channel_config_set_read_increment(&c, false);
    channel_config_set_write_increment(&c, true);
    channel_config_set_dreq(&c, pio_get_dreq(p, sm, false));
    dma_channel_configure(dma[sm], &c, buffer, &p->rxf[sm], words, true);
    pio_sm_set_enabled(p, sm, true);
}
void arm() {
    park();
    lastWords = 0;
    listen(1, observed, Capacity);
}
unsigned received() { return Capacity - dma_channel_hw_addr(dma[1])->transfer_count; }
void start(const uint32_t *data, unsigned n) {
    const unsigned pin = 4 + role;
    auto cfg = role ? follower_program_get_default_config(tx) : leader_program_get_default_config(tx);
    sm_config_set_out_pins(&cfg, pin, 1);
    sm_config_set_set_pins(&cfg, pin, 1);
    sm_config_set_out_shift(&cfg, false, true, 32);
    sm_config_set_fifo_join(&cfg, PIO_FIFO_JOIN_TX);
    if (!role) {
        sm_config_set_clkdiv_int_frac(&cfg, 4, 226); // 120 MHz / (48 kHz * 512)
        sm_config_set_sideset_pins(&cfg, 8);
        pio_sm_set_consecutive_pindirs(p, 0, 8, 2, true);
        pio_gpio_init(p, 8);
        pio_gpio_init(p, 9);
    } else {
        // After a complete request, a steady high means the receipt is
        // loaded. The first receipt bit is also high. Only on private pins!
        pio_sm_set_pins_with_mask(p, 0, 1u << pin, 1u << pin);
    }
    pio_sm_set_consecutive_pindirs(p, 0, pin, 1, true);
    pio_sm_init(p, 0, tx, &cfg);
    if (!role) {
        pio_sm_put(p, 0, 254);
        pio_sm_exec(p, 0, pio_encode_out(pio_y, 32));
    }
    auto c = dma_channel_get_default_config(dma[0]);
    channel_config_set_dreq(&c, pio_get_dreq(p, 0, true));
    dma_channel_configure(dma[0], &c, &p->txf[0], data, n, true);
    busy_wait_us_32(3);
    if (!role)
        pio_gpio_init(p, pin);
    pio_sm_set_enabled(p, 0, true);
    if (role)
        pio_gpio_init(p, pin);
}
bool burst(const uint32_t *data, unsigned words, bool feedback) {
    listen(1, observed, Capacity);
    if (feedback) {
        listen(2, replies[0], ReceiptWords);
        listen(3, replies[1], ReceiptWords);
    }
    start(data, words);
    uint32_t t = time_us_32();
    while (received() < words && time_us_32() - t < 10000)
        tight_loop_contents();
    busy_wait_us_32(3);
    bool ok = received() == words && !(p->fdebug & PIO_FDEBUG_RXSTALL_BITS) &&
              (!feedback || (!dma_channel_is_busy(dma[2]) && !dma_channel_is_busy(dma[3])));
    park();
    return ok && !memcmp(observed, data, words * 4);
}
void say(const char *s) {
    uart_puts(uart0, s);
    uart_putc_raw(uart0, '\n');
}
} // namespace
void init(unsigned lane, Handler handle) {
    role = lane;
    handler = handle;
    tx = pio_add_program(p, role ? &follower_program : &leader_program);
    rx = pio_add_program(p, &listen_program);
    for (unsigned &ch : dma)
        ch = dma_claim_unused_channel(true);
    if (role)
        arm();
    else
        park();
}
bool capture(const char *s) {
    if (!servicing)
        return false;
    strncpy(captured, s, sizeof captured - 1);
    return true;
}
void poll() {
    unsigned n = received();
    if (!n)
        return;
    if (n != lastWords) {
        lastWords = n;
        lastEdge = time_us_32();
        return;
    }
    if (time_us_32() - lastEdge < 100)
        return;
    bool stall = p->fdebug & PIO_FDEBUG_RXSTALL_BITS;
    park();
    unsigned dest = (observed[0] >> 16) & 255;
    unsigned serial = n > 1 ? observed[1] >> 16 : 0;
    unsigned len = n > 1 ? observed[1] & 65535 : 0;
    auto err = stall ? "STALL" : decode(observed, n, dest, Data, incoming, MaxBytes);
    unsigned check = err ? 0 : seq(incoming + len - 2);
    const char *status = err;
    if (!err) {
        if (dest != B)
            status = role == C ? "REJECT PEER" : "SKIP";
        else if (role == C)
            status = "SEEN";
        else {
            captured[0] = 0;
            servicing = true;
            handler(incoming, len);
            servicing = false;
            status = captured[0] ? captured : "EMPTY";
        }
    }
    receipt(outbound, role, serial, n, dest, check, status);
    listen(1, observed, Capacity);
    start(outbound, ReceiptWords);
    uint32_t t = time_us_32();
    while (received() < ReceiptWords && time_us_32() - t < 180000)
        tight_loop_contents();
    busy_wait_us_32(3);
    arm();
}
bool injectCommand(const char *s) {
    if (*s != '!')
        return false;
    if (!strcmp(s, "!lost"))
        scheduled = Fault::Lost;
    else if (!strcmp(s, "!dup"))
        scheduled = Fault::Duplicate;
    else if (!strcmp(s, "!crc"))
        scheduled = Fault::Corrupt;
    else if (!strcmp(s, "!cut"))
        scheduled = Fault::Clock;
    else
        return false;
    say("SET");
    return true;
}
void send(unsigned dest, const uint8_t *packet, unsigned len, bool control, Fault fault) {
    if (scheduled != Fault::None)
        fault = scheduled;
    scheduled = Fault::None;
    const unsigned id = seq(packet), check = seq(packet + len - 2);
    static const uint32_t clocks[ReceiptWords] = {};
    for (unsigned attempt = 1; attempt <= 3; ++attempt) {
        watchdog_update();
        auto f = (attempt == 1 || fault == Fault::Exhaust) ? fault : Fault::None;
        auto t = time_us_32();
        unsigned n = inject(outbound, encode(outbound, dest, Data, packet, len), f);
        bool loop = burst(outbound, n, false);
        uint32_t sent = time_us_32();
        while ((gpio_get_all() & Ready) != Ready && time_us_32() - sent < 210000)
            tight_loop_contents();
        bool ready = (gpio_get_all() & Ready) == Ready;
        bool got = ready && burst(clocks, ReceiptWords, true);
        uint32_t end = time_us_32();
        busy_wait_us_32(250);
        const char *b = got ? readReceipt(replies[0], B, answers[0], id, dest) : nullptr;
        const char *c = got ? readReceipt(replies[1], C, answers[1], id, dest) : nullptr;
        unsigned nb = b ? seq(answers[0] + 2) : 0, nc = c ? seq(answers[1] + 2) : 0;
        bool accepted = loop && b && c && nb == n && nc == n && seq(answers[0] + 6) == check &&
                        seq(answers[1] + 6) == check &&
                        (dest == B ? !strcmp(c, "SEEN") : !strcmp(c, "REJECT PEER") && !strcmp(b, "SKIP"));
        char msg[160];
        snprintf(msg, sizeof msg, "@%u %u %u %u %u %u %s|%s|%u %u %u %u %u", id, dest, attempt, n, nb, nc,
                 b ? b : "-", c ? c : "-", sent - t, end - t, unsigned(f), unsigned(loop), unsigned(ready));
        say(msg);
        if (!accepted || f == Fault::Exhaust || f == Fault::Suppress)
            continue;
        if (control) {
            uart_putc_raw(uart0, '0' + attempt);
            uart_putc_raw(uart0, ' ');
        }
        return say(dest == B ? b : c);
    }
    say(control ? "EXHAUSTED 3" : "NO REPLY");
}
} // namespace update42
