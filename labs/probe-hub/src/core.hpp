#pragma once
#include <stdint.h>
#include <stddef.h>
#include "ports.h"

#ifndef HUB_REV
#define HUB_REV "native"
#define HUB_PROFILE "simulation"
#endif
#ifdef HUB_RESCUE
#define HUB_VERSION "0.1"
#elif defined(HUB_FOUR)
#define HUB_VERSION "1.1"
#else
#define HUB_VERSION "1.0"
#endif
#define HUB_BUILD HUB_VERSION "-" HUB_PROFILE "-" HUB_REV

namespace hub {
struct Indicator {
    uint32_t last = 0;
    uint32_t next(uint32_t now, unsigned slot, bool full) {
        if (now - last < 50000 || full)
            return 0;
        last = now;
        static constexpr uint32_t colors[] = {0x00000300, 0x00040000, 0x04000000, 0x03000300, 0x02020200};
        return colors[slot];
    }
};

enum class Action { none, reboot, bootsel };
enum class Event : uint8_t {
    start,
    mount,
    loss,
    select,
    release,
    reset,
    busy,
    fault,
    update,
    connect,
    disconnect,
    stale,
    uart
};
struct Port {
    unsigned baud = 115200;
    volatile unsigned rx = 0, tx = 0, dropped = 0, errors = 0;
    bool enabled = false;
};
struct Device {
    const char *serial = "OFFLINE";
    Port ports[HUB_PORTS]{};
    virtual void release() = 0;
    virtual bool reset(unsigned slot, bool run) = 0;
    virtual bool uart(unsigned slot, bool on) = 0;
    virtual bool pending() const = 0;
    virtual void resources(char *out, size_t cap) const = 0;
    virtual unsigned now() const = 0;
};

struct Packet {
    unsigned epoch;
    uint8_t slot, len, data[64];
};

// One foreground owner for commands, queued groups, PIO and target changes.
struct Hub {
    explicit Hub(Device &device) : io(device) { log(Event::start); }
    Device &io;
#ifdef HUB_FOUR
    struct Attachment {
        char uid[17]{};
        unsigned generation = 0;
        bool debug = false;
    } attached[HUB_PORTS]{};
    unsigned nextGeneration = 0;
    void detach(unsigned port);
#endif
    unsigned slot = 0;
    unsigned epoch = 1, commands = 0, rejects = 0, stale = 0, forced = 0, faults = 0, packets = 0;
    bool active = false;
    Action action = Action::none;
    static constexpr unsigned depth = 8;
    Packet queue[depth]{};
    unsigned head = 0, count = 0, ready = 0;
    struct Record {
        unsigned ms;
        Event event;
        uint8_t slot;
    };
#ifdef HUB_DIAGNOSTIC
    static constexpr unsigned logSize = 128;
#else
    static constexpr unsigned logSize = 24;
#endif
    Record records[logSize]{};
    unsigned cursor = 0;
    void log(Event event);
    bool busy() const { return active || count || io.pending(); }
    void invalidate();
    void lost();
    bool enqueue(const uint8_t *bytes, unsigned n, unsigned received_epoch);
    bool pop(Packet &packet);
    bool current(const Packet &p) const {
        return p.epoch == epoch && p.slot == slot && action == Action::none;
    }
    void command(const char *line, char *out, size_t cap);
};

struct Line {
    char text[96]{};
    unsigned n = 0;
    bool invalid = false;
    bool feed(char c);
    void clear() {
        invalid = false;
        n = 0;
    }
};
} // namespace hub
