#pragma once
// Optional 128x64 SSD1306 status view for Alpha. C++17. Call from the foreground.
// No allocation, callbacks into music, IRQ, DMA, PIO or strip dependency.
#include <cstdint>
#include <cstring>
#include <initializer_list>
#if defined(PICO_ON_DEVICE) && PICO_ON_DEVICE
#include "hardware/clocks.h"
#include "hardware/gpio.h"
#include "hardware/resets.h"
#include "hardware/structs/i2c.h"
#endif

namespace r113 {
enum class Mode : uint8_t { Stop, Play, Show, Panic };
enum class Bank : uint8_t { Synth, Flash, SD, USB };
enum class Panel : uint8_t { Off, Sim, Live };
enum class Delta : uint8_t { Off, Idle, Wait, Link, Lost, Tempo };

struct View {
    Mode mode = Mode::Stop;
    Bank bank = Bank::Synth;
    Panel apc = Panel::Off;
    Delta delta = Delta::Off;
    unsigned scene = 0;                     // 1..5, 0 = no active track, 6 = mixed slots
    unsigned bpm = 0, master = 0, peak = 0; // BPM, K8 0..127, 0..15 segments
    // R135 adds a copied eight-line view. Each refresh owns an immutable
    // snapshot until all of its changed pages have reached the wire.
    bool library = false;
    uint8_t inverse = 0;
    char line[8][22]{};
};

namespace draw {
// R95 5x7 digits and capitals from src/panel.hpp. Each byte is one column.
constexpr uint8_t glyphs[][5] = {
    {62, 81, 73, 69, 62},   {0, 66, 127, 64, 0},   {98, 81, 73, 73, 70},  {34, 65, 73, 73, 54},
    {24, 20, 18, 127, 16},  {39, 69, 69, 69, 57},  {60, 74, 73, 73, 48},  {1, 113, 9, 5, 3},
    {54, 73, 73, 73, 54},   {6, 73, 73, 41, 30},   {126, 9, 9, 9, 126},   {127, 73, 73, 73, 54},
    {62, 65, 65, 65, 34},   {127, 65, 65, 34, 28}, {127, 73, 73, 73, 65}, {127, 9, 9, 9, 1},
    {62, 65, 73, 73, 122},  {127, 8, 8, 8, 127},   {0, 65, 127, 65, 0},   {32, 64, 65, 63, 1},
    {127, 8, 20, 34, 65},   {127, 64, 64, 64, 64}, {127, 2, 12, 2, 127},  {127, 4, 8, 16, 127},
    {62, 65, 65, 65, 62},   {127, 9, 9, 9, 6},     {62, 65, 81, 33, 94},  {127, 9, 25, 41, 70},
    {38, 73, 73, 73, 50},   {1, 1, 127, 1, 1},     {63, 64, 64, 64, 63},  {31, 32, 64, 32, 31},
    {127, 32, 24, 32, 127}, {99, 20, 8, 20, 99},   {3, 4, 120, 4, 3},     {97, 81, 73, 69, 67}};
static constexpr uint8_t plus[5] = {8, 8, 62, 8, 8}, dash[5] = {8, 8, 8, 8, 8}, space[5] = {};
inline const uint8_t *glyph(char c) {
    if (c >= '0' && c <= '9')
        return glyphs[c - '0'];
    if (c >= 'A' && c <= 'Z')
        return glyphs[c - 'A' + 10];
    static constexpr uint8_t dot[]={0,96,96,0,0}, slash[]={64,32,16,8,4},
      percent[]={35,19,8,100,98}, right[]={0,65,34,20,8}, lt[]={8,20,34,65,0},
      mark[]={0,0,95,0,0}, colon[]={0,0,36,0,0}, star[]={20,8,62,8,20};
    switch(c) {
      case '.':return dot; case '/':return slash; case '%':return percent;
      case '>':return right; case '<':return lt; case '!':return mark;
      case ':':return colon; case '*':return star;
    }
    return c == '+'  ? plus : c == '-' ? dash : space;
}
// Render one eight-pixel page, including a slice of a multi-page title.
struct Row {
    uint8_t *data;
    void text(unsigned x, const char *s, unsigned scale = 1, unsigned slice = 0) {
        for (; *s && x + 5 * scale <= 128; ++s, x += scale) {
            auto g = glyph(*s);
            for (unsigned i = 0; i < 5; ++i) {
                unsigned col = g[i];
                if (scale != 1) {
                    col = 0;
                    // Centre the seven glyph rows inside the eight-row cell.
                    for (unsigned y = 0; y < 8; ++y) {
                        unsigned line = slice * 8 + y;
                        if (line >= scale / 2 && (g[i] & (1u << ((line - scale / 2) / scale))))
                            col |= 1u << y;
                    }
                }
                for (unsigned j = 0; j < scale; ++j)
                    data[x++] = uint8_t(col);
            }
        }
    }
    void number(unsigned x, unsigned value, unsigned scale = 1, unsigned slice = 0) {
        char s[4] = {char('0' + value / 100 % 10), char('0' + value / 10 % 10), char('0' + value % 10), 0};
        if (value < 100)
            s[0] = ' ';
        if (value < 10)
            s[1] = ' ';
        text(x, s, scale, slice);
    }
    void invert() {
        for (unsigned i = 0; i < 128; ++i)
            data[i] ^= 255;
    }
    void paint(const View &v, unsigned page) {
        std::memset(data, 0, 128);
        if (v.library && v.mode != Mode::Panic) {
            text(1,v.line[page]);
            if (v.inverse & (1u << page)) invert();
            return;
        }
        if (v.mode == Mode::Panic) {
            if (page < 4) {
                text(6, "PANIC", 4, page);
                invert();
            }
            if (page == 5)
                text(4, "RELEASE SHIFT + STOP");
            if (page == 7)
                text(4, "PRESS PLAY TO RESUME");
        } else if (page < 2) {
            for (unsigned x = 0; x < 8; ++x) {
                unsigned mask = v.mode == Mode::Stop ? 0x0ff0u : (0x7ffeu << x) & (0x7ffeu >> x);
                data[x + 4] = uint8_t(mask >> (8 * page));
            }
            text(17, v.mode == Mode::Show ? "SHOW" : v.mode == Mode::Play ? "PLAY" : "STOP", 2, page);
            number(68, v.bpm, 2, page);
            if (page == 1)
                text(107, "BPM");
            invert();
        } else if (page == 2) {
            text(3, "SCENE");
            text(66, "BANK");
            for (unsigned x = 0; x < 128; ++x)
                data[x] <<= 1; // Leave a black line below the inverted title.
        } else if (page <= 4) {
            char scene[3] = {'0', char('0' + (v.scene % 10)), 0};
            text(3, v.scene > 5 ? "MIX" : v.scene ? scene : "--", 2, page - 3);
            text(66, v.bank == Bank::USB ? "USB" : v.bank == Bank::SD ? "SD" : v.bank == Bank::Flash ? "FLASH" : "SYNTH", 2, page - 3);
        } else if (page == 5) {
            text(3, "APC");
            text(27, v.apc == Panel::Live ? "ON" : v.apc == Panel::Sim ? "SIM" : "OFF");
            text(56, "DELTA");
            const char *d = "OFF";
            switch (v.delta) {
            case Delta::Idle:
                d = "IDLE";
                break;
            case Delta::Wait:
                d = "WAIT";
                break;
            case Delta::Link:
                d = "LINK";
                break;
            case Delta::Lost:
                d = "LOST";
                break;
            case Delta::Tempo:
                d = "TEMPO";
                break;
            default:
                break;
            }
            text(93, d);
        } else {
            if (page == 7)
                text(3, "K8");
            number(16, v.master, 2, page - 6);
            for (unsigned j = 0; j < 15; ++j) {
                uint8_t bits = j < v.peak ? (page == 6 ? 0xfc : 0x3f) : (page == 6 ? 0x04 : 0x20);
                for (unsigned x = 0; x < 4; ++x)
                    data[53 + j * 5 + x] = bits;
            }
        }
    }
};
inline uint8_t changed(const View &a, const View &b) {
    if (a.mode == Mode::Panic || b.mode == Mode::Panic)
        return a.mode == b.mode ? 0 : 255;
    if (a.library != b.library) return 255;
    if (a.library) {
        uint8_t mask = a.inverse ^ b.inverse;
        for (unsigned i=0;i<8;i++)
            if (std::strcmp(a.line[i],b.line[i])) mask |= 1u << i;
        return mask;
    }
    return (a.mode != b.mode || a.bpm != b.bpm ? 3 : 0) | (a.scene != b.scene || a.bank != b.bank ? 24 : 0) |
           (a.apc != b.apc || a.delta != b.delta ? 32 : 0) |
           (a.master != b.master || a.peak != b.peak ? 192 : 0);
}
} // namespace draw

enum class Result { Busy, Done, Failed };
struct Screen {
    static constexpr uint32_t gap_us = 2000, timeout_us = 4000, frame_us = 200000, retry_us = 2000000;
    uint32_t frames = 0, faults = 0, timeouts = 0, writes = 0;

    // One foreground owner. 'enabled=false' requests display-off and releases
    // the two pins. Continue polling until asleep. Nothing here clears Panic.
    template <class Wire> void poll(Wire &io, uint32_t now, const View &next, bool enabled = true) {
        auto fail = [&](bool timedOut) {
            io.release();
            ++faults;
            if (timedOut)
                ++timeouts;
            phase = Retry;
            stamp = now;
            pending = false;
            lit = false;
        };
        if (phase == Retry) {
            if (!enabled) {
                phase = Sleep;
                return;
            }
            if (now - stamp < retry_us)
                return;
            phase = Sleep;
        }
        if (phase == Sleep) {
            if (!enabled)
                return;
            io.reset();
            phase = Reset;
            stamp = now;
            return;
        }
        if (phase == Reset) {
            if (!io.ready()) {
                if (now - stamp >= timeout_us)
                    fail(true);
                return;
            }
            phase = Init;
            // A rapid disable/restart must still respect the wire budget.
            if (!writes)
                stamp = now - gap_us;
        }
        if (pending) {
            Result status = io.result();
            if (status == Result::Failed) {
                fail(false);
                return;
            }
            if (status == Result::Busy) {
                if (now - stamp >= timeout_us)
                    fail(true);
                return;
            }
            pending = false;
            if (phase == Closing) {
                io.release();
                phase = Sleep;
                lit = false;
                return;
            }
            if (phase == Showing) {
                lit = true;
                phase = Complete;
            }
            if (phase == Complete) {
                ++frames;
                phase = Idle;
            }
        }
        if (now - stamp < gap_us)
            return;
        auto tx = [&](uint8_t ctrl, const uint8_t *bytes, unsigned n) {
            if (!io.submit(ctrl, bytes, n)) {
                fail(false);
                return;
            }
            ++writes;
            pending = true;
            stamp = now;
        };
        static constexpr uint8_t off[] = {0xae}, on[] = {0xaf};
        if (!enabled) {
            phase = Closing;
            tx(0, off, 1);
            return;
        }
        // R95 controller setup. Horizontal addressing, A1/C8, dim contrast.
        if (phase == Init) {
            static constexpr uint8_t a[] = {0xae, 0xd5, 0x80, 0xa8, 63, 0xd3, 0, 0x40, 0x8d, 0x14, 0x20, 0};
            phase = Init2;
            tx(0, a, sizeof a);
            return;
        }
        if (phase == Init2) {
            static constexpr uint8_t b[] = {0xa1, 0xc8, 0xda, 0x12, 0x81, 0x3f,
                                            0xd9, 0xf1, 0xdb, 0x30, 0xa4, 0xa6};
            phase = Full;
            tx(0, b, sizeof b);
            return;
        }
        // Blank stale text at the next transaction boundary, then repaint
        // completely before unblanking. Never finish an obsolete partial row.
        bool emergency = (image.mode == Mode::Panic) != (next.mode == Mode::Panic);
        if (phase == Full || emergency) {
            start(next, 255, now);
            if (lit) {
                lit = false;
                tx(0, off, 1);
                return;
            }
        }
        if (phase == Idle) {
            if (now - refresh < frame_us)
                return;
            const auto mask = draw::changed(image, next);
            if (!mask)
                return;
            start(next, mask, now);
        }
        if (!dirty) {
            phase = Showing;
            tx(0, on, 1);
            return;
        }
        if (column == 128) {
            page = 0;
            while (!(dirty & (1u << page)))
                ++page;
            draw::Row{row}.paint(image, page);
            const uint8_t address[] = {0x21, 0, 127, 0x22, page, page};
            column = 0;
            tx(0, address, sizeof address);
            return;
        }
        const unsigned n = column <= 113 ? 15 : 128 - column;
        const uint8_t *p = row + column;
        column += n;
        if (column == 128) {
            dirty &= ~(1u << page);
            if (!dirty && lit)
                phase = Complete;
        }
        tx(0x40, p, n);
    }
    bool asleep() const { return phase == Sleep; }
    bool retrying() const { return phase == Retry; }
    bool settled() const { return phase == Idle && !pending && lit; }

  private:
    enum Phase : uint8_t { Sleep, Reset, Init, Init2, Full, Paint, Showing, Complete, Idle, Closing, Retry };
    Phase phase = Sleep;
    uint32_t stamp = 0, refresh = 0;
    View image{};
    uint8_t row[128]{}, dirty = 0, page = 0, column = 128;
    bool pending = false, lit = false;
    void start(const View &v, uint8_t mask, uint32_t now) {
        image = v;
        dirty = mask;
        column = 128;
        phase = Paint;
        refresh = now;
    }
};

#if defined(PICO_ON_DEVICE) && PICO_ON_DEVICE
// Dedicated I2C0. Follow Pico SDK 2.1.1 timing at 100 kHz, but split reset,
// FIFO submission and STOP observation across polls. Never wait for a pin.
struct PicoBus {
    static_assert(PICO_RP2350 && !PICO_RP2350A, "Alpha requires the RP2350B");
    static constexpr unsigned sda = 36, scl = 37, address = 0x3c;
    bool configured = false;
    void reset() {
        configured = false;
        reset_block_num(RESET_I2C0);
        unreset_block_num(RESET_I2C0);
    }
    void release() {
        reset_block_num(RESET_I2C0);
        for (unsigned pin : {sda, scl}) {
            gpio_set_function(pin, GPIO_FUNC_NULL);
            gpio_disable_pulls(pin);
        }
        configured = false;
    }
    bool ready() {
        if (!(resets_hw->reset_done & RESETS_RESET_I2C0_BITS))
            return false;
        auto h = i2c0_hw;
        if (!configured) {
            const auto hz = clock_get_hz(clk_sys);
            const auto period = (hz + 50000u) / 100000u, low = period * 3 / 5;
            h->enable = 0;
            h->intr_mask = 0;
            h->dma_cr = 0;
            h->con = (I2C_IC_CON_SPEED_VALUE_FAST << I2C_IC_CON_SPEED_LSB) | I2C_IC_CON_MASTER_MODE_BITS |
                     I2C_IC_CON_IC_SLAVE_DISABLE_BITS | I2C_IC_CON_IC_RESTART_EN_BITS |
                     I2C_IC_CON_TX_EMPTY_CTRL_BITS;
            h->fs_scl_hcnt = period - low;
            h->fs_scl_lcnt = low;
            h->fs_spklen = low / 16;
            h->sda_hold = hz * 3 / 10000000 + 1;
            h->tar = address;
            for (unsigned pin : {sda, scl}) {
                gpio_pull_up(pin);
                gpio_set_function(pin, GPIO_FUNC_I2C);
            }
            h->enable = 1;
            configured = true;
            return false;
        }
        return (h->enable_status & I2C_IC_ENABLE_STATUS_IC_EN_BITS) && gpio_get(sda) && gpio_get(scl);
    }
    bool submit(uint8_t ctrl, const uint8_t *p, unsigned n) {
        auto h = i2c0_hw;
        if (!n || n > 15 || h->txflr || (h->status & I2C_IC_STATUS_ACTIVITY_BITS))
            return false;
        (void)h->clr_intr;
        h->data_cmd = ctrl;
        for (unsigned i = 0; i < n; ++i)
            h->data_cmd = p[i] | (i + 1 == n ? I2C_IC_DATA_CMD_STOP_BITS : 0);
        return true;
    }
    Result result() {
        auto h = i2c0_hw;
        auto flags = h->raw_intr_stat;
        constexpr unsigned fault = I2C_IC_RAW_INTR_STAT_TX_ABRT_BITS | I2C_IC_RAW_INTR_STAT_TX_OVER_BITS;
        if (flags & fault)
            return Result::Failed;
        if (!(flags & I2C_IC_RAW_INTR_STAT_STOP_DET_BITS) || h->txflr ||
            (h->status & I2C_IC_STATUS_ACTIVITY_BITS))
            return Result::Busy;
        (void)h->clr_stop_det;
        return h->raw_intr_stat & fault ? Result::Failed : Result::Done;
    }
};
#endif
} // namespace r113
