#pragma once
#include "../usb-host/inventory.hpp"
namespace replay {
using namespace bridge::inventory;
using bridge::Byte;
using bridge::Bytes;
struct Fixture {
    const char* name;
    uint16_t vid, pid;
    unsigned clock;
    const char* source;
    Bytes config;
};
#include "captures.inc"
// One four-port root hub with a second four-port hub on socket 1.
// Paths remain fixed across address reassignments and order changes.
constexpr uint32_t sockets[] = {2, 3, 4, 0x104, 0x103, 0x102, 0x101};
} // namespace replay
