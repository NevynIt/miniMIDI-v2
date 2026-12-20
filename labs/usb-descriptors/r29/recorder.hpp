#pragma once
#include "tusb.h"
#include "apc.hpp"
#include <cstring>
// Slot A. No audio, mass storage, MIDI, or vendor interfaces. The CDC
// stream is a one-way digital tap, never a clock or a command source.
extern "C" {
extern char r29_uid[17];
const uint8_t* tud_descriptor_device_cb() {
    static constexpr tusb_desc_device_t desc = {sizeof(tusb_desc_device_t),
                                                TUSB_DESC_DEVICE,
                                                0x0200,
                                                TUSB_CLASS_MISC,
                                                MISC_SUBCLASS_COMMON,
                                                MISC_PROTOCOL_IAD,
                                                64,
                                                0xcafe,
                                                0x4029,
                                                0x0100,
                                                1,
                                                2,
                                                3,
                                                1};
    return reinterpret_cast<const uint8_t*>(&desc);
}
const uint8_t* tud_descriptor_configuration_cb(uint8_t idx) {
    static const uint8_t cfg[] = {
        TUD_CONFIG_DESCRIPTOR(1, 2, 0, TUD_CONFIG_DESC_LEN + TUD_CDC_DESC_LEN, 0, 100),
        TUD_CDC_DESCRIPTOR(0, 0, 0x81, 8, 2, 0x82, 64)};
    return idx ? nullptr : cfg;
}
const uint16_t* tud_descriptor_string_cb(uint8_t idx, uint16_t) {
    static uint16_t s[32];
    const char* names[] = {"", "miniMIDI", "R29 private take", r29_uid};
    if (idx >= 4)
        return nullptr;
    unsigned n = idx ? strlen(names[idx]) : 1;
    s[0] = (TUSB_DESC_STRING << 8) | (n * 2 + 2);
    if (!idx)
        s[1] = 0x0409;
    else
        for (unsigned i = 0; i < n; ++i)
            s[i + 1] = names[idx][i];
    return s;
}
}
namespace concert {
struct IO {
    unsigned stalled = 0, unmounted = 0, suspended = 0, noDtr = 0, shortWrite = 0;
    Take pack[8]; // nine full 64-byte packets, never a partial record

    unsigned drops = 0, records = 0, moves = 0, misses = 0;
    bool begin(unsigned id) {
        if (id == B)
            return true;
        tusb_rhport_init_t init{id == A ? TUSB_ROLE_DEVICE : TUSB_ROLE_HOST, TUSB_SPEED_FULL};
        if (!tusb_init(0, &init))
            return false;
        usb::running = id == C;
        return true;
    }
    unsigned inventory(unsigned id) {
        if (id != C)
            return 0;
        unsigned mask = 0;
        for (unsigned i = 1; i < usb::N; i++) {
            uint16_t vid, pid;
            if (!tuh_mounted(i) || !tuh_vid_pid_get(i, &vid, &pid))
                continue;
            switch ((uint32_t(vid) << 16) | pid) {
            case 0x0bda5411:
                mask += 1;
                break;
            case 0x001f0b21:
                mask += 16;
                break;
            case 0xcafe4052:
                mask += 256;
                break;
            case 0x09e8004e:
                mask += 4096;
                break;
            case 0x8644800b:
                mask += 65536;
                break;
            default:
                return 0;
            }
        }
        return mask;
    }
    bool ready(unsigned id) {
        if (id == A)
            return tud_cdc_connected();
        if (id == B)
            return true;
        return usb::address && tuh_mounted(usb::address) && usb::match_panel(usb::tree[usb::address]);
    }
    void pump(unsigned id, bool playing) {
        if (id == A) {
            tud_task_ext(0, false);
            if (!playing && tud_cdc_connected())
                tud_cdc_write_flush();
        } else if (id == C) {
            usb::service();
            if (!playing && !usb::sending && usb::current >= 0)
                usb::pad(usb::current, 0);
        }
    }
    void publish(Node& node) {
        if (node.board == A) {
            const unsigned pos = node.take.slot % 8;
            pack[pos] = node.take;
            if (pos != 7)
                return;
            if (!tud_mounted())
                ++unmounted;
            else if (tud_suspended())
                ++suspended;
            else if (!ready(A))
                ++noDtr;
            else if (tud_cdc_write_available() < sizeof pack)
                ++stalled;
            else if (tud_cdc_write(pack, sizeof pack) != sizeof pack)
                ++shortWrite;
            else {
                records += 8;
                return;
            }
            drops += 8;
        } else if (node.board == C) {
            if (!ready(C)) {
                ++misses;
                return;
            }
            if (!usb::sending && usb::current != int(node.pad)) {
                if (usb::pad(node.pad, 5))
                    ++moves;
                else
                    ++misses;
            }
        }
    }
};
} // namespace concert
