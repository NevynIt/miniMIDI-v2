#include "player.hpp"
#include "patchbay.hpp"
#include "pico/multicore.h"
#include "pico/stdlib.h"
#include "hardware/uart.h"
#include "tusb.h"
#include "host/usbh_pvt.h"
#include "host/hcd.h"
#include <cstdarg>
#include <cstdio>

namespace {
using namespace bridge;
// Keep UART writes off the USB callback path.
char logData[8192];
unsigned wr, rd, logDrops;
void logf_usb(const char* fmt, ...) {
    char buf[128];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    for (char c : buf) {
        if (!c)
            break;
        if (wr - rd == sizeof logData) {
            ++logDrops;
            break;
        }
        logData[wr++ % sizeof logData] = c;
    }
}
Device dev[CFG_TUH_DEVICE_MAX + 1];
uint32_t activity;
uint32_t ms() {
    return to_ms_since_boot(get_absolute_time());
}
#include "stream.hpp"
Patchbay bay;
void synth(Byte part, Packet p) {
    if (session.phase == Session::Running)
        player::send(p, part);
}
unsigned portPath(Byte addr) {
    unsigned path = 0;
    for (int depth = 0; addr && depth <= CFG_TUH_HUB; ++depth) {
        hcd_devtree_info_t tree{};
        hcd_devtree_get_info(addr, &tree);
        path = (path << 8) | tree.hub_port;
        addr = tree.hub_addr;
    }
    return path;
}
bool openDriver(Byte, Byte addr, const tusb_desc_interface_t* itf, uint16_t length) {
    if (!addr || addr > CFG_TUH_DEVICE_MAX)
        return false;
    auto& d = dev[addr];
    Format fmt;
    auto ports = inspect(
        {reinterpret_cast<const Byte*>(itf), length}, [&](Byte num, Byte alt, Byte proto, Bytes desc) {
            if (desc[1] == 4)
                fmt = {};
            fmt.parse(proto, desc);
            if (desc[1] == 5 && desc.size() >= 7 && fmt.bytes48() && !(desc[3] & 0x30)) {
                auto capacity = unsigned(desc[4] + 256 * desc[5]);
                logf_usb("  %uch %u-bit slots=%u bytes/ms@48k=%u %s\r\n", fmt.channels, fmt.bits, fmt.width,
                         fmt.bytes48(),
                         fmt.bytes48() > 1023 || fmt.bytes48() > capacity ? "too large" : "check rate/clock");
            }
            if (desc[1] == 4)
                logf_usb("AS dev=%u itf=%u alt=%u protocol=%02x\r\n", addr, num, alt, proto);
            if (desc[1] == 5 && desc.size() >= 7)
                logf_usb("  %s ep=%02x attr=%02x max=%u interval=%u\r\n", desc[2] & 128 ? "IN" : "OUT",
                         desc[2], desc[3], desc[4] + 256 * desc[5], desc[6]);
            if (desc[1] == 36) {
                logf_usb("  CS");
                for (auto v : desc)
                    logf_usb(" %02x", v);
                logf_usb("\r\n");
            }
        });
    if (!ports.valid)
        return false;
    profiles[addr].scan({reinterpret_cast<const Byte*>(itf), length});
    d.ep.audio |= ports.audio;
    if (d.ep.in || d.ep.out || (!ports.in && !ports.out))
        return false;
    if (itf->bInterfaceNumber >= CFG_TUH_INTERFACE_MAX)
        return false;
    // Open only the selected bulk pair. ISO endpoints remain at alternate zero.
    auto open = [addr](Byte ep, Byte n) {
        if (!ep)
            return false;
        tusb_desc_endpoint_t desc{};
        desc.bLength = 7;
        desc.bDescriptorType = 5;
        desc.bEndpointAddress = ep;
        desc.bmAttributes.xfer = TUSB_XFER_BULK;
        desc.wMaxPacketSize = n;
        return tuh_edpt_open(addr, &desc);
    };
    d.ep.itf = ports.itf;
    d.ep.rxCables = ports.rxCables;
    d.ep.txCables = ports.txCables;
    if (open(ports.in, ports.inSize)) {
        d.ep.in = ports.in;
        d.ep.inSize = ports.inSize;
    }
    if (open(ports.out, ports.outSize)) {
        d.ep.out = ports.out;
        d.ep.outSize = ports.outSize;
    }
    return d.ep.in || d.ep.out;
}
bool configure(Byte addr, Byte itf) {
    usbh_driver_set_config_complete(addr, itf);
    return true;
}
bool complete(Byte addr, Byte ep, xfer_result_t result, uint32_t bytes) {
    if (!addr || addr > CFG_TUH_DEVICE_MAX)
        return false;
    auto& d = dev[addr];
    if (ep == d.ep.in)
        d.reading = false;
    else if (ep == d.ep.out)
        d.writing = false;
    else
        return false;
    if (result != XFER_RESULT_SUCCESS || bytes > 64 || bytes % 4) {
        ++d.errors;
        d.retry = ms() + 100;
        if (ep == d.ep.out)
            d.q.panic();
        return true;
    }
    if (ep == d.ep.out) {
        if (addr == bay.slots[0].addr)
            bay.delivered(d.tx, bytes / 4);
        d.sent += bytes / 4;
        return true;
    }
    for (unsigned i = 0; i < bytes / 4; ++i) {
        auto p = d.rx[i];
        if (!voice(p))
            continue;
        activity = ms() + 80;
        bay.receive(dev, addr, p, synth);
    }
    return true;
}
void closeDriver(Byte addr) {
    if (!addr || addr > CFG_TUH_DEVICE_MAX)
        return;
    bay.detach(dev, addr, synth);
    if (session.addr == addr)
        resetSession();
    else if (!bay.managed && dev[addr].ep.in)
        player::stop();
    profiles[addr] = {};
    if (!bay.managed && dev[addr].ep.in)
        for (auto& dest : dev)
            if (dest.mounted && dest.ep.out)
                dest.q.panic();
    dev[addr] = {};
}
void service(Byte addr, uint32_t now) {
    auto& d = dev[addr];
    if (!d.mounted || (d.retry && int32_t(now - d.retry) < 0))
        return;
    d.retry = 0;
    if (d.ep.in && !d.reading)
        d.reading = usbh_edpt_xfer(addr, d.ep.in, reinterpret_cast<Byte*>(d.rx), d.ep.inSize);
    if (d.ep.out && !d.writing) {
        auto n =
            addr == bay.slots[0].addr ? bay.leds(d.tx, d.ep.outSize / 4) : d.q.drain(d.tx, d.ep.outSize / 4);
        if (!n)
            return;
        d.writing = usbh_edpt_xfer(addr, d.ep.out, reinterpret_cast<Byte*>(d.tx), 4 * n);
        if (!d.writing) {
            ++d.errors;
            d.q.panic();
            d.retry = now + 100;
        }
    }
}
} // namespace
extern "C" const usbh_class_driver_t* usbh_app_driver_get_cb(uint8_t* count) {
    static const usbh_class_driver_t driver = {
        "MIDI", []() {return true; }, []() {return true; }, openDriver, configure, complete, closeDriver};
    *count = 1;
    return &driver;
}
extern "C" void tuh_mount_cb(uint8_t addr) {
    if (!addr || addr > CFG_TUH_DEVICE_MAX)
        return;
    auto& d = dev[addr];
    d.mounted = true;
    if (d.ep.audio)
        logf_usb("Audio candidates=%u rejected=%u\r\n", profiles[addr].count, profiles[addr].rejected);
    uint16_t vid = 0, pid = 0;
    tuh_vid_pid_get(addr, &vid, &pid);
    Identity id{vid, pid, portPath(addr)};
    bool before = bay.managed;
    int slot = bay.attach(addr, id, d.ep);
    if (Patchbay::model(id) && slot != 0) {
        // Keep unknown APC layouts out of both the panel and musical paths.
        d.ep.in = d.ep.out = 0;
        logf_usb("APC layout unsupported or second panel ignored\r\n");
    }
    if (!before && bay.managed) {
        player::stop();
        for (auto& dest : dev)
            if (dest.mounted && dest.ep.out)
                dest.q.panic();
    }
    logf_usb("slot=%d path=%x interface=%u cables=%u/%u panel=%u\r\n", slot, id.path, d.ep.itf, d.ep.rxCables,
             d.ep.txCables, slot == 0);
    logf_usb("mount %u %04x:%04x %s MIDI IN=%02x OUT=%02x AS=%u\r\n", addr, vid, pid,
             tuh_speed_get(addr) == TUSB_SPEED_FULL ? "FS" : "LS", d.ep.in, d.ep.out, d.ep.audio);
}
extern "C" void tuh_umount_cb(uint8_t addr) {
    logf_usb("remove %u\r\n", addr);
}
int main() {
    uart_init(uart0, 115200);
    gpio_set_function(0, GPIO_FUNC_UART);
    gpio_init(PICO_DEFAULT_LED_PIN);
    gpio_set_dir(PICO_DEFAULT_LED_PIN, true);
    alignas(8) static uint32_t stack[8192];
    multicore_launch_core1_with_stack(player::run, stack, sizeof stack);
    logf_usb("miniMIDI USB host / MIDI 1.0 / DSP-VM audio\r\n");
    if (!tuh_init(0))
        panic("USB host init");
    uint32_t next = 0;
    while (true) {
        audioFrame();
        tuh_task_ext(0, false);
        setupAudio();
        bay.refresh(session.phase == Session::Running && session.audio.packets &&
                    !mm::Ring<engine::Frame>::read(player::fault));
        uint32_t now = ms();
        bool connected = false, midi = false, route = false, audio = false;
        bool report = int32_t(now - next) >= 0;
        if (report)
            next = now + 3000;
        for (Byte i = 1; i <= CFG_TUH_DEVICE_MAX; ++i) {
            auto& d = dev[i];
            if (!d.mounted)
                continue;
            connected = true;
            audio |= d.ep.audio;
            midi |= d.ep.in || d.ep.out;
            if (!bay.managed && d.ep.in)
                for (auto& dest : dev)
                    route |= canRoute(d, dest);
            service(i, now);
            if (report)
                logf_usb("%u rx=%u tx=%u dropped=%u errors=%u logloss=%u\r\n", i, d.received, d.sent,
                         d.q.drops, d.errors, logDrops);
        }
        if (bay.managed) {
            for (int i = 0; i < 6; i++)
                for (unsigned j = 1; j < 6; j++)
                    route |= bay.enabled(i, j + 1) && bay.slots[j].addr && bay.slots[j].output;
        }
        unsigned hubs = 0;
        for (Byte i = CFG_TUH_DEVICE_MAX + 1; i <= CFG_TUH_DEVICE_MAX + CFG_TUH_HUB; ++i)
            hubs += tuh_mounted(i);
        if (report)
            logf_usb("hubs=%u route=%u audio=%u\r\n", hubs, route, audio);
        if (report)
            logf_usb("Audio state=%u packets=%u gaps=%u under=%u micDrop=%u DSPfault=%u\r\n",
                     unsigned(session.phase), session.audio.packets, session.gap, session.audio.under,
                     session.audio.over, mm::Ring<engine::Frame>::read(player::fault));
        if (report && session.in) {
            logf_usb("Mic %u Hz packets=%u peak=%u monitor=%u\r\n", session.in->rate, session.audio.captures,
                     session.audio.peak, player::micLevel);
            session.audio.peak = 0;
        }
        connected |= hubs != 0;
        unsigned flashes = route ? 4 : midi ? 3 : connected ? 2 : 1;
        auto t = now % 2000;
        bool led = (t < flashes * 220 && t % 220 < 90) || (audio && t >= 1100 && t < 1650);
        if (session.audio.packets && session.phase == Session::Running)
            led = t > 100;
        gpio_put(PICO_DEFAULT_LED_PIN, led || (activity && int32_t(activity - now) > 0));
        while (rd != wr && uart_is_writable(uart0))
            uart_write_blocking(uart0, reinterpret_cast<uint8_t*>(&logData[rd++ % sizeof logData]), 1);
    }
}
