#pragma once
// Include once, from performance/pico.cpp after tusb.h. USB clock = 120 MHz.
#include "host.hpp"
#include "hardware/dma.h"
#include "pio_usb.h"
#include <cstdio>

#include "midi.hpp"
namespace r96 {
struct PicoBus : MidiBus {
    bool device() {
        tusb_rhport_init_t dev{TUSB_ROLE_DEVICE, TUSB_SPEED_FULL};
        return tusb_init(0, &dev);
    }
    bool pio() {
        // The pinned PIO driver claims these resources itself during init.
        if (clock_get_hz(clk_sys) != 120000000 || dma_channel_is_claimed(7) || pio_sm_is_claimed(pio0, 0) ||
            pio_sm_is_claimed(pio0, 1) || pio_sm_is_claimed(pio0, 2))
            return false;
        tusb_rhport_init_t host{TUSB_ROLE_HOST, TUSB_SPEED_FULL};
        pio_usb_configuration_t cfg = PIO_USB_DEFAULT_CONFIG;
        cfg.pin_dp = 16; // GP17 D-, PIO0 SM 0/1/2
        cfg.tx_ch = 7;
        return tuh_configure(1, TUH_CFGID_RPI_PIO_USB_CONFIGURATION, &cfg) && tusb_init(1, &host);
    }
    void serviceDevice() { tud_task_ext(0, false); }
};
inline PicoBus bus;
inline Host<PicoBus> host(bus);
inline Lamps physical, simulated;
inline uint32_t peakPollUs{}, configs{};

inline void poll() {
    const auto start = time_us_32();
    host.poll();
    if (tud_mounted()) {
        Packet p;
        for (unsigned n = 0; n < 16 && tud_midi_packet_read(p.data()); ++n)
            host.receive(host.session(Origin::Pc), p, time_us_32());
    } else {
        host.detach(host.session(Origin::Pc));
    }
    const uint32_t elapsed = time_us_32() - start;
    if (elapsed > peakPollUs)
        peakPollUs = elapsed;
}

// Class presence comes from the current configuration. Only report addresses
// that reached tuh_mount_cb. No audio, storage or guest CDC driver is started.
inline Port ports[CFG_TUH_DEVICE_MAX + 1]{};
inline void report() {
    char line[154];
    snprintf(line, sizeof line, "PIO=%u ticks=%lu configs=%lu pollMaxUs=%lu rejected=%lu stale=%lu\r\n",
             unsigned(host.hosting()), (unsigned long)(host.hosting() ? pio_usb_host_get_frame_number() : 0),
             (unsigned long)configs, (unsigned long)peakPollUs, (unsigned long)host.rejected,
             (unsigned long)host.stale.load());
    tud_cdc_write_str(line);
    for (Byte a = 1; a <= CFG_TUH_DEVICE_MAX; ++a) {
        auto& p = ports[a];
        uint16_t vid, pid;
        tuh_bus_info_t path{};
        if (p.mounted && tuh_vid_pid_get(a, &vid, &pid) && tuh_bus_info_get(a, &path)) {
            snprintf(line, sizeof line, "%u/%u addr=%u %04x:%04x CDC=%d AS=%d MIDI=%d\r\n", path.hub_addr,
                     path.hub_port, a, vid, pid, p.cdc, p.audio, p.midi);
            tud_cdc_write_str(line);
        }
    }
    constexpr const char* names[] = {"apc", "guest", "pc", "sim", "replay"};
    for (unsigned i = 0; i < origins; ++i) {
        const auto& c = host.count[i];
        snprintf(line, sizeof line, "%s id=%lu rx=%lu,%lu,%lu,%lu drops=%lu lamps=%lu done=%lu busy=%lu\r\n",
                 names[i], (unsigned long)host.session(Origin(i)), (unsigned long)c.rx[0],
                 (unsigned long)c.rx[1], (unsigned long)c.rx[2], (unsigned long)c.rx[3],
                 (unsigned long)c.drops, (unsigned long)c.tx, (unsigned long)c.completed,
                 (unsigned long)c.busy);
        tud_cdc_write_str(line);
    }
    tud_cdc_write_flush();
}
} // namespace r96

#include "callbacks.hpp"
