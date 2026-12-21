// Wired R9 only. Never drive local audio or select the card in this image.
#include "pico/stdlib.h"
#include "pico/bootrom.h"
#include "pico/unique_id.h"
#include "hardware/clocks.h"
#include "hardware/dma.h"
#include "hardware/pio.h"
#include "hardware/uart.h"
#include "hardware/watchdog.h"
#include "tusb.h"
#include "host/hcd.h"
#include <cstdio>
#include <cstring>
#include <initializer_list>
static char uid[17];
static void reply(const char *text, bool usb = false) {
    if (usb) {
        tud_cdc_write_str(text);
        tud_cdc_write_char(10);
        tud_cdc_write_flush();
    } else {
        uart_puts(uart0, text);
        uart_putc_raw(uart0, '\n');
    }
}
#include "../r95/usb.hpp"
#include "../r95/verify.hpp"
#include "interfaces.hpp"
#ifdef R131_CARD
#include "card.hpp"
#endif
static unsigned ae() {
    unsigned v = 0;
    for (unsigned pin = 18; pin <= 21; ++pin)
        v |= ((io_bank0_hw->io[pin].status >> IO_BANK0_GPIO0_STATUS_OETOPAD_LSB) & 1u) << (pin - 18);
    return v;
}

// Separate input-only SM. Inspect state counts at the Alpha pads for the
// first descriptor SETUP only. No raw samples or packet contents leave SRAM.
static constexpr unsigned words = 4800, ch = 6;
static uint32_t samples[words];
static unsigned attached, removed, ok, failed, setup, resets, ends, first, last, result;
static void prepare() {
    pio_sm_claim(pio2, 0);
    dma_channel_claim(ch);
    pio2->instr_mem[0] = pio_encode_in(pio_pins, 2);
    auto sm = pio_get_default_sm_config();
    sm_config_set_in_pins(&sm, 16);
    sm_config_set_wrap(&sm, 0, 0);
    sm_config_set_clkdiv(&sm, 2);
    sm_config_set_in_shift(&sm, true, true, 32);
    sm_config_set_fifo_join(&sm, PIO_FIFO_JOIN_RX);
    pio_sm_init(pio2, 0, 0, &sm);
    auto cfg = dma_channel_get_default_config(ch);
    channel_config_set_dreq(&cfg, pio_get_dreq(pio2, 0, false));
    channel_config_set_read_increment(&cfg, false);
    channel_config_set_write_increment(&cfg, true);
    dma_channel_configure(ch, &cfg, samples, &pio2->rxf[0], words, false);
}
extern "C" {
void __real_hcd_event_handler(const hcd_event_t *, bool);
void __wrap_hcd_event_handler(const hcd_event_t *ev, bool irq) {
    if (ev->event_id == HCD_EVENT_DEVICE_ATTACH)
        ++attached;
    if (ev->event_id == HCD_EVENT_DEVICE_REMOVE)
        ++removed;
    if (ev->event_id == HCD_EVENT_XFER_COMPLETE) {
        result = ev->xfer_complete.result;
        if (result == XFER_RESULT_SUCCESS)
            ++ok;
        else
            ++failed;
    }
    __real_hcd_event_handler(ev, irq);
}
bool __real_hcd_setup_send(uint8_t, uint8_t, const uint8_t *);
bool __wrap_hcd_setup_send(uint8_t rh, uint8_t addr, const uint8_t *p) {
    if (setup++ == 0) {
        first = time_us_32() - bus::started;
        dma_channel_start(ch);
        pio_sm_set_enabled(pio2, 0, true);
    }
    last = time_us_32() - bus::started;
    return __real_hcd_setup_send(rh, addr, p);
}
void __real_hcd_port_reset(uint8_t);
void __real_hcd_port_reset_end(uint8_t);
void __wrap_hcd_port_reset(uint8_t rh) {
    ++resets;
    __real_hcd_port_reset(rh);
}
void __wrap_hcd_port_reset_end(uint8_t rh) {
    ++ends;
    __real_hcd_port_reset_end(rh);
}
}
static void report() {
    char s[160];
    snprintf(s, sizeof s,
             "ROOT attach=%u remove=%u reset=%u/%u frames=%lu setup=%u first_us=%u last_us=%u ok=%u fail=%u "
             "last=%u audio_oe=%u",
             attached, removed, resets, ends, (unsigned long)pio_usb_host_get_frame_number(), setup, first,
             last, ok, failed, result, ae());
    reply(s);
    if (!setup || dma_channel_is_busy(ch))
        return;
    pio_sm_set_enabled(pio2, 0, false);
    unsigned h[4]{}, packets = 0, sections = 0, gap = 0;
    for (auto word : samples) {
        for (int i = 0; i < 16; ++i, word >>= 2) {
            unsigned pair = (word & 3) ^ 3; // Pico-PIO-USB inverts both inputs
            ++h[pair];
            if (pair == 0) {
                if (++gap == 7)
                    ++packets;
            } else {
                if (gap)
                    ++sections;
                gap = 0;
            }
        }
    }
    snprintf(s, sizeof s, "PADS at_60MHz SE0=%u J=%u K=%u SE1=%u low_runs=%u runs_ge_7=%u", h[0], h[1], h[2],
             h[3], sections, packets);
    reply(s);
}
static void read_pads() {
    // Hold CS deasserted by pull-up. Let each input settle with IE off.
    for (unsigned pin : {13, 12, 11, 10}) {
        gpio_init(pin);
        gpio_set_pulls(pin, pin == 13, pin != 13);
    }
    for (unsigned step = 0; step < 3; ++step) {
        for (unsigned pin : {10, 11, 12})
            gpio_set_pulls(pin, step == 1, step != 1);
        for (unsigned pin : {10, 11, 12, 18, 19})
            gpio_set_input_enabled(pin, false);
        sleep_ms(25);
        for (unsigned pin : {10, 11, 12, 18, 19})
            gpio_set_input_enabled(pin, true);
        sleep_ms(1);
        char s[96];
        snprintf(s, sizeof s, "PASSIVE up=%u CLK/MOSI/MISO/CS=%u%u%u%u BCLK/WS=%u%u audio_oe=%u", step == 1,
                 verify::raw(10), verify::raw(11), verify::raw(12), verify::raw(13), verify::raw(18),
                 verify::raw(19), ae());
        reply(s);
    }
    for (unsigned pin : {10, 11, 12})
        gpio_deinit(pin);
    reply("END");
}
static void command(const char *s, bool usb) {
    char out[160];
    if (bus::active)
        return bus::finish();
    if (!strcmp(s, "id") || !strcmp(s, "INFO")) {
        snprintf(out, sizeof out,
                 "LINK 1.0 chip=RP2350B uid=%s via=%s tx=32 rx=33 ms=%lu build=R131 audio_oe=%u", uid,
                 usb ? "usb" : "uart", (unsigned long)to_ms_since_boot(get_absolute_time()), ae());
    } else if (!strcmp(s, "reboot") || !strcmp(s, "bootsel") || !strcmp(s, "BOOTSEL")) {
        snprintf(out, sizeof out, "OK %s %s", s, uid);
        reply(out, usb);
        sleep_ms(70);
        if (!strcmp(s, "reboot"))
            watchdog_reboot(0, 0, 10);
        else
            reset_usb_boot(0, 0);
        while (true)
            tight_loop_contents();
    } else if (!usb && !strcmp(s, "INPUT"))
        verify::inputs(out, sizeof out);
#ifdef R131_CARD
    else if (!usb && !strcmp(s, "SD0") && !ae()) {
        card::probe(out, sizeof out);
        reply(out);
        uart_tx_wait_blocking(uart0);
        watchdog_reboot(0, 0, 5);
        while (true)
            tight_loop_contents();
    }
#endif
    else if (!usb && !strcmp(s, "PAD"))
        return read_pads();
    else if (!usb && (!strcmp(s, "HOST") || !strcmp(s, "HOST1")) && !ae()) {
        prepare();
        pio_usb_configuration_t cfg = PIO_USB_DEFAULT_CONFIG;
        cfg.pin_dp = 16;
        cfg.tx_ch = 7;
        cfg.pio_tx_num = cfg.pio_rx_num = s[4] == '1';
        tusb_rhport_init_t host{TUSB_ROLE_HOST, TUSB_SPEED_FULL};
        bus::started = time_us_32();
        bus::active = tuh_configure(1, TUH_CFGID_RPI_PIO_USB_CONFIGURATION, &cfg) && tusb_init(1, &host);
        reply(bus::active ? (cfg.pio_rx_num ? "HOST GP16+ GP17- DMA7 PIO1" : "HOST GP16+ GP17- DMA7 PIO0")
                          : "HOST init error");
        return;
    } else
        strcpy(out, "ERR");
    reply(out, usb);
}
struct Parser {
    char buf[64]{};
    unsigned n = 0;
    bool bad = false;
    void feed(unsigned byte, bool usb) {
        if (byte == '\n') {
            buf[n] = 0;
            if (n && !bad)
                command(buf, usb);
            n = 0;
            bad = false;
        } else if (byte != '\r') {
            if (byte < 32 || byte > 126 || n + 1 >= sizeof buf)
                bad = true;
            else
                buf[n++] = char(byte);
        }
    }
};
int main() {
    static_assert(!PICO_RP2350A && PICO_NO_FLASH);
    for (unsigned pin : {18, 19, 20, 21}) {
        gpio_init(pin);
        gpio_pull_down(pin);
    }
    if (watchdog_enable_caused_reboot())
        reset_usb_boot(0, 0);
    watchdog_enable(2500, true);
    pico_get_unique_board_id_string(uid, sizeof uid);
    if (strcmp(uid, "A1257247063E2178") || ae())
        reset_usb_boot(0, 0);
    set_sys_clock_khz(120000, true);
    uart_init(uart0, 115200);
    gpio_pull_up(33);
    gpio_set_function(32, GPIO_FUNC_UART);
    gpio_set_function(33, GPIO_FUNC_UART);
    tusb_rhport_init_t dev{TUSB_ROLE_DEVICE, TUSB_SPEED_FULL};
    if (!tusb_init(0, &dev))
        reset_usb_boot(0, 0);
    Parser p, q;
    bool checked = false;
    for (;;) {
        for (int i = 0; i < 32 && uart_is_readable(uart0); ++i)
            p.feed(uart_get_hw(uart0)->dr, false);
        tud_task_ext(0, false);
        if (bus::active && time_us_32() - bus::started > 7950000) {
            report();
            bus::finish();
        }
        bus::poll();
        if (bus::active && !checked && time_us_32() - bus::started > 4000000) {
            checked = true;
            interfaces::check();
        }
        if (tud_cdc_connected())
            for (int i = 0; i < 32 && tud_cdc_available(); ++i)
                q.feed(tud_cdc_read_char(), true);
        watchdog_update();
    }
}
