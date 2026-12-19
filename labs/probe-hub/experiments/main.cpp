// Temporary bench measurements. All outputs except UART require a known UID and straps.
#include "pico/stdlib.h"
#include "pico/unique_id.h"
#include "pico/i2c_slave.h"
#include "hardware/watchdog.h"
#include "hardware/dma.h"
#include "hardware/spi.h"
#include <cstdio>
#include <cstdarg>
#include <cstdlib>
#include <cstring>
#include "yd_bench.hpp"
#include "panel.hpp"
#include "transport.pio.h"

static const char *ids[] = {"5044187888936B1C", "50447350C057631C", "5044187858B16B0C"};
static char uid[17], identity[64], line[768];
static int board = -1, console_dma;
static void reply(const char *fmt, ...) {
    dma_channel_wait_for_finish_blocking(console_dma);
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(line, sizeof line, fmt, ap);
    va_end(ap);
    size_t n = strlen(line);
    line[n++] = '\n';
    dma_channel_transfer_from_buffer_now(console_dma, line, n);
}
static volatile uint requests;
static void slave(i2c_inst_t *bus, i2c_slave_event_t event) {
    static uint pos;
    if (event == I2C_SLAVE_RECEIVE)
        (void)i2c_read_byte_raw(bus);
    if (event == I2C_SLAVE_FINISH)
        pos = 0;
    if (event == I2C_SLAVE_REQUEST) {
        if (!pos)
            requests++;
        i2c_write_byte_raw(bus, uid[pos++ % 16]);
    }
}
static void drain();
static void scan(uint hz, uint n, bool sliced = false) {
    uint ok[2]{}, miss[2]{}, bad[2]{}, longest[2]{}, down[2]{}, worst[2]{};
    char buf[2][17]{};
    uint actual = i2c_set_baudrate(i2c1, hz), start = time_us_32();
    for (uint i = 0; i < n; ++i)
        for (int j = 0; j < 2; ++j) {
            if (sliced)
                drain();
            uint t = time_us_32();
            int r = i2c_read_timeout_us(i2c1, 0x31 + j, (uint8_t *)buf[j], 16, false, 12000);
            uint us = time_us_32() - t;
            if (us > worst[j])
                worst[j] = us;
            if (r != 16)
                ++miss[j];
            else if (memcmp(buf[j], ids[j + 1], 16))
                ++bad[j];
            else {
                ++ok[j];
                if (down[j]) {
                    uint gap = time_us_32() - down[j];
                    if (gap > longest[j])
                        longest[j] = gap;
                    down[j] = 0;
                }
                continue;
            }
            if (!down[j])
                down[j] = t;
        }
    reply("I2C hz=%u n=%u us=%u B=%s ok=%u miss=%u wrong=%u max_us=%u recover_us=%u C=%s ok=%u miss=%u "
          "wrong=%u max_us=%u recover_us=%u",
          actual, n, time_us_32() - start, ok[0] ? ids[1] : "-", ok[0], miss[0], bad[0], worst[0], longest[0],
          ok[1] ? ids[2] : "-", ok[1], miss[1], bad[1], worst[1], longest[1]);
}
#include "transport.hpp"
#include "card.hpp"
#include "microphone.hpp"
#include "usb.hpp"

static void drain() {
    // Each pass takes a new DMA snapshot. Include work arriving during the drain.
    for (int i = 0; i < 6; ++i)
        tdm::service();
    usb::service();
}
static void command(char *s) {
    if (board < 0)
        return reply("REJECT");
    uint a, b, c;
    if (!strcmp(s, "info"))
        return reply("learn %c %s hz=%u i2c=%u tdm=%u up_ms=%u", 'A' + board, uid, clock_get_hz(clk_sys),
                     requests, tdm::rate, time_us_32() / 1000);
    if (!strcmp(s, "stop")) {
        tdm::stop();
        return reply("IDLE");
    }
    if (!board && !strcmp(s, "record") && tdm::rate) {
        tdm::length = 0;
        tdm::record = true;
        return reply("RECORD");
    }
    if (!board && !strcmp(s, "replay"))
        return tdm::replay();
    if (board == 1 && tdm::rate && !strcmp(s, "beat")) {
        tdm::beat = true;
        tdm::last_beat = tdm::stream[0].frames;
        return reply("BEAT");
    }
    if (!strcmp(s, "timing"))
        return tdm::timing();
    if (sscanf(s, "stamp %u", &a) == 1 && !tdm::rate && a >= 4 && a <= 192)
        return tdm::arm(48000, 7, a);
    if (!strcmp(s, "stats"))
        return tdm::stats();
    if (sscanf(s, "arm %u %u", &a, &b) == 2 && !tdm::rate && a >= 1000 && a <= 48000 && b > 0 && b <= 7)
        return tdm::arm(a, b);
    if (!board && !strcmp(s, "slicedscan"))
        return scan(100000, 10, true);
    if (!board && sscanf(s, "scan %u %u", &a, &b) == 2 && a >= 10000 && a <= 100000 && b <= 1000)
        return scan(a, b);
    if (!board && sscanf(s, "card %u %u %u", &a, &b, &c) == 3)
        return card::test(a, b, c);
    if (!board && !strcmp(s, "sense")) {
        for (uint i : {16u, 17u}) {
            gpio_init(i);
            gpio_pull_down(i);
        }
        busy_wait_ms(5);
        return reply("D+=%d D-=%d", gpio_get(16), gpio_get(17));
    }
    if (board == 1) {
        if (!strcmp(s, "restart")) {
            reply("RESTART");
            dma_channel_wait_for_finish_blocking(console_dma);
            uart_tx_wait_blocking(uart0);
            watchdog_reboot(0, 0, 10);
            while (true)
                tight_loop_contents();
        }
        if (!strcmp(s, "mic") || !strcmp(s, "meter"))
            return microphone(*s == 'm' && s[1] == 'e');
        if (!strcmp(s, "clear"))
            return reply("clear %d", panel::clear());
        if (!strcmp(s, "slicedshow"))
            return reply("slicedshow %d", panel::display("tagBEAT", drain));
        if (!strcmp(s, "show"))
            return reply("show %d", panel::display("tagBEAT"));
        if (!strcmp(s, "grid"))
            return reply("grid %d", panel::display("grid"));
        if (!strcmp(s, "invert")) {
            const uint8_t inv[] = {0, 0xa7};
            return reply("invert %d", panel::address && panel::write(inv, 2));
        }
        if (sscanf(s, "pixel %u", &a) == 1 && a < 22) {
            panel::light(a, "RGB"[a % 3]);
            return reply("pixel %u", a);
        }
    }
    if (usb::command(s))
        return;
    reply("UNKNOWN");
}
int main() {
    set_sys_clock_khz(120000, true);
    pico_get_unique_board_id_string(uid, sizeof uid);
    for (auto pin : {yd::id0, yd::id1}) {
        gpio_init(pin);
        gpio_pull_up(pin);
    }
    busy_wait_ms(1);
    uint first = gpio_get_all();
    busy_wait_ms(1);
    auto code = yd::identify(first, gpio_get_all());
    auto role = yd::roles[code];
    snprintf(identity, sizeof identity, "YD role=%c id=%u uid=%s", role.name, code, uid);
    uart_init(uart0, 115200);
    gpio_pull_up(yd::uart_rx);
    for (auto pin : {yd::uart_tx, yd::uart_rx})
        gpio_set_function(pin, GPIO_FUNC_UART);
    console_dma = dma_claim_unused_channel(true);
    auto cfg = dma_channel_get_default_config(console_dma);
    channel_config_set_transfer_data_size(&cfg, DMA_SIZE_8);
    channel_config_set_dreq(&cfg, DREQ_UART0_TX);
    dma_channel_configure(console_dma, &cfg, &uart_get_hw(uart0)->dr, nullptr, 0, false);
    if (code != 3 && !strcmp(ids[role.tx_lane], uid)) {
        board = role.tx_lane;
        i2c_init(i2c1, 50000);
        for (auto pin : {yd::bus_sda, yd::bus_scl}) {
            gpio_set_function(pin, GPIO_FUNC_I2C);
            gpio_pull_up(pin);
        }
        if (board)
            i2c_slave_init(i2c1, role.address, slave);
        tdm::init();
    }
    char text[48];
    uint len = 0;
    for (;;) {
        tdm::service();
        usb::service();
        if (board == 1)
            panel::poll();
        if (!uart_is_readable(uart0))
            continue;
        char ch = uart_getc(uart0);
        if (ch == '?') {
            len = 0;
            reply("%s", identity);
        } else if (ch == '\n') {
            text[len] = 0;
            if (len)
                command(text);
            len = 0;
        } else if (ch >= ' ' && ch <= '~' && len + 1 < sizeof text)
            text[len++] = ch;
        else
            len = 0;
    }
}
