// RP2040 native ports on A/B are devices. A's GP16/17 host is a different root port.
#include "tusb.h"
#include "pio_usb.h"
namespace usb {
constexpr uint16_t vendor = 0xcafe, productA = 0x40b1, productB = 0x40b2;
static bool device, host;
static uint rx, tx, over, queries, attach, detach;
static uint16_t vids[10], pids[10];
static void service() {
    if (device) {
        tud_task_ext(0, false);
        if (tud_mounted()) {
            uint8_t pkt[4];
            for (int i = 0; i < 16 && tud_midi_packet_read(pkt); i++) {
                ++rx;
                if (tud_midi_packet_write(pkt))
                    ++tx;
                else
                    ++over;
            }
            if (tud_cdc_available()) {
                char buf[64];
                auto n = tud_cdc_read(buf, sizeof buf);
                for (uint i = 0; i < n; ++i)
                    if (buf[i] == '?') {
                        tud_cdc_write_str(identity);
                        tud_cdc_write_str("\r\n");
                        tud_cdc_write_flush();
                        queries++;
                    }
            }
        }
    }
    if (host)
        tuh_task_ext(0, false);
}
static int peer() {
    for (int i = 0; i < CFG_TUH_MIDI; i++) {
        tuh_itf_info_t it;
        if (tuh_midi_mounted(i) && tuh_midi_itf_get_info(i, &it) && it.daddr < 10 &&
            vids[it.daddr] == vendor && pids[it.daddr] == productB && it.desc.bInterfaceNumber == 3)
            return i;
    }
    return -1;
}
static void loopback(uint total) {
    int i = host ? peer() : -1;
    if (i < 0 || !total || total > 3000)
        return reply("NO PEER");
    uint start = time_us_32(), worst = 0, good = 0;
    for (uint k = 0; k < total; k++) {
        uint8_t packet[] = {uint8_t(k % 2 ? 8 : 9), uint8_t(k % 2 ? 0x80 : 0x90), uint8_t((k / 2) % 128),
                            uint8_t(k % 2 ? 0 : 64)};
        uint8_t got[4];
        uint now = time_us_32();
        if (!tuh_midi_packet_write(i, packet))
            break;
        tuh_midi_write_flush(i);
        bool read = false;
        while (time_us_32() - now < 100000) {
            service();
            tdm::service();
            if (tuh_midi_packet_read(i, got)) {
                read = true;
                break;
            }
        }
        if (!read || memcmp(got, packet, 4))
            break;
        ++good;
        uint elapsed = time_us_32() - now;
        if (elapsed > worst)
            worst = elapsed;
    }
    reply("LOOP n=%u correct=%u us=%u max_us=%u", total, good, time_us_32() - start, worst);
}
static void ports() {
    uint8_t hub = 7;
    if (!host || vids[hub] != 0x2109 || pids[hub] != 0x2822 || !tuh_mounted(hub))
        return reply("NO HUB");
    uint8_t buf[16] = {};
    auto get = [&](uint8_t type, uint8_t rq, uint value, uint index, uint len) {
        tusb_control_request_t setup{};
        setup.bmRequestType = type;
        setup.bRequest = rq;
        setup.wValue = value;
        setup.wIndex = index;
        setup.wLength = len;
        tuh_xfer_t x{};
        x.daddr = hub;
        x.setup = &setup;
        x.buffer = buf;
        return tuh_control_xfer(&x) && x.result == XFER_RESULT_SUCCESS;
    };
    if (!get(0xa0, 6, 0x2900, 0, 9))
        return reply("NO DESCRIPTOR");
    int count = buf[2];
    char text[220] = {};
    int len = 0;
    for (int i = 1; i <= count && i <= 8; i++) {
        bool ok = get(0xa3, 0, 0, i, 4);
        len += snprintf(text + len, sizeof text - len, " p%d=%s%02x%02x/%02x%02x", i, ok ? "" : "?", buf[1],
                        buf[0], buf[3], buf[2]);
    }
    reply("HUB ports=%d%s", count, text);
}
static bool command(char *s) {
    if (board > 1)
        return false;
    uint n;
    if (!board && !strcmp(s, "ports"))
        ports();
    else if (!strcmp(s, "device")) {
        tusb_rhport_init_t init = {TUSB_ROLE_DEVICE, TUSB_SPEED_FULL};
        if (!device)
            device = tusb_init(0, &init);
        reply("DEVICE %d", device);
    } else if (!board && !host && !strcmp(s, "pio")) {
        pio_usb_configuration_t p = PIO_USB_DEFAULT_CONFIG;
        p.pin_dp = yd::host_dp;
        p.tx_ch = 7;
        tusb_rhport_init_t init = {TUSB_ROLE_HOST, TUSB_SPEED_FULL};
        host = tuh_configure(1, TUH_CFGID_RPI_PIO_USB_CONFIGURATION, &p) && tusb_init(1, &init);
        reply("PIO %d", host);
    } else if (device && !strcmp(s, "disconnect")) {
        tud_disconnect();
        reply("USB down");
    } else if (device && !strcmp(s, "connect")) {
        tud_connect();
        reply("USB up");
    } else if (board == 1 && device && !strcmp(s, "replug")) {
        tud_disconnect();
        busy_wait_ms(500);
        tud_connect();
        reply("REPLUG");
    } else if (!board && host && sscanf(s, "loop %u", &n) == 1)
        loopback(n);
    else if (!strcmp(s, "usb")) {
        char msg[256] = {};
        int len = 0;
        if (host)
            for (int i = 1; i < 10; i++)
                if (vids[i])
                    len += snprintf(msg + len, sizeof msg - len, " %d=%04x:%04x[%d]", i, vids[i], pids[i],
                                    tuh_mounted(i));
        reply("USB dev=%d mount=%d rx=%u tx=%u lost=%u cdc=%u pio=%u attach=%u detach=%u peer=%d%s", device,
              device && tud_mounted(), rx, tx, over, queries, host, attach, detach, host ? peer() : -1, msg);
    } else
        return false;
    return true;
}
} // namespace usb
extern "C" {
void tuh_enum_descriptor_device_cb(uint8_t a, const tusb_desc_device_t *d) {
    if (a < 10) {
        usb::vids[a] = d->idVendor;
        usb::pids[a] = d->idProduct;
    }
}
void tuh_mount_cb(uint8_t) { usb::attach++; }
void tuh_umount_cb(uint8_t) { usb::detach++; }
uint8_t const *tud_descriptor_device_cb() {
    static tusb_desc_device_t d{};
    d.bLength = 18;
    d.bDescriptorType = 1;
    d.bcdUSB = 0x200;
    d.bDeviceClass = TUSB_CLASS_MISC;
    d.bDeviceSubClass = MISC_SUBCLASS_COMMON;
    d.bDeviceProtocol = MISC_PROTOCOL_IAD;
    d.bMaxPacketSize0 = 64;
    d.idVendor = usb::vendor;
    d.idProduct = board ? usb::productB : usb::productA;
    d.bcdDevice = 0x0100;
    d.iManufacturer = 1;
    d.iProduct = 2;
    d.iSerialNumber = 3;
    d.bNumConfigurations = 1;
    return (uint8_t const *)&d;
}
uint8_t const *tud_descriptor_configuration_cb(uint8_t) {
    static const uint8_t desc[] = {
        TUD_CONFIG_DESCRIPTOR(1, 4, 0, TUD_CONFIG_DESC_LEN + TUD_CDC_DESC_LEN + TUD_MIDI_DESC_LEN, 0, 100),
        TUD_CDC_DESCRIPTOR(0, 0, 0x81, 8, 2, 0x82, 64), TUD_MIDI_DESCRIPTOR(2, 0, 3, 0x83, 64)};
    return desc;
}
uint16_t const *tud_descriptor_string_cb(uint8_t i, uint16_t) {
    static uint16_t out[40];
    if (i > 3)
        return nullptr;
    if (i == 0) {
        out[0] = 0x304;
        out[1] = 0x409;
        return out;
    }
    const char *s = i == 1 ? "miniMIDI Labs" : i == 3 ? uid : board ? "Lab B MIDI Echo" : "Lab A MIDI Echo";
    uint n = strlen(s);
    out[0] = 0x302 + 2 * n;
    for (uint j = 0; j < n; j++)
        out[j + 1] = s[j];
    return out;
}
}
