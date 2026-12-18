// Adapted from the Lua runtime lab's Pico adapter. Only core 0 touches Lua.
#include "duet.hpp"
#include "station.hpp"
#include "audio.hpp"
#include "engine.hpp"
#include "pico/stdlib.h"
#include "tusb.h"
#ifdef MM_ENSEMBLE
#include "band.hpp"
#include "lua/pico/stack.hpp"
#endif

namespace duet {
namespace {
mm::Library files(2048);
mm::Station station(files);
volatile bool lost;
struct Message {
    int port, status, a, b;
};
mm::Ring<Message, 64> pending;

// Opening a state or parsing a chunk can take many USB frames. Core 0
// temporarily hands TinyUSB to alarm 2. Neither Lua nor its bindings call
// TinyUSB in this region. A disconnect is handled after returning to main.
volatile bool leased;
void __not_in_flash_func(pump)() {
    timer_hw->intr = 4;
    if (!leased)
        return;
    if (tud_task_event_ready())
        tud_task_ext(0, true);
    timer_hw->alarm[2] = timer_hw->timerawl + 125;
}
void acquire() {
    leased = true;
    timer_hw->alarm[2] = timer_hw->timerawl + 125;
}
void release() {
    leased = false;
    timer_hw->armed = 4;
}
struct Lease {
    Lease() { acquire(); }
    ~Lease() { release(); }
};
void notify(int port, int status, int a, int b) {
    Message m{port, status, a, b};
    if (!pending.push(&m, 1)) {
        pending.discard();
        m = {0, 176, 120, 0};
        pending.push(&m, 1);
        station.ports[0].write("ERR MIDI queue full\n");
    }
}
} // namespace
void init() {
    hardware_alarm_claim(2);
    irq_set_exclusive_handler(TIMER_ALARM_IRQ_NUM(timer_hw, 2), pump);
    hw_set_bits(&timer_hw->inte, 4u);
    irq_set_enabled(TIMER_ALARM_IRQ_NUM(timer_hw, 2), true);
    station.synth.notify = notify;
    station.synth.memory.capacity = 64 * 1024;
    station.limits.slice = 96;
    station.limits.perState = 36 * 1024;
}
#ifdef MM_ENSEMBLE
UsbWindow::UsbWindow() : owner(!leased) {
    if (owner)
        acquire();
}
UsbWindow::~UsbWindow() {
    if (owner)
        release();
}
void workspace(void* base) {
    station.workspace = static_cast<unsigned char*>(base);
    station.synth.memory.stack = 24 * 1024;
    memset(base, 0xa5, 24 * 1024);
}
bool upload(unsigned slot, const uint8_t* bytes, unsigned size) {
    close();
    Lease l;
    return mm::onStack(station, [&]() { return band::load(bytes, size, slot); });
}
#endif
void line(const char* text) {
    Lease l;
    station.line(0, text);
}
void disconnect() {
    lost = true;
}
void close() {
    lost = false;
    Lease l;
    for (unsigned i = 1; i < mm::nslots; ++i)
        station.stop(i);
    station.disconnect(0);
    pending.discard();
}
uint32_t luaBytes() {
    return station.synth.memory.lua;
}
void poll() {
    if (lost) {
#ifdef MM_STUDIO
        lost = false;
        UsbWindow pump;
        station.disconnect(0);
#else
        close();
#endif
        return;
    }
    auto t = time_us_64() / 1000;
    if (station.openMask) {
        Lease l;
        station.step(t);
    } else
        station.now = t;
    if (lost)
        return;
    Message msg;
    for (int i = 0; i < 8 && pending.pop(&msg, 1); ++i)
        send(msg.port, msg.status, msg.a, msg.b);
#ifdef MM_STUDIO
    auto& out = station.ports[station.ports[0].output.empty() ? 1 : 0].output;
#else
    auto& out = station.ports[0].output;
#endif
    if (!out.empty() && tud_cdc_write_available()) {
        auto n = tud_cdc_write(out.data(), std::min<size_t>(128, out.size()));
        out.erase(0, n);
        tud_cdc_write_flush();
    }
}
} // namespace duet

#ifdef MM_STUDIO
namespace studio {
bool runBig(bool (*action)()) {
    duet::UsbWindow pump;
    return mm::onStack(duet::station, action);
}
bool scripted() {
    return duet::station.running(1);
}
bool script(const char* code) {
    duet::UsbWindow pump;
    duet::station.disconnect(1);
    return !code || !*code || duet::station.exec(1, code, mm::Mode::Run, "studio");
}
} // namespace studio
#endif
