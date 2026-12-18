#pragma once
#include <stdint.h>

// Shared by the three YD-RP2040 boards. These are GPIO numbers on a target.
namespace yd {
enum Pin : uint8_t {
    uart_tx = 0, uart_rx = 1,
    bus_sda = 2, bus_scl = 3,
    d0 = 4, d1 = 5, d2 = 6, d3 = 7, tdm_bclk = 8, tdm_fs = 9,
    sd_clk = 10, sd_mosi = 11, sd_miso = 12, sd_cs = 13,
    pixel = 14, // GP15 stays free for the RP2040 USB workaround.
    host_dp = 16, host_dm = 17,
    audio_bclk = 18, audio_ws = 19, amp_data = 20, mic_data = 21, amp_enable = 22,
    id0 = 26, id1 = 27, display_sda = 28, display_scl = 29
};

enum class Usb : uint8_t { off, device, host };
struct Role {
    char name;
    Usb native;
    bool controller, pio_host, storage, mic, amp, display, pixels;
    uint8_t address;  // 7-bit I2C1 target address, zero for controller or idle
    uint8_t tx_lane;  // lane index, UINT8_MAX for idle. Arm separately after sync.
};

// ID1:ID0 = GP27:GP26. Inputs have pull-ups. A jumper to local GND reads 0.
// The role describes the fitted hardware. It never authorizes an SWD flash.
inline constexpr Role roles[] = {
    {'A', Usb::device, true,  true,  true,  true,  true,  false, false, 0,    0},
    {'C', Usb::host,   false, false, false, false, true,  false, false, 0x32, 2},
    {'B', Usb::device, false, false, false, true,  false, true,  true,  0x31, 1},
    {'-', Usb::off,    false, false, false, false, false, false, false, 0,    UINT8_MAX}
};
inline constexpr uint8_t straps(uint32_t gpio) { return (gpio >> id0) & 3u; }
inline constexpr uint8_t identify(uint32_t first, uint32_t second) {
    return straps(first) == straps(second) ? straps(first) : 3;
}
} // namespace yd
