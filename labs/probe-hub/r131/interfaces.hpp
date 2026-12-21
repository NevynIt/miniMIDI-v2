#pragma once
// Only standard descriptor requests on endpoint zero. No SET_INTERFACE,
// playback, MIDI bytes, class drivers, HID reports or downstream reset command.
namespace interfaces {
static bool configuration(uint8_t addr, uint8_t *raw, size_t cap) {
    if (tuh_descriptor_get_configuration_sync(addr, 0, raw, 9) != XFER_RESULT_SUCCESS || raw[0] != 9 ||
        raw[1] != TUSB_DESC_CONFIGURATION)
        return false;
    unsigned total = raw[2] | (raw[3] << 8);
    if (total < 9 || total > cap ||
        tuh_descriptor_get_configuration_sync(addr, 0, raw, total) != XFER_RESULT_SUCCESS ||
        total != unsigned(raw[2] | (raw[3] << 8)))
        return false;
    unsigned itf = 255, alt = 255, expect = 0, type = 0, sub = 0;
    for (unsigned i = 0; i < total;) {
        if (total - i < 2)
            return false;
        const auto *p = raw + i;
        const unsigned n = p[0];
        if (n < 2 || n > total - i)
            return false;
        if (p[1] == TUSB_DESC_INTERFACE) {
            if (n < 9 || expect)
                return false;
            itf = p[2];
            alt = p[3];
            expect = p[4];
            type = p[5];
            sub = p[6];
        } else if (p[1] == TUSB_DESC_ENDPOINT) {
            if (!expect || n < 7)
                return false;
            --expect;
            bus::add("EP a=%u i=%u.%u addr=%02x attr=%02x max=%u interval=%u", addr, itf, alt, p[2], p[3],
                     p[4] | p[5] << 8, p[6]);
        } else if (type == 1 && sub == 2 && p[1] == 0x24 && n >= 8 && p[2] == 2 && p[3] == 1) {
            const unsigned count = p[7];
            if (n < 8 + 3 * (count ? count : 2))
                return false;
            for (unsigned j = 0; j < (count ? count : 2); ++j) {
                const auto *r = p + 8 + 3 * j;
                bus::add("FORMAT a=%u i=%u.%u ch=%u bytes=%u bits=%u %s=%u", addr, itf, alt, p[4], p[5], p[6],
                         count ? "Hz" : (j ? "maxHz" : "minHz"), r[0] | r[1] << 8 | r[2] << 16);
            }
        }
        i += n;
    }
    return itf != 255 && !expect;
}
static bool bravo(uint8_t addr) {
    uint8_t serial[64]{};
    if (tuh_descriptor_get_serial_string_sync(addr, 0x409, serial, sizeof serial) != XFER_RESULT_SUCCESS ||
        serial[0] != 34 || serial[1] != TUSB_DESC_STRING)
        return false;
    for (unsigned i = 0; i < 16; ++i)
        if (serial[3 + 2 * i] || serial[2 + 2 * i] != "50447350B0AA9A1C"[i])
            return false;
    return true;
}
static void check() {
    static uint8_t buf[CFG_TUH_ENUMERATION_BUFSIZE];
    for (uint8_t addr = 1; addr <= CFG_TUH_DEVICE_MAX; ++addr) {
        uint16_t vid, pid;
        if (!tuh_mounted(addr) || !tuh_vid_pid_get(addr, &vid, &pid))
            continue;
        memset(buf, 0, sizeof buf);
        const bool ok = configuration(addr, buf, sizeof buf);
        bus::add("REREAD a=%u ok=%u", addr, ok);
        if (vid == 0x2e8a && pid == 0x000a)
            bus::add("BRAVO a=%u exact_uid=%u", addr, bravo(addr));
    }
}
} // namespace interfaces
