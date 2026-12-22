#pragma once
#include <algorithm>
#include "iso.h"
#include "score.h"
#include "storage.hpp"
namespace rack {
static unsigned hub, card, profile, opened, rateControl, crc, reason, closeFail;
static bool mask;
static void discover(const Device& d, const uint8_t* p) {
    if (d.vid == 0x2109 && d.pid == 0x2822 && !d.hub && !d.speed)
        hub = d.dev;
    if (!hub || d.hub != hub || d.speed)
        return;
    if (d.port == 1 && d.vid == 0x8644 && d.pid == 0x800b && d.len == 32 &&
        mmb1::crc32(p, d.len) == 0xe6f42f3a && !store::drive)
        store::drive = d.dev;
    if (d.port != 2 || d.vid != 0x001f || d.pid != 0x0b21 || d.len != 218)
        return;
    crc = mmb1::crc32(p, d.len);
    card = d.dev;
    profile = rateControl = 0;
    unsigned ch = 0;
    for (unsigned n = d.len; n >= 2 && p[0] >= 2 && p[0] <= n; n -= *p, p += *p) {
        if (p[1] == 4 && *p >= 9) {
            ch = p[3] == 1 && p[5] == 1 && p[6] == 2 && p[7] == 0 && (p[2] == 1 || p[2] == 2) ? p[2] : 0;
        } else if (ch && p[1] == 0x24 && *p >= 11 && p[2] == 2 && p[3] == 1 && p[4] == 3 - ch && p[5] == 2 &&
                   p[6] == 16 && p[7] == 1 && p[8] == 0x80 && p[9] == 0xbb && !p[10])
            profile |= ch;
        else if (ch && p[1] == 5 && *p >= 7 && p[2] == (ch == 1 ? 3 : 0x83) && p[3] == (ch == 1 ? 9 : 5) &&
                 (p[4] + 256 * p[5]) == (ch == 1 ? 384 : 208) && p[6] == 1)
            profile |= ch << 2;
        else if (ch && p[1] == 0x25 && *p >= 4 && p[2] == 1 && (p[3] & 1))
            rateControl |= ch;
    }
}
static void gone(unsigned a) {
    if (a == card || a == hub) {
        iso.mode = 0;
        iso.expired = 1;
        card = 0;
        opened = 0;
    }
    if (a == hub) {
        hub = 0;
        store::lost = true;
    }
    lost_drive(a);
}
static bool alt(unsigned itf, unsigned setting) {
    if (!card || !tuh_mounted(card))
        return false;
    xfer_result_t status = XFER_RESULT_FAILED;
    if (!tuh_interface_set(card, itf, setting, nullptr, uintptr_t(&status)) || status != XFER_RESULT_SUCCESS)
        return false;
    tusb_control_request_t req{};
    req.bmRequestType = 0x81;
    req.bRequest = TUSB_REQ_GET_INTERFACE;
    req.wIndex = itf;
    req.wLength = 1;
    uint8_t value = 255;
    tuh_xfer_t t{};
    t.daddr = card;
    t.setup = &req;
    t.buffer = &value;
    return tuh_control_xfer(&t) && t.result == XFER_RESULT_SUCCESS && value == setting;
}
static void panic() {
    iso.muted = 1;
    store::r.active = 0;
    score::panic();
}
static void close() {
    iso.mode = 0;
    panic();
    for (unsigned i : {2u, 1u})
        if (opened & i) {
            if (alt(i, 0))
                opened &= ~i;
            else
                ++closeFail;
        }
}
static bool begin(unsigned n, unsigned ms) {
    reason = 0;
    if (!n || n > 3 || ms > 21000 || ms < 100 || opened || !score::idle()) {
        reason = 1;
        return false;
    }
    if (mask || !card || !tuh_mounted(card)) {
        reason = 2;
        return false;
    }
    if ((profile & (n * 5)) != n * 5) {
        reason = 3;
        return false;
    }
    for (unsigned i : {1u, 2u})
        if (n & i) {
            opened |= i;
            if (!alt(i, 1)) {
                reason = 3 + i;
                close();
                return false;
            }
        }
    // ISO frame is completely inactive until the last store below.
    memset((void*)&iso, 0, sizeof iso);
    iso.addr = card;
    iso.limit = ms;
    iso.lease = time_us_32() + 400000;
    iso.minGap = 1000000;
    iso.minDepth = ringSize;
    iso.minRx = iso.payloadMin = 1000;
    iso.hash = 2166136261u;
    iso.mode = n;
    return true;
}
static void info() {
    Iso x;
    auto f = save_and_disable_interrupts();
    memcpy(&x, (const void*)&iso, sizeof x);
    restore_interrupts(f);
    say("ISO mode=%u alt=%u expired=%u closefail=%u mute=%u frames=%u sof=%u elapsed=%u gap=%u/%u misses=%u "
        "cost=%u tx=%u z=%u l=%u r=%u music=%u hash=%08x under=%u dma=%u depth=%u low=%u rx=%u bytes=%u "
        "sizes=%u/%u bad=%u firstbad=%u empty=%u last=%u small=%u big=%u minPayload=%u",
        x.mode, opened, x.expired, closeFail, x.muted, x.frames, x.frames ? x.lastSof - x.firstSof + 1 : 0,
        x.last - x.t0, x.minGap, x.maxGap, x.misses, x.maxCost, x.tx, x.z, x.left, x.right, x.music, x.hash,
        x.underruns, x.dmaError, x.depth, x.minDepth, x.rx, x.bytes, x.minRx, x.maxRx, x.bad, x.firstBad,
        x.blank, x.lastBlank, x.shortRx, x.longRx, x.payloadMin);
}
static void song() {
    if (!score::idle())
        return say("SCORE busy=1");
    auto& s = score::result;
    auto b = s.bar;
    say("SCORE busy=0 n=%u crc=%08x bars=%08x/%08x/%08x/%08x/%08x/%08x/%08x/%08x peak=%u energy=%u "
        "compute=%u max=%u over=%u asked=%u got=%u faults=%u keys=%08x on=%u off=%u turn=%u drops=%u "
        "gates=%u voices=%u",
        s.n, s.crc, b[0], b[1], b[2], b[3], b[4], b[5], b[6], b[7], s.peak, s.energy, s.compute, s.worst,
        s.over, s.asked, s.got, s.fault, s.keys, s.ons, s.offs, s.turn, s.drops, s.gates, s.voices);
}
static void init() {
    init_packets();
    score::init();
}
static void service() {
    score::service();
    if (opened && (iso.expired || !tud_cdc_connected() || int32_t(time_us_32() - iso.lease) >= 0))
        close();
    if (iso.muted && !score::idle())
        score::panic();
    store::pumpRead();
}
static bool handle(const char* s) {
    unsigned n, m;
    if (!strcmp(s, "rack"))
        say("RACK hub=%u drive=%u card=%u profile=%u rate=%u crc=%08x masked=%u ready=%u addr=%u", hub,
            store::drive, card, profile, rateControl, crc, mask, store::approved, iso.addr);
    else if (!strcmp(s, "preload") && !opened && !store::busy()) {
        bool ok = store::preload();
        auto& q = usb_bank::boot;
        say("BANK ok=%u result=%u crc=%08x sectors=%u mapped=%u reads=%u us=%u max=%u page=%u", ok,
            unsigned(q.result), q.verifiedCRC(), unsigned(q.sectors), store::mapped, unsigned(q.reads),
            store::loadingUs, unsigned(q.maxReadUs), unsigned(q.maxPageUs));
    } else if (numbers(s, "mask", n) && !opened && n <= 1) {
        mask = n;
        say("OK mask=%u", mask);
    } else if (numbers(s, "open", n, &m)) {
        bool ok = begin(n, m);
        say("OPEN ok=%u reason=%u alt=%u", ok, reason, opened);
    } else if (!strcmp(s, "keep") && opened) {
        iso.lease = time_us_32() + 400000;
        say("OK mode=%u", iso.mode);
    } else if (!strcmp(s, "iso"))
        info();
    else if (!strcmp(s, "score"))
        song();
    else if (!strcmp(s, "close")) {
        close();
        info();
    } else if (!strcmp(s, "panic")) {
        panic();
        info();
    } else if (!strcmp(s, "kill")) {
        close();
        say("OK alt=%u", opened);
    } else if (numbers(s, "play", n) && n >= 1 && n <= 2 && (iso.mode & 1) && !iso.start && !iso.muted &&
               iso.frames >= 40) {
        iso.wait = iso.frames + 40;
        if (n == 1 || score::play()) {
            iso.start = n;
            say("OK play=%u start=%u", n, iso.wait);
        } else
            say("ERR player");
    } else if (numbers(s, "read", n, &m) && store::begin(n, m))
        say("OK read");
    else if (!strcmp(s, "suspend")) {
        store::r.active = 0;
        store::status();
    } else if (!strcmp(s, "reads"))
        store::status();
    else
        return false;
    return true;
}
} // namespace rack
