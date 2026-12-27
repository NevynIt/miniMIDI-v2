#include "tusb.h"
#include "device/dcd.h"
#include "hardware/irq.h"
#include "hardware/structs/usb.h"
#include "mm_comm.h"
#define W(x) (*(volatile uint32_t*)(x))
#define T W(0xe000e018)
static uint32_t elapsed;
#define FEED W(0x400d8004) = 2500000
#define B 0x2007f000
#define D(a, b) (((a) - (b)) & 0xffffff)
static const tusb_desc_device_t desc = {18, 1, 0x200, 0xef, 2, 1, 64, 0xcafe, 0x4276, 0x0100, 1, 2, 3, 1};
static const uint8_t config[] = {
    TUD_CONFIG_DESCRIPTOR(1, 5, 0,
                          9 + TUD_CDC_DESC_LEN + TUD_MSC_DESC_LEN + TUD_MIDI_DESC_HEAD_LEN +
                              4 * TUD_MIDI_DESC_JACK_LEN + 2 * TUD_MIDI_DESC_EP_LEN(4),
                          0, 100),
    TUD_CDC_DESCRIPTOR(0, 0, 0x81, 8, 2, 0x82, 64),
    TUD_MSC_DESCRIPTOR(2, 0, 3, 0x83, 64),
    TUD_MIDI_DESC_HEAD(3, 0, 4),
    TUD_MIDI_DESC_JACK(1),
    TUD_MIDI_DESC_JACK(2),
    TUD_MIDI_DESC_JACK(3),
    TUD_MIDI_DESC_JACK(4),
    TUD_MIDI_DESC_EP(4, 64, 4),
    1,
    5,
    9,
    13,
    TUD_MIDI_DESC_EP(0x84, 64, 4),
    3,
    7,
    11,
    15};
uint8_t const* tud_descriptor_device_cb(void) {
    return (const uint8_t*)&desc;
}
uint8_t const* tud_descriptor_configuration_cb(uint8_t n) {
    return n ? NULL : config;
}
uint16_t const* tud_descriptor_string_cb(uint8_t i, uint16_t lang) {
    static uint16_t s[32];
    static const char* const text[] = {"", "miniMIDI", "R276 SRAM", "A1257247063E2178"};
    if (i > 3)
        return NULL;
    unsigned n = 0;
    if (!i)
        s[++n] = 0x409;
    else
        while (text[i][n]) {
            s[n + 1] = text[i][n];
            n++;
        }
    s[0] = 0x302 + n * 2;
    return s;
}
typedef struct {
    uint32_t irq, icy, imax, task, tcy, tmax, gap, pb, pmax, late, miss, bad, midi, cdc, msc, mount, us, err,
        bmax;
} Row;
volatile Row rows[128];
static volatile Row* volatile row;
void tud_mount_cb(void) {
    row->mount++;
}
void tud_msc_inquiry_cb(uint8_t lun, uint8_t v[8], uint8_t p[16], uint8_t r[4]) {
    memcpy(v, "miniMIDI", 8);
    memcpy(p, "R276 RAM ONLY   ", 16);
    memcpy(r, "0001", 4);
}
bool tud_msc_test_unit_ready_cb(uint8_t l) {
    return true;
}
bool tud_msc_is_writable_cb(uint8_t l) {
    return false;
}
void tud_msc_capacity_cb(uint8_t l, uint32_t* c, uint16_t* s) {
    *c = 128;
    *s = 512;
}
int32_t tud_msc_read10_cb(uint8_t l, uint32_t block, uint32_t off, void* buf, uint32_t n) {
    if (block >= 128 || n > 512 || off > 512 - n)
        return -1;
    memset(buf, block ^ 0x5a, n);
    row->msc += n;
    return n;
}
int32_t tud_msc_write10_cb(uint8_t l, uint32_t b, uint32_t o, uint8_t* p, uint32_t n) {
    return -1;
}
int32_t tud_msc_scsi_cb(uint8_t l, const uint8_t cmd[16], void* p, uint16_t n) {
    return -1;
}
void irq_set_enabled(uint num, bool en) {
    W(en ? 0xe000e100 : 0xe000e180) = 1u << 14;
}
void irq_add_shared_handler(uint n, irq_handler_t h, uint8_t prio) {}
void irq_remove_handler(uint n, irq_handler_t h) {}
uint32_t tusb_time_millis_api(void) {
    return elapsed / 144000;
}
void irq(void) {
    uint32_t t = T;
    dcd_int_handler(0);
    uint32_t x = D(t, T);
    row->irq++;
    row->icy += x;
    if (x > row->imax)
        row->imax = x;
}
__attribute__((naked, used)) void finish(void) {
    __asm("bkpt #0");
}
void __attribute__((noreturn)) panic(const char* fmt, ...) {
    for (;;)
        finish();
}
void hard_assertion_failure(void) {
    panic("assert");
}
static mc_link link;
static mc_session session = {7, 1};
static uint32_t seq;
static void service(void) {
    tud_task_ext(0, false);
    if (!tud_mounted())
        return;
    if (tud_cdc_available() && tud_cdc_write_available() >= 64) {
        mc_frame b;
        b.size = tud_cdc_read(b.data, 64);
        if (mc_put_bytes(&link, session, MC_RX, &b) || mc_get_bytes(&link, session, MC_RX, &b) ||
            mc_put_bytes(&link, session, MC_TX, &b) || mc_get_bytes(&link, session, MC_TX, &b) ||
            tud_cdc_write(b.data, b.size) != b.size)
            row->err++;
        else
            row->cdc += b.size;
        tud_cdc_write_flush();
    }
    if (tud_midi_available()) {
        mc_packet p[16];
        uint32_t n = 0;
        while (n < 16 && tud_midi_packet_read((uint8_t*)&p[n]))
            n++;
        mc_window w;
        fw_clock clock = {seq, 48000, 32};
        seq += 32;
        if (mc_usb_rx(&link, session, clock, p, n) || mc_get_midi(&link, session, MC_RX, &w) ||
            mc_put_midi(&link, session, MC_TX, &w) || mc_usb_tx(&link, session, p, 16, &clock, &n))
            row->err++;
        else
            for (uint32_t i = 0; i < n; i++)
                if (tud_midi_packet_write((uint8_t*)&p[i]))
                    row->midi++;
                else
                    row->err++;
    }
}
static void pulse(void) {
    W(B + 348) = 0;
    W(B + 380) = 0;
    W(B + 384) = 2048;
    W(B + 388) = 1;
    uint32_t t = T;
    uint32_t result = ((uint32_t(*)(uint32_t, uint32_t, uint32_t))(B + 353))(B + 380, B + 1856, B + 776);
    uint32_t x = D(t, T);
    if (result != 32)
        row->bad++;
    for (unsigned i = 0; i < 32; i++)
        if (W(B + 520 + 4 * i) != (i < 16 ? 0 : 3000))
            row->bad++;
    if (x > row->pmax)
        row->pmax = x;
    row->pb++;
}
static inline void wait_us(uint32_t n) {
    uint32_t t = T, x = 0;
    while (x < n * 144) {
        uint32_t y = T;
        x += D(t, y);
        t = y;
        FEED;
    }
}
extern void rp2040_usb_init(void);
__attribute__((noreturn)) void park(void) {
    __asm volatile("cpsid i" ::: "memory");
    irq_set_enabled(14, false);
    dcd_disconnect(0);
    rp2040_usb_init();
    usb_hw->pwr = 12;
    usb_hw->main_ctrl = 1;
    usb_hw->sie_ctrl = 0x20000000;
    usb_hw->inte = 0x1d010;
    W(0xe000e280) = 1u << 14;
    FEED;
    for (;;)
        finish();
}
void start(void) {
    row = rows;
    FEED;
    W(0xe000e180) = 0x400c;
    W(0xe000ed08) = 0x20020000;
    __asm volatile("dsb\nisb" ::: "memory");
    dcd_disconnect(0);
    wait_us(300000);
    mc_reset(&link, session);
    tusb_rhport_init_t dev = {TUSB_ROLE_DEVICE, TUSB_SPEED_FULL};
    if (!tusb_init(0, &dev))
        panic("init");
    uint32_t last = T, task = last, release = last, prevTime = last;
    __asm volatile("cpsie i" ::: "memory");
    for (unsigned i = 0; i < 100; i++) {
        row = &rows[i];
        if (i == 47)
            dcd_disconnect(0);
        if (i == 50) {
            session.generation++;
            mc_reset(&link, session);
            dcd_connect(0);
        }
        while (elapsed < (i + 1) * 28800000u) {
            uint32_t tick = T;
            elapsed += D(prevTime, tick);
            prevTime = tick;
            FEED;
            uint32_t t = T;
            if (D(release, t) >= 96000) {
                release = (release - 96000) & 0xffffff;
                uint32_t late = D(release, t);
                if (late > row->late)
                    row->late = late;
                pulse();
                uint32_t span = D(release, T);
                if (span > row->bmax)
                    row->bmax = span;
                if (span >= 96000)
                    row->miss++;
            }
            t = T;
            if (D(task, t) >= 14400 || tud_task_event_ready()) {
                uint32_t gap = D(task, t);
                task = t;
                if (gap > row->gap)
                    row->gap = gap;
                __asm volatile("cpsid i" ::: "memory");
                uint32_t prev = row->icy;
                last = T;
                __asm volatile("cpsie i" ::: "memory");
                service();
                __asm volatile("cpsid i" ::: "memory");
                uint32_t x = D(last, T);
                row->task++;
                // Only subtract completed IRQ intervals fully inside a stable bracket.
                uint32_t irq = row->icy - prev;
                __asm volatile("cpsie i" ::: "memory");
                row->tcy += x >= irq ? x - irq : 0;
                if (x > row->tmax)
                    row->tmax = x;
            }
        }
        row->us = elapsed / 144;
    }
    park();
}
