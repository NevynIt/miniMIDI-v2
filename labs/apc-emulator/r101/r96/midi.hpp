#pragma once
#include "host.hpp"
#include "tusb.h"
namespace r96 {
struct MidiBus {
    void serviceHost() { tuh_task_ext(0, false); }
    bool write(Byte idx, const Packet& p) {
        return tuh_midi_mounted(idx) && tuh_midi_packet_write(idx, p.data());
    }
    void flush(Byte idx) { tuh_midi_write_flush(idx); }
};
} // namespace r96
