#pragma once
#include <initializer_list>
#include "hardware/clocks.h"
#include "hardware/i2c.h"
#include "hardware/pio.h"
#include "panel_pixel.pio.h"

namespace panel {
// A local 5 by 7 alphabet keeps tag rendering independent of any font library.
constexpr uint8_t glyphs[][5] = {
    {62,81,73,69,62},{0,66,127,64,0},{98,81,73,73,70},{34,65,73,73,54},
    {24,20,18,127,16},{39,69,69,69,57},{60,74,73,73,48},{1,113,9,5,3},
    {54,73,73,73,54},{6,73,73,41,30},
    {126,9,9,9,126},{127,73,73,73,54},{62,65,65,65,34},{127,65,65,34,28},
    {127,73,73,73,65},{127,9,9,9,1},{62,65,73,73,122},{127,8,8,8,127},
    {0,65,127,65,0},{32,64,65,63,1},{127,8,20,34,65},{127,64,64,64,64},
    {127,2,12,2,127},{127,4,8,16,127},{62,65,65,65,62},{127,9,9,9,6},
    {62,65,81,33,94},{127,9,25,41,70},{38,73,73,73,50},{1,1,127,1,1},
    {63,64,64,64,63},{31,32,64,32,31},{127,32,24,32,127},{99,20,8,20,99},
    {3,4,120,4,3},{97,81,73,69,67}
};
static uint64_t led_end, oled_end;
static uint8_t address;
constexpr uint64_t duration = 20000000;

static void light(int position, char color, uint8_t level = 10) {
    static bool ready;
    if (!ready) {
        const unsigned offset = pio_add_program(pio0, &panel_pixel_program);
        auto cfg = panel_pixel_program_get_default_config(offset);
        sm_config_set_sideset_pins(&cfg, yd::pixel);
        sm_config_set_out_shift(&cfg, false, true, 24);
        sm_config_set_clkdiv(&cfg, clock_get_hz(clk_sys) / 8000000.f);
        pio_gpio_init(pio0, yd::pixel);
        pio_sm_set_consecutive_pindirs(pio0, 0, yd::pixel, 1, true);
        pio_sm_init(pio0, 0, offset, &cfg);
        pio_sm_set_enabled(pio0, 0, true);
        ready = true;
    }
    // One dim pixel at most. Extra black words clear the tail of longer strips.
    const uint32_t grb = uint32_t(level) << (color == 'G' ? 24 : color == 'R' ? 16 : 8);
    for (int i = 0; i < 32; ++i)
        pio_sm_put_blocking(pio0, 0, position == i ? grb : 0u);
    busy_wait_us_32(500);
    led_end = position < 0 ? 0 : time_us_64() + duration;
}

static bool write(const uint8_t *p, size_t n) {
    return i2c_write_timeout_us(i2c0, address, p, n, false, 3000 + 130 * n) == int(n);
}

static bool blank() {
    oled_end = 0;
    const uint8_t off[] = {0, 0xae};
    return !address || write(off, sizeof off);
}

static bool display(const char *s, void (*service)() = nullptr) {
    if (!address) {
        i2c_init(i2c0, 100000);
        for (auto pin : {yd::display_sda, yd::display_scl}) {
            gpio_set_function(pin, GPIO_FUNC_I2C);
            gpio_pull_up(pin);
        }
        address = 0x3c;
        if (!blank()) {
            address = 0x3d;
            if (!blank()) {
                address = 0;
                return false;
            }
        }
    }
    const uint8_t init[] = {0, 0xae, 0xd5, 0x80, 0xa8, 63, 0xd3, 0, 0x40, 0x8d, 0x14,
        0x20, 0, 0xa1, 0xc8, 0xda, 0x12, 0x81, 0x3f, 0xd9, 0xf1, 0xdb, 0x30, 0xa4,
        0xa6, 0x21, 0, 127, 0x22, 0, 7};
    static uint8_t data[1025];
    memset(data, 0, sizeof data);
    data[0] = 0x40;
    const int count = strlen(s) - 3;
    const int scale = count < 3 ? 8 : count == 3 ? 7 : 5;
    for (int y = 0; y < 64; ++y) {
        if (service && !(y % 4))
            service();
        for (int x = 0; x < 128; ++x) {
            bool dot = false;
            if (*s == 'g')
                dot = ((x / 16) ^ (y / 16)) & 1;
            else if (*s == 'f')
                dot = x < 4 || x >= 124 || y < 4 || y >= 60 || (x < 24 && y < 20);
            else {
                const int dx = x - (128 - (6 * count - 1) * scale) / 2;
                const int dy = y - (64 - 7 * scale) / 2;
                if (dx >= 0 && dx < (6 * count - 1) * scale && dy >= 0 && dy < 7 * scale) {
                    const char c = s[3 + dx / (6 * scale)];
                    int column = dx / scale % 6;
                    dot = column < 5 && (glyphs[c <= '9' ? c-'0' : c-'A'+10][column] & (1 << (dy / scale)));
                }
            }
            if (dot)
                data[1 + x + 128 * (y / 8)] |= 1 << (y % 8);
        }
    }
    const uint8_t on[] = {0, 0xaf};
    oled_end = time_us_64() + duration;
    if (!service)
        return write(init, sizeof init) && write(data, sizeof data) && write(on, sizeof on);

    // Keep multi-byte commands together. The SSD1306 address cursor persists
    // across data writes, so a busy application can service DMA between chunks.
    auto chunk = [&](uint8_t control, const uint8_t *bytes, unsigned size) {
        uint8_t buf[13] = {control};
        memcpy(buf + 1, bytes, size);
        service();
        return write(buf, size + 1);
    };
    static_assert(sizeof init == 31);
    if (!chunk(0, init + 1, 10) || !chunk(0, init + 11, 8) || !chunk(0, init + 19, 12))
        return false;
    for (unsigned i = 1; i < sizeof data; i += 8)
        if (!chunk(0x40, data + i, 8))
            return false;
    service();
    return write(on, sizeof on);
}

static bool clear() {
    light(-1, 'R');
    return blank();
}

static void poll() {
    if (!(led_end || oled_end))
        return;
    auto now = time_us_64();
    if (led_end && now >= led_end)
        light(-1, 'R');
    if (oled_end && now >= oled_end)
        blank();
}

static const char *run(const char *s) {
    static char reply[64];
    if (!strcmp(s, "panel"))
        return "PANEL " HUB_REV "\n";
    if (!strcmp(s, "clear")) {
        if (!clear())
            return "ERR OLED\n";
    } else if (*s == 'l') {
        light(10 * (s[4] - '0') + s[5] - '0', s[3]);
    } else if (!display(s)) {
        return "ERR OLED\n";
    }
    snprintf(reply, sizeof reply, "OK %s %02X\n", s, unsigned(address));
    return reply;
}
} // namespace panel
