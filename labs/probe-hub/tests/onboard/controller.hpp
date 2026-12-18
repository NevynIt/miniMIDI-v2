#pragma once
#include <cstdint>

// A single SWD writer publishes state=Request last. The firmware writes state=Done last.
enum State : uint32_t { Idle, Request, Busy, Done, Failed };
enum Op : uint32_t {
    Line = 1,
    Packet,
    Deferred,
    Orphan,
    ResetBus,
    LineCoding,
    Loopback,
    Load,
    Hang,
    Starve
};
struct Result {
    uint32_t sent[3], received[3], mismatch[3], firstBad[3];
    uint32_t samples, p99, max, timeout, cycles, resets, duration, maxGap;
};
struct Mailbox {
    volatile uint32_t state;
    uint32_t magic, boots, lastExit, phase, endpoints, failures, loops;
    uint32_t us, size, reserved, usb, crc[3], spare;
    uint32_t op, count;
    uint8_t input[96], output[448];
    Result load;
};
static_assert(sizeof(Mailbox) == 696);
extern "C" Mailbox mailbox;
bool ready(uint8_t ep);
bool deliver(uint8_t ep, const void *src, unsigned n);
int receive(uint8_t ep, void *dest, unsigned cap);
void beginLoad(uint32_t now);
bool runLoad(uint32_t now);
void loopback();
