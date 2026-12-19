#pragma once
#ifdef BENCH_HOST
#include "apc.hpp"
namespace usb {
static void product(uint a) {
    tusb_desc_device_t d;
    if (!running || a == 0 || a >= N || !tuh_mounted(a) || !tuh_descriptor_get_device_local(a, &d))
        return reply("UNAVAILABLE");
    uint8_t buf[128] = {};
    char text[64] = {};
    auto r = tuh_descriptor_get_product_string_sync(a, 0x409, buf, sizeof buf);
    for (uint i = 2; i < buf[0] && i < sizeof buf; i += 2)
        text[i / 2 - 1] = (buf[i] >= 32 && buf[i] < 127) ? buf[i] : '?';
    reply("DEVICE %u %04x:%04x device=%04x usb=%04x query=%u %s", a, d.idVendor, d.idProduct, d.bcdDevice,
          d.bcdUSB, r, text);
}

#include "iso.hpp"
static bool command(char *s) {
    if (board != 2)
        return false;
    uint a, off;
    if (!strcmp(s, "host")) {
        tusb_rhport_init_t init = {TUSB_ROLE_HOST, TUSB_SPEED_FULL};
        if (!running)
            running = tusb_init(0, &init);
        reply("HOST %d", running);
    } else if (running && sscanf(s, "iso %u %u", &a, &off) == 2)
        trial(a, off);
    else if (sscanf(s, "product %u", &a) == 1)
        product(a);
    else if (running && sscanf(s, "pad %u %u", &a, &off) == 2 && a < 40 &&
             (off == 0 || off == 21 || off == 5 || off == 45)) {
        reply("PAD %u %u queued=%d", a, off, pad(a, off));
    } else if (!strcmp(s, "tree")) {
        char msg[512] = {};
        uint n = 0;
        for (int i = 1; i < N; i++)
            if (tree[i].vid) {
                auto &t = tree[i];
                n += snprintf(msg + n, sizeof msg - n, " %d=%04x:%04x@%u.%u[%u,%u,%u,%u]", i, t.vid, t.pid,
                              t.parent, t.port, t.len, t.configs, t.mounts, tuh_mounted(i));
            }
        reply("USB on=%d sie=%08x tries=%u gone=%u tx=%u pad=%d apc=%u err=%u%s", running,
              running ? usb_hw->sie_status : 0, tries, gone, tx_bytes, current, address, tx_errors, msg);
    } else if (sscanf(s, "descriptor %u %u", &a, &off) == 2 && a < N && off < 1024) {
        char b[513] = {};
        for (uint i = 0; i < 256 && off + i < tree[a].len; i++)
            snprintf(b + 2 * i, 3, "%02x", tree[a].desc[off + i]);
        reply("CFG %s", b);
    } else
        return false;
    return true;
}
} // namespace usb
#elif defined(BENCH_DUAL)
#include "dual.hpp"
#else
namespace usb {
static void service() {}
static bool command(char *) { return false; }
} // namespace usb
#endif
