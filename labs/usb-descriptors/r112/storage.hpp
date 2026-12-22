#pragma once
// No writable FatFs, SCSI write entry point, SD, or address supplied by the PC.
// Record only complete sectors which FatFs put directly into the verified bank.
static unsigned bankMap[126];
static void map_bank(const uint8_t* base, const uint8_t* dst, unsigned lba, unsigned count) {
    uintptr_t offset = uintptr_t(dst) - uintptr_t(base);
    if (offset >= sizeof(bankMap) / 4 * 512 || offset % 512)
        return;
    for (unsigned j = 0; j < count && offset / 512 + j < std::size(bankMap); ++j)
        bankMap[offset / 512 + j] = lba + j;
}
static void lost_drive(unsigned);
#define R103_READ_TIMING 1
#include "preload.hpp"
namespace store {
static uint8_t drive;
static bool lost, approved;
alignas(4) static uint8_t scratch[32768];
static unsigned startUs, loadingUs, mapped;
static void pump() {
    host.poll();
    watchdog_update();
}
static uint32_t ms() {
    return time_us_32() / 1000;
}
static bool preload() {
    auto& b = usb_bank::boot;
    if (lost || !drive || !tuh_msc_mounted(drive) || b.attempted ||
        tuh_msc_get_block_count(drive, 0) != 3915776)
        return false;
    static uint8_t serial[128]{};
    unsigned id = 2166136261u;
    if (tuh_descriptor_get_serial_string_sync(drive, 0x409, serial, sizeof serial) != XFER_RESULT_SUCCESS ||
        serial[0] < 4 || serial[0] > sizeof serial || serial[1] != 3)
        return false;
    for (unsigned i = 2; i < serial[0]; i += 2)
        id = (id ^ serial[i]) * 16777619u;
    if (id != 0x0f5357ea)
        return false;
    startUs = time_us_32();
    auto bank = b.load(drive, pump, ms);
    loadingUs = time_us_32() - startUs;
    if (!bank || lost || b.open || b.verifiedCRC() != 0xbf5ab681u)
        return false;
    for (unsigned l : bankMap)
        mapped += l >= 544 && l < b.capacity;
    return approved = mapped == std::size(bankMap);
}
struct Run {
    unsigned sectors, scatter, active, deadline, started, issued, pending, stop;
    unsigned cursor, pos, checked, compared, validating, bytes, reads, bad, errors, ranges;
    unsigned total, min, max, last, first, end, verifyMax, hist[550];
};
static Run r;
static bool complete(uint8_t a, const tuh_msc_complete_data_t* x) {
    auto now = time_us_32();
    if (!r.pending || a != drive || lost || x->scsi_data != scratch ||
        x->csw->signature != MSC_CSW_SIGNATURE || x->cbw->tag != x->csw->tag || x->csw->data_residue ||
        x->csw->status || x->cbw->total_bytes != 512 * r.sectors) {
        ++r.errors;
        r.active = 0;
    } else {
        unsigned us = now - r.issued;
        if (!r.reads || us < r.min)
            r.min = us;
        if (us > r.max)
            r.max = us;
        if (!r.reads)
            r.first = us;
        r.last = us;
        r.total += us;
        r.hist[us / 1000 < 549 ? us / 1000 : 549]++;
        r.bytes += 512 * r.sectors;
        ++r.reads;
        r.validating = 1;
        r.compared = 0;
    }
    r.pending = 0;
    r.end = now;
    return true;
}
static bool contiguous(unsigned offset) {
    if (offset + r.sectors > std::size(bankMap))
        return false;
    for (unsigned i = 1; i < r.sectors; ++i)
        if (bankMap[offset + i] != bankMap[offset] + i)
            return false;
    return true;
}
static bool busy() {
    return r.active || r.pending || r.validating;
}
static bool begin(unsigned n, unsigned scatter) {
    if (!approved || lost || busy() || r.errors || r.bad ||
        !(n == 1 || n == 4 || n == 8 || n == 32 || n == 64) || scatter > 1)
        return false;
    r = {};
    r.sectors = n;
    r.scatter = scatter;
    for (unsigned i = 0; i < std::size(bankMap); i++)
        r.ranges += contiguous(i);
    if (!r.ranges)
        return false;
    r.active = 1;
    r.started = time_us_32();
    r.deadline = r.started + 24000000;
    return true;
}
static void pumpRead() {
    if (lost) {
        r.active = 0;
        return;
    }
    if (r.pending) {
        if (time_us_32() - r.issued > 1500000 && r.active) {
            r.errors++;
            r.active = 0;
        }
        return;
    }
    if (r.validating) {
        const unsigned n = 512 * r.sectors;
        unsigned length = std::min(n - r.compared, 2048u);
        auto now = time_us_32();
        if (memcmp(scratch + r.compared, usb_bank::boot.arena + 512 * r.pos + r.compared, length)) {
            ++r.bad;
            r.active = r.validating = 0;
            return;
        }
        r.checked += length;
        r.compared += length;
        auto cost = time_us_32() - now;
        if (cost > r.verifyMax)
            r.verifyMax = cost;
        if (r.compared != n)
            return;
        r.validating = 0;
    }
    if (!r.active)
        return;
    if (int32_t(time_us_32() - r.deadline) >= 0) {
        r.active = 0;
        return;
    }
    // Sweep verified LBA runs only. 53 is coprime to 126.
    if (r.scatter)
        r.cursor = (53 * r.reads + 17) % std::size(bankMap);
    if (r.cursor + r.sectors > std::size(bankMap))
        r.cursor = r.scatter ? r.cursor % (127 - r.sectors) : 0;
    for (unsigned i = 0; i < std::size(bankMap) && !contiguous(r.cursor); ++i)
        r.cursor = (r.cursor + 1) % std::size(bankMap);
    if (!contiguous(r.cursor)) {
        ++r.errors;
        r.active = 0;
        return;
    }
    r.pos = r.cursor;
    r.cursor += r.sectors;
    r.issued = time_us_32();
    r.pending = 1;
    if (!tuh_msc_read10(drive, 0, scratch, bankMap[r.pos], r.sectors, complete, 0)) {
        ++r.errors;
        r.pending = r.active = 0;
    }
}
static void status() {
    unsigned count = 0, p95 = 0;
    for (unsigned i = 0; i < std::size(r.hist); i++) {
        count += r.hist[i];
        if (count * 100 >= 95 * r.reads) {
            p95 = i + 1;
            break;
        }
    }
    say("READ size=%u scattered=%u ranges=%u busy=%u reads=%u bytes=%u matched=%u bad=%u errors=%u lost=%u "
        "span=%u total=%u min=%u p95lt_ms=%u max=%u first=%u last=%u compare=%u",
        512 * r.sectors, r.scatter, r.ranges, busy(), r.reads, r.bytes, r.checked, r.bad, r.errors, lost,
        r.reads ? r.end - r.started : 0, r.total, r.min, p95, r.max, r.first, r.last, r.verifyMax);
}
} // namespace store
static void lost_drive(unsigned a) {
    if (a == store::drive)
        store::lost = true;
}
