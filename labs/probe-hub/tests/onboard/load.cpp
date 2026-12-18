// Deterministic host load for the virtual controller, using actual RP2040 serial engines.
#include "controller.hpp"
#include "pins.h"
#include "hardware/pio.h"
#include "hardware/uart.h"
#include "pico/stdlib.h"
#include <cstring>

void loopback() {
    // First call before enabling any port keeps unused RXs idle in this fixture.
    // On the second call, route the PL011s internally and point each PIO RX at
    // its TX pad. The production board has no such connections.
    for (const auto &p : pins) {
        gpio_pull_up(p.rx);
        if (p.uart != UART_PIO) {
            auto *u = uart_get_hw(p.uart == 0 ? uart0 : uart1);
            if (u->cr & UART_UARTCR_UARTEN_BITS)
                hw_set_bits(&u->cr, UART_UARTCR_LBE_BITS);
            continue;
        }
        for (unsigned i = 0; i < 4; i++) {
            auto &sm = pio1->sm[i];
            if (!(pio1->ctrl & (1u << i)) || (sm.pinctrl & PIO_SM0_PINCTRL_IN_BASE_BITS) !=
                                                 (unsigned(p.rx) << PIO_SM0_PINCTRL_IN_BASE_LSB))
                continue;
            pio_sm_set_enabled(pio1, i, false);
            hw_write_masked(&sm.pinctrl, p.tx << PIO_SM0_PINCTRL_IN_BASE_LSB,
                            PIO_SM0_PINCTRL_IN_BASE_BITS);
            hw_write_masked(&sm.execctrl, p.tx << PIO_SM0_EXECCTRL_JMP_PIN_LSB,
                            PIO_SM0_EXECCTRL_JMP_PIN_BITS);
            pio_sm_clear_fifos(pio1, i);
            pio_sm_restart(pio1, i);
            pio_sm_exec(pio1, i,
                        pio_encode_jmp((sm.execctrl & PIO_SM0_EXECCTRL_WRAP_BOTTOM_BITS) >>
                                       PIO_SM0_EXECCTRL_WRAP_BOTTOM_LSB));
            pio_sm_set_enabled(pio1, i, true);
        }
    }
}

namespace {
Result &r = mailbox.load;
uint32_t started, previous, duration, stall, lastMs, deadline, issued, target, step, bins[4001];
bool pending;
constexpr uint8_t connect[] = {2, 1}, sequence[] = {0x12, 8, 0xff},
                  queue[] = {0x7e, 1, 0x12, 8, 0xff};
uint8_t pattern(unsigned i, uint32_t offset) {
    // The high byte gives each position in each stream an independently checkable value.
    return uint8_t(((offset + 1) * 0x9e3779b9u) >> 24) ^ uint8_t(57 * i);
}
void traffic(uint32_t ms) {
    uint8_t buf[64];
    unsigned due = (ms < duration ? ms : duration) * 1088 / 100;
    for (unsigned i = 0; i < 3; i++) {
        unsigned ep = 5 + 2 * i;
        unsigned n = due - r.sent[i];
        if (n > 64)
            n = 64;
        if (n && ready(ep)) {
            for (unsigned j = 0; j < n; ++j)
                buf[j] = pattern(i, r.sent[i] + j);
            if (deliver(ep, buf, n))
                r.sent[i] += n;
        }
        if (i == 2 && ms >= duration / 2 && ms < duration / 2 + stall)
            continue;
        int got = receive(ep | 0x80, buf, sizeof buf);
        for (int j = 0; j < got; j++) {
            uint32_t crc = ~mailbox.crc[i] ^ buf[j];
            for (int bit = 0; bit < 8; ++bit)
                crc = (crc >> 1) ^ ((crc & 1) ? 0xedb88320u : 0);
            mailbox.crc[i] = ~crc;
            if (buf[j] != pattern(i, r.received[i])) {
                if (!r.mismatch[i])
                    r.firstBad[i] = r.received[i];
                ++r.mismatch[i];
            }
            ++r.received[i];
        }
    }
}

const char *command() {
    static const char *select[] = {"SELECT 1\n", "SELECT 2\n", "SELECT 3\n"};
    static const char *reset[] = {"RESET 1\n", "RESET 2\n", "RESET 3\n"};
    if (step == 0)
        return select[target];
    if (step == 4)
        return select[(target + 1) % 3];
    if (step == 5)
        return "RELEASE FORCE\n";
    if (step == 6)
        return reset[target];
    return "STATUS\n";
}

void exercise(uint32_t now, uint32_t elapsed) {
    const bool dap = step == 1 || step == 2;
    if (pending) {
        uint8_t buf[65]{};
        int n = receive(dap ? 0x81 : 0x83, buf, 64);
        if (n <= 0)
            return;
        uint32_t us = now - issued;
        if (dap) {
            if (buf[0] != (step == 1 ? 2 : 0x12) || buf[1] != (step == 1 ? 1 : 0))
                ++mailbox.failures;
        } else {
            const char *expected = step == 0   ? "OK SELECT"
                                   : step == 4 ? "ERR BUSY"
                                   : step == 5 ? "OK RELEASE"
                                   : step == 6 ? "ERR NO_TARGET"
                                               : "OK STATUS";
            if (strncmp((char *)buf, expected, strlen(expected)))
                ++mailbox.failures;
            if (step == 6)
                ++r.resets;
            if (us > r.max)
                r.max = us;
            if (us > 50000)
                ++r.timeout;
            ++bins[us < 4000 ? us : 4000];
            ++r.samples;
        }
        pending = false;
        if (++step == 10) {
            step = 0;
            target = (target + 1) % 3;
            ++r.cycles;
        }
        return;
    }
    if (elapsed < deadline || deadline >= duration * 1000u)
        return;
    if (step == 3) {
        if (deliver(1, queue, sizeof queue)) {
            ++step;
            deadline += 10000;
        }
        return;
    }
    if (dap) {
        if (!(step == 1 ? deliver(1, connect, sizeof connect)
                        : deliver(1, sequence, sizeof sequence)))
            return;
    } else {
        const char *text = command();
        if (!deliver(3, text, strlen(text)))
            return;
    }
    issued = now;
    pending = true;
    deadline += 10000;
}
} // namespace

void beginLoad(uint32_t now) {
    r = {};
    memset(mailbox.crc, 0, sizeof mailbox.crc);
    memcpy(&duration, mailbox.input, 4);
    memcpy(&stall, mailbox.input + 4, 4);
    if (!duration || duration > 120000 || duration % 100 || stall > duration / 2) {
        ++mailbox.failures;
        duration = 100;
    }
    memset(bins, 0, sizeof bins);
    started = previous = now;
    deadline = step = target = lastMs = 0;
    pending = false;
}
bool runLoad(uint32_t now) {
    uint32_t elapsed = now - started;
    if (now - previous > r.maxGap)
        r.maxGap = now - previous;
    previous = now;
    if (elapsed >= 1000 * (lastMs + 1)) {
        lastMs = elapsed / 1000;
        traffic(lastMs);
    }
    exercise(now, elapsed);
    if (lastMs < duration + 150)
        return false;
    r.duration = elapsed;
    unsigned cumulative = 0;
    for (unsigned i = 0; i <= 4000; i++) {
        cumulative += bins[i];
        if (100 * cumulative >= 99 * r.samples) {
            r.p99 = i;
            break;
        }
    }
    if (r.cycles != duration / 100 || pending)
        ++mailbox.failures;
    return true;
}
