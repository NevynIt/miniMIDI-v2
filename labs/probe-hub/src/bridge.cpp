#include <initializer_list>
#include "io.hpp"
#include "pins.h"
#include "ring.hpp"
#include "hardware/clocks.h"
#include "hardware/pio.h"
#include "hardware/uart.h"
#include "pico/stdlib.h"
#include "uart.pio.h"

namespace {
constexpr unsigned depth = 2048;
hub::Hub *hubState;
repeating_timer_t timer;
unsigned txCode, rxCode;
struct Pair {
    Ring<depth> rx, tx;
    unsigned txSM = 0, rxSM = 0;
    cdc_line_coding_t line{115200, 0, 0, 8};
    bool valid = true;
} pairs[3];
uart_inst_t *dev(unsigned i) { return pins[i].uart == 0 ? uart0 : uart1; }

// No USB, waiting, allocation or formatting in the interrupt path.
bool pump(repeating_timer_t *) {
    for (unsigned i = 0; i < 3; i++) {
        auto &stats = hubState->io.ports[i];
        if (!stats.enabled)
            continue;
        auto &p = pairs[i];
        bool soft = pins[i].uart == UART_PIO;
        auto hw = dev(i);
        if (soft) {
            uint32_t mask = 1u << (PIO_FDEBUG_RXSTALL_LSB + p.rxSM);
            if (pio1->fdebug & mask) {
                ++stats.dropped;
                pio1->fdebug = mask;
            }
            if (pio_interrupt_get(pio1, 4 + p.rxSM)) {
                ++stats.errors;
                pio_interrupt_clear(pio1, 4 + p.rxSM);
            }
        }
        for (unsigned k = 0; k < 16; k++) {
            if (soft ? pio_sm_is_rx_fifo_empty(pio1, p.rxSM) : !uart_is_readable(hw))
                break;
            uint32_t word = soft ? pio_sm_get(pio1, p.rxSM) >> 24 : uart_get_hw(hw)->dr;
            if (word & UART_UARTDR_OE_BITS)
                ++stats.dropped;
            if (word & 0x700)
                ++stats.errors;
            ++stats.rx;
            if (!p.rx.put(uint8_t(word)))
                ++stats.dropped;
        }
        for (unsigned k = 0; k < 16; k++) {
            if (soft ? pio_sm_is_tx_fifo_full(pio1, p.txSM) : !uart_is_writable(hw))
                break;
            uint8_t v;
            if (!p.tx.take(v))
                break;
            if (soft)
                pio_sm_put(pio1, p.txSM, v);
            else
                uart_get_hw(hw)->dr = v;
            ++stats.tx;
        }
    }
    return true;
}
void setupPio(unsigned i) {
    auto &p = pairs[i];
#ifdef HUB_LOOPBACK
    // Test only. Move one byte between the two FIFOs of a single machine
    // every ten bit times. No GPIO instructions, mux changes or pad pulls.
    // The bare Pico test exercises the actual TX and RX programs separately.
    static const uint16_t echo[] = {
        uint16_t(pio_encode_pull(false, true) | pio_encode_delay(31)),
        uint16_t(pio_encode_in(pio_osr, 8) | pio_encode_delay(31)),
        uint16_t(pio_encode_push(false, true) | pio_encode_delay(15)),
    };
    static const pio_program loop = {echo, 3, -1, 0};
    static const unsigned pc = pio_add_program(pio1, &loop);
    auto cfg = pio_get_default_sm_config();
    sm_config_set_clkdiv(&cfg, float(clock_get_hz(clk_sys)) / (p.line.bit_rate * 8));
    sm_config_set_wrap(&cfg, pc, pc + 2);
    sm_config_set_in_shift(&cfg, true, false, 32);
    p.rxSM = p.txSM;
    pio_sm_init(pio1, p.txSM, pc, &cfg);
    pio_sm_set_enabled(pio1, p.txSM, true);
#else
    auto cfg = hub_tx_program_get_default_config(txCode);
    float div = float(clock_get_hz(clk_sys)) / (p.line.bit_rate * 8);
    sm_config_set_clkdiv(&cfg, div);
    sm_config_set_sideset_pins(&cfg, pins[i].tx);
    sm_config_set_out_pins(&cfg, pins[i].tx, 1);
    sm_config_set_out_shift(&cfg, true, false, 32);
    sm_config_set_fifo_join(&cfg, PIO_FIFO_JOIN_TX);
    pio_sm_init(pio1, p.txSM, txCode, &cfg);
    uint32_t bit = BIT_PIN(pins[i].tx);
    pio_sm_set_pins_with_mask(pio1, p.txSM, bit, bit);
    pio_sm_set_consecutive_pindirs(pio1, p.txSM, pins[i].tx, 1, true);
    cfg = hub_rx_program_get_default_config(rxCode);
    sm_config_set_clkdiv(&cfg, div);
    sm_config_set_in_pins(&cfg, pins[i].rx);
    sm_config_set_jmp_pin(&cfg, pins[i].rx);
    sm_config_set_in_shift(&cfg, true, false, 32);
    sm_config_set_fifo_join(&cfg, PIO_FIFO_JOIN_RX);
    pio_sm_init(pio1, p.rxSM, rxCode, &cfg);
    pio_gpio_init(pio1, pins[i].rx);
    pio_gpio_init(pio1, pins[i].tx);
    pio_set_sm_mask_enabled(pio1, (1u << p.txSM) | (1u << p.rxSM), true);
#endif
}
void turnOff(unsigned i) {
    auto &s = hubState->io.ports[i];
    auto &p = pairs[i];
    if (!s.enabled)
        return;
    s.enabled = false;
    __compiler_memory_barrier();
    for (unsigned n : {unsigned(pins[i].tx), unsigned(pins[i].rx)}) {
        gpio_init(n);
        gpio_disable_pulls(n);
    }
    if (pins[i].uart == UART_PIO) {
        pio_sm_set_enabled(pio1, p.txSM, false);
        pio_sm_set_enabled(pio1, p.rxSM, false);
        pio_sm_clear_fifos(pio1, p.txSM);
        pio_sm_clear_fifos(pio1, p.rxSM);
    } else
        uart_deinit(dev(i));
    s.dropped += p.rx.size() + p.tx.size();
    p.rx.clear();
    p.tx.clear();
}
} // namespace
void bridge_init(hub::Hub &h) {
    hubState = &h;
    txCode = pio_add_program(pio1, &hub_tx_program);
    rxCode = pio_add_program(pio1, &hub_rx_program);
    for (unsigned i = 0; i < 3; i++)
        if (pins[i].uart == UART_PIO) {
            pairs[i].txSM = pio_claim_unused_sm(pio1, true);
            pairs[i].rxSM = pio_claim_unused_sm(pio1, true);
        }
#ifdef HUB_LED
    unsigned pc = pio_add_program(pio0, &status_rgb_program);
    pio_sm_claim(pio0, 1);
    auto cfg = status_rgb_program_get_default_config(pc);
    sm_config_set_sideset_pins(&cfg, 16);
    sm_config_set_out_shift(&cfg, false, true, 24);
    sm_config_set_clkdiv(&cfg, float(clock_get_hz(clk_sys)) / 8000000);
    pio_sm_init(pio0, 1, pc, &cfg);
    pio_gpio_init(pio0, 16);
    pio_sm_set_consecutive_pindirs(pio0, 1, 16, 1, true);
    pio_sm_set_enabled(pio0, 1, true);
#endif
    if (!add_repeating_timer_us(-75, pump, nullptr, &timer))
        ++h.faults;
}
bool bridge_enable(unsigned slot, bool on) {
    unsigned i = slot - 1;
    auto &p = pairs[i];
    auto &s = hubState->io.ports[i];
    if (s.enabled == on)
        return true;
    turnOff(i);
    if (tud_ready()) {
        tud_cdc_n_read_flush(slot);
        tud_cdc_n_write_clear(slot);
    }
    if (!on)
        return true;
    if (!p.valid)
        return false;
    s.baud = p.line.bit_rate;
    if (pins[i].uart == UART_PIO)
        setupPio(i);
    else {
        auto hw = dev(i);
        s.baud = uart_init(hw, p.line.bit_rate);
        uart_set_format(hw, p.line.data_bits, p.line.stop_bits ? 2 : 1,
                        p.line.parity == 1   ? UART_PARITY_ODD
                        : p.line.parity == 2 ? UART_PARITY_EVEN
                                             : UART_PARITY_NONE);
        uart_set_fifo_enabled(hw, true);
#ifdef HUB_LOOPBACK
        hw_set_bits(&uart_get_hw(hw)->cr, UART_UARTCR_LBE_BITS);
#else
        gpio_set_function(pins[i].rx, GPIO_FUNC_UART);
        gpio_set_function(pins[i].tx, GPIO_FUNC_UART);
#endif
    }
    __compiler_memory_barrier();
    s.enabled = true;
    return true;
}
void bridge_coding(unsigned slot, cdc_line_coding_t const &line) {
    auto &s = hubState->io.ports[slot - 1];
    auto &p = pairs[slot - 1];
    if (!memcmp(&p.line, &line, sizeof line))
        return;
    bool enabled = s.enabled;
    turnOff(slot - 1);
    p.line = line;
    p.valid = line.bit_rate >= 1200 && line.bit_rate <= 460800 &&
              (line.stop_bits == 0 || line.stop_bits == 2) && line.parity <= 2 &&
              line.data_bits >= 5 && line.data_bits <= 8;
    if (pins[slot - 1].uart == UART_PIO && (line.parity || line.stop_bits || line.data_bits != 8))
        p.valid = false;
    if (!p.valid) {
        ++s.errors;
        return;
    }
    s.baud = line.bit_rate;
    if (enabled)
        bridge_enable(slot, true);
}
void bridge_poll() {
    for (unsigned i = 0; i < 3; i++) {
        unsigned c = i + 1;
        if (!hubState->io.ports[i].enabled || !tud_cdc_n_connected(c))
            continue;
        auto &p = pairs[i];
        uint8_t buf[128];
        unsigned space = depth - p.tx.size();
        if (space && tud_cdc_n_available(c)) {
            unsigned n = tud_cdc_n_read(c, buf, space < sizeof buf ? space : sizeof buf);
            for (unsigned k = 0; k < n; k++)
                p.tx.put(buf[k]);
        }
        unsigned n = 0, limit = tud_cdc_n_write_available(c);
        while (n < sizeof buf && n < limit && p.rx.take(buf[n]))
            ++n;
        if (n) {
            unsigned sent = tud_cdc_n_write(c, buf, n);
            hubState->io.ports[i].dropped += n - sent;
            tud_cdc_n_write_flush(c);
        }
    }
#ifdef HUB_LED
    static hub::Indicator led;
    if (auto word = led.next(time_us_32(), hubState->slot, pio_sm_is_tx_fifo_full(pio0, 1)))
        pio_sm_put(pio0, 1, word);
#endif
}
