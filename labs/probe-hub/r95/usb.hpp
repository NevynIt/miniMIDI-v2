#pragma once
#include "tusb.h"
#include "pio_usb.h"

// Native CDC stays available even when the PIO root has no device.
extern "C" uint8_t const *tud_descriptor_device_cb() {
    static const uint8_t device[] = {18, 1, 0, 2, 0xef, 2, 1, 64, 0x8a, 0x2e, 9, 0, 0, 1, 1, 2, 3, 1};
    return device;
}
extern "C" uint8_t const *tud_descriptor_configuration_cb(uint8_t) {
    static const uint8_t cfg[] = {
        TUD_CONFIG_DESCRIPTOR(1, 2, 0, TUD_CONFIG_DESC_LEN + TUD_CDC_DESC_LEN, 0, 100),
        TUD_CDC_DESCRIPTOR(0, 0, 0x81, 8, 2, 0x82, 64)};
    return cfg;
}
extern "C" uint16_t const *tud_descriptor_string_cb(uint8_t index, uint16_t) {
    static uint16_t text[32];
    const char *strings[] = {nullptr, "miniMIDI Labs", "miniMIDI R95", uid};
    if (index >= 4)
        return nullptr;
    unsigned n = 1;
    if (index == 0)
        text[1] = 0x0409;
    else {
        n = strlen(strings[index]);
        for (unsigned i = 0; i < n; ++i)
            text[i + 1] = strings[index][i];
    }
    text[0] = (3 << 8) | (2 * n + 2);
    return text;
}

// No downstream streaming drivers. Retain only standard interface summaries.
namespace bus {
static bool active;
static uint32_t started;
static unsigned devices, mounts, configs, states;
static char log[64][92];
static unsigned count;
template <typename... T> static void add(const char *fmt, T... args) {
    if (count < 64)
        snprintf(log[count++], sizeof log[0], fmt, args...);
}
static void start() {
    pio_usb_configuration_t cfg = PIO_USB_DEFAULT_CONFIG;
    cfg.pin_dp = 16;
    cfg.tx_ch = 7;
    cfg.pio_tx_num = cfg.pio_rx_num = 1;
    tusb_rhport_init_t host{TUSB_ROLE_HOST, TUSB_SPEED_FULL};
    active = tuh_configure(1, TUH_CFGID_RPI_PIO_USB_CONFIGURATION, &cfg) && tusb_init(1, &host);
    started = time_us_32();
    reply(active ? "HOST GP16+ GP17- DMA7" : "HOST init error");
}
static void finish() {
    for (unsigned i = 0; i < count; i++)
        reply(log[i]);
    char out[120];
    snprintf(out, sizeof out, "END dev=%u configs=%u mounts=%u states=%x ms=%lu reset=1", devices, configs,
             mounts, states, (unsigned long)((time_us_32() - started) / 1000));
    reply(out);
    uart_tx_wait_blocking(uart0);
    watchdog_reboot(0, 0, 5);
    while (true)
        tight_loop_contents();
}
static void poll() {
    if (!active)
        return;
    tuh_task_ext(0, false);
    states |= 1u << ((gpio_get_all() >> 16) & 3);
    if (time_us_32() - started > 8000000)
        finish();
}
} // namespace bus
extern "C" void tuh_enum_descriptor_device_cb(uint8_t addr, const tusb_desc_device_t *d) {
    tuh_bus_info_t path{};
    tuh_bus_info_get(addr, &path);
    bus::add("DEVICE a=%u hub=%u port=%u vidpid=%04x:%04x class=%02x", addr, path.hub_addr, path.hub_port,
             d->idVendor, d->idProduct, d->bDeviceClass);
    ++bus::devices;
}
extern "C" bool tuh_enum_descriptor_configuration_cb(uint8_t addr, uint8_t,
                                                     const tusb_desc_configuration_t *cfg) {
    auto p = reinterpret_cast<const uint8_t *>(cfg);
    unsigned len = cfg->wTotalLength;
    if (len < 9 || len > CFG_TUH_ENUMERATION_BUFSIZE)
        return false;
    ++bus::configs;
    for (unsigned i = 0; i + 2 <= len;) {
        unsigned n = p[i];
        if (n < 2 || n > len - i)
            return false;
        if (p[i + 1] == 4 && n >= 9) {
            bus::add("IF a=%u i=%u alt=%u class=%02x/%02x/%02x eps=%u", addr, p[i + 2], p[i + 3], p[i + 5],
                     p[i + 6], p[i + 7], p[i + 4]);
        }
        i += n;
    }
    return true;
}
extern "C" void tuh_mount_cb(uint8_t addr) {
    ++bus::mounts;
    bus::add("MOUNT a=%u", addr);
}
extern "C" void tuh_umount_cb(uint8_t addr) {
    bus::add("REMOVE a=%u", addr);
}
